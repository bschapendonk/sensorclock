#include "network/ntp.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "config.h"
#include "lwip/apps/sntp.h"
#include "network/dns_client.h"
#include "network/dns_servers.h"
#include "network/ip_type.h"
#include "pico/stdlib.h"
#include "setup/settings.h"

// A candidate is a server together with a type of address. The candidates are in the sequence of
// preference. First, there are the three types of server 1: ULA, GUA and IPv4. Then, there are the
// same types of server 2.
#define CANDIDATE_COUNT (2 * IP_TYPE_COUNT)
#define NO_CANDIDATE -1

#define POOL_DOMAIN "pool.ntp.org"

static bool ipv6_available; // The clock has an IPv6 address.

// The candidate that the clock uses now, and the condition of its sync.
static int active_candidate = NO_CANDIDATE;
static dns_request_t dns_request;
static bool waiting_for_dns;   // The request to DNS does not have a result yet.
static bool address_not_found; // DNS does not have an address of the correct type.
static bool time_requested;    // The NTP client sent a request to the server.
static absolute_time_t answer_deadline;

// The address of the active candidate. For a host name, it comes from DNS.
static ip_addr_t active_address;
static bool address_known;
static absolute_time_t next_dns_request; // Before this time, use the known address.

// The server answered, and the next sync is at this time.
static bool answered;
static absolute_time_t next_sync;

// Do not use a candidate before this time, because it did not answer.
static absolute_time_t retry_time[CANDIDATE_COUNT];
// All candidates failed. The number of times that this occurred sets the next pause.
static bool pausing;
static uint32_t pause_count;

// Returns the name or the address of the server that belongs to a candidate.
static const char *candidate_server(int candidate) {
    const settings_t *settings = settings_get();
    return candidate < IP_TYPE_COUNT ? settings->ntp_server1 : settings->ntp_server2;
}

// Returns the type of address that belongs to a candidate.
static ip_type_t candidate_type(int candidate) {
    return (ip_type_t)(candidate % IP_TYPE_COUNT);
}

// Returns true if the server is a member of the NTP Pool. These servers belong to
// volunteers. Thus the clock sends fewer requests.
static bool is_pool_server(const char *server) {
    size_t length = strlen(server), domain_length = strlen(POOL_DOMAIN);
    return length >= domain_length && strcasecmp(server + length - domain_length, POOL_DOMAIN) == 0;
}

// Returns true if the clock can use this candidate with its current addresses.
static bool candidate_is_available(int candidate, bool ipv6_ready, bool ipv4_ready) {
    const char *server = candidate_server(candidate);
    ip_type_t type = candidate_type(candidate);
    if (!server[0] || !(type == IP_TYPE_IPV4 ? ipv4_ready : ipv6_ready)) {
        return false;
    }
    // An address has only one type. A host name can have all types. The servers of the NTP Pool are
    // public, thus they do not have a ULA.
    ip_addr_t address;
    if (ipaddr_aton(server, &address)) {
        return ip_type_get(&address) == type;
    }
    return type != IP_TYPE_ULA || !is_pool_server(server);
}

// Sends an NTP request to an address of the active candidate. timekeeping_set_utc receives the time.
static void request_time(const ip_addr_t *address) {
    if (!address_known || !ip_addr_eq(&active_address, address)) {
        printf("ntp: using %s (%s %s)\n", candidate_server(active_candidate), ip_type_name(candidate_type(active_candidate)),
               ipaddr_ntoa(address));
    }
    active_address = *address;
    address_known = true;
    sntp_setserver(0, &active_address);
    sntp_init();
    time_requested = true;
}

// Uses the result of DNS when it is available.
static void use_dns_result(void) {
    dns_state_t state = dns_client_poll(&dns_request);
    if (state == DNS_BUSY) {
        return;
    }
    waiting_for_dns = false;
    if (state == DNS_FOUND) {
        // Use the first address that has the type of the candidate.
        for (int i = 0; i < dns_request.answer.count; i++) {
            ip_addr_t address = dns_client_get_address(&dns_request, i);
            if (ip_type_get(&address) == candidate_type(active_candidate)) {
                next_dns_request = make_timeout_time_ms(is_pool_server(dns_request.name) ? NTP_POOL_LOOKUP_INTERVAL_MS : 0);
                request_time(&address);
                return;
            }
        }
        address_not_found = true;
    } else if (address_known) {
        // No DNS server answers, or they have an error. Continue with the last correct address.
        request_time(&active_address);
    } else {
        address_not_found = true;
    }
}

// Stops the sync. After this function, there is no active candidate.
static void reset_active_candidate(void) {
    sntp_stop();
    active_candidate = NO_CANDIDATE;
    time_requested = false;
    address_not_found = false;
    address_known = false;
    answered = false;
    waiting_for_dns = false;
}

// Starts a sync with the active candidate. If the server is a host name, get its address
// from DNS first. Thus the clock finds the server when its address changes. The DNS client keeps
// an address until its lifetime in DNS ends.
static void start_sync(void) {
    sntp_stop();
    time_requested = false;
    answered = false;
    waiting_for_dns = false;
    answer_deadline = make_timeout_time_ms(NTP_ANSWER_TIMEOUT_MS);

    const char *server = candidate_server(active_candidate);
    ip_addr_t address;
    if (ipaddr_aton(server, &address)) {
        request_time(&address);
        return;
    }
    // For the NTP Pool, use the same address for some time.
    if (address_known && !time_reached(next_dns_request)) {
        request_time(&active_address);
        return;
    }
    // Ask DNS for the address. The function use_dns_result continues the sync.
    ip_addr_t servers[DNS_SERVER_COUNT];
    int count = dns_servers_get(ipv6_available, servers);
    dns_client_start(&dns_request, server, candidate_type(active_candidate) != IP_TYPE_IPV4, servers, count);
    waiting_for_dns = true;
}

// Makes a candidate active and starts its first sync.
static void start_candidate(int candidate) {
    reset_active_candidate();
    active_candidate = candidate;
    pausing = false;
    start_sync();
}

void ntp_init(void) {
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
}

void ntp_stop(void) {
    reset_active_candidate();
    dns_client_stop(&dns_request);
    for (int i = 0; i < CANDIDATE_COUNT; i++) {
        retry_time[i] = nil_time;
    }
    pausing = false;
    pause_count = 0;
}

// Continues the sync of the active candidate, or starts the next sync.
static void continue_sync(void) {
    if (waiting_for_dns) {
        use_dns_result();
    }
    // Bit 0 is 1 if the server answered the last request.
    if (!answered && time_requested && (sntp_getreachability(0) & 1)) {
        answered = true;
        bool is_pool = is_pool_server(candidate_server(active_candidate));
        next_sync = make_timeout_time_ms(is_pool ? NTP_POOL_SYNC_INTERVAL_MS : NTP_SYNC_INTERVAL_MS);
        pause_count = 0;
    }

    if (answered) {
        // The sync is complete. Wait for the next one.
        if (time_reached(next_sync)) {
            start_sync();
        }
    } else if (address_not_found || time_reached(answer_deadline)) {
        printf("ntp: %s %s (%s)\n", address_not_found ? "no address for" : "no answer from",
               candidate_server(active_candidate), ip_type_name(candidate_type(active_candidate)));
        // Use a different candidate. Try this one again later.
        retry_time[active_candidate] = make_timeout_time_ms(NTP_PREFERRED_RETRY_MS);
        reset_active_candidate();
    }
}

// No server answers. Wait longer each time, because many servers belong to volunteers.
static void start_pause(void) {
    uint32_t pause_ms = MIN(NTP_FIRST_PAUSE_MS << MIN(pause_count, 8), NTP_MAX_PAUSE_MS);
    printf("ntp: no server answers, next try in %lu s\n", (unsigned long)(pause_ms / 1000));
    for (int i = 0; i < CANDIDATE_COUNT; i++) {
        retry_time[i] = make_timeout_time_ms(pause_ms);
    }
    pausing = true;
    pause_count++;
}

void ntp_poll(bool ipv6_ready, bool ipv4_ready) {
    ipv6_available = ipv6_ready;
    if (!ipv6_ready && !ipv4_ready) {
        if (active_candidate != NO_CANDIDATE || pausing) {
            ntp_stop();
        }
        return;
    }

    if (active_candidate != NO_CANDIDATE) {
        continue_sync();
    }
    // The clock can lose its IPv6 address or its IPv4 address.
    if (active_candidate != NO_CANDIDATE && !candidate_is_available(active_candidate, ipv6_ready, ipv4_ready)) {
        reset_active_candidate();
    }

    // Find the first candidate that is available and that does not have to wait.
    int best = NO_CANDIDATE;
    bool any_available = false;
    for (int i = 0; i < CANDIDATE_COUNT && best == NO_CANDIDATE; i++) {
        if (candidate_is_available(i, ipv6_ready, ipv4_ready)) {
            any_available = true;
            if (i == active_candidate || time_reached(retry_time[i])) {
                best = i;
            }
        }
    }

    if (best == NO_CANDIDATE) {
        if (any_available && !pausing) {
            start_pause();
        }
    } else if (best != active_candidate) {
        start_candidate(best);
    }
}

bool ntp_is_configured(void) {
    return candidate_server(0)[0] || candidate_server(IP_TYPE_COUNT)[0];
}

void ntp_get_server(char *name, size_t name_size, char *address, size_t address_size) {
    name[0] = address[0] = '\0';
    if (active_candidate != NO_CANDIDATE && address_known) {
        snprintf(name, name_size, "%s", candidate_server(active_candidate));
        ipaddr_ntoa_r(&active_address, address, (int)address_size);
    }
}
