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

static bool has_ipv6;

static int active = NO_CANDIDATE;
static bool client_started;
static bool active_failed;
static dns_request_t lookup;
static bool lookup_active;
static absolute_time_t answer_deadline;

// The address of the active candidate. For a host name, it comes from DNS.
static ip_addr_t active_address;
static bool address_known;
static absolute_time_t next_lookup;

// The server answered, and the next sync is at this time.
static bool answered;
static absolute_time_t next_sync;

// Do not use a candidate before this time, because it did not answer.
static absolute_time_t retry_time[CANDIDATE_COUNT];
// All candidates failed. The number of times that this occurred sets the next pause.
static bool pausing;
static uint32_t pause_count;

static const char *candidate_server(int candidate) {
    const settings_t *settings = settings_get();
    return candidate < IP_TYPE_COUNT ? settings->ntp_server1 : settings->ntp_server2;
}

static ip_type_t candidate_type(int candidate) {
    return (ip_type_t)(candidate % IP_TYPE_COUNT);
}

// Returns true if the server is a member of the NTP Pool. These servers belong to
// volunteers. Thus the clock sends fewer requests.
static bool is_pool(const char *server) {
    size_t length = strlen(server), domain_length = strlen(POOL_DOMAIN);
    return length >= domain_length && strcasecmp(server + length - domain_length, POOL_DOMAIN) == 0;
}

static bool is_available(int candidate, bool ipv6_ready, bool ipv4_ready) {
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
    return type != IP_TYPE_ULA || !is_pool(server);
}

static void start_client(const ip_addr_t *address) {
    if (!address_known || !ip_addr_eq(&active_address, address)) {
        printf("ntp: using %s (%s %s)\n", candidate_server(active), ip_type_name(candidate_type(active)), ipaddr_ntoa(address));
    }
    active_address = *address;
    address_known = true;
    sntp_setserver(0, &active_address);
    sntp_init();
    client_started = true;
}

// Uses the result of DNS when it is available.
static void poll_lookup(void) {
    dns_state_t state = dns_client_poll(&lookup);
    if (state == DNS_BUSY) {
        return;
    }
    lookup_active = false;
    if (state == DNS_FOUND) {
        for (int i = 0; i < lookup.answer.count; i++) {
            ip_addr_t address = dns_client_get_address(&lookup, i);
            if (ip_type_get(&address) == candidate_type(active)) {
                next_lookup = make_timeout_time_ms(is_pool(lookup.name) ? NTP_POOL_LOOKUP_INTERVAL_MS : 0);
                start_client(&address);
                return;
            }
        }
        active_failed = true;
    } else if (address_known) {
        // DNS has a problem. Continue with the last correct address.
        start_client(&active_address);
    } else {
        active_failed = true;
    }
}

static void stop_active(void) {
    sntp_stop();
    active = NO_CANDIDATE;
    client_started = false;
    active_failed = false;
    address_known = false;
    answered = false;
    lookup_active = false;
}

// Starts a sync with the active candidate. If the server is a host name, get its address
// from DNS first. Thus the clock finds the server when its address changes. The DNS client keeps
// an address until its lifetime in DNS ends.
static void start_sync(void) {
    sntp_stop();
    client_started = false;
    answered = false;
    lookup_active = false;
    answer_deadline = make_timeout_time_ms(NTP_ANSWER_TIMEOUT_MS);

    const char *server = candidate_server(active);
    ip_addr_t address;
    if (ipaddr_aton(server, &address)) {
        start_client(&address);
        return;
    }
    if (address_known && !time_reached(next_lookup)) {
        start_client(&active_address);
        return;
    }
    ip_addr_t servers[DNS_SERVER_COUNT];
    int count = dns_servers_get(has_ipv6, servers);
    dns_client_start(&lookup, server, candidate_type(active) != IP_TYPE_IPV4, servers, count);
    lookup_active = true;
}

static void start_candidate(int candidate) {
    stop_active();
    active = candidate;
    pausing = false;
    start_sync();
}

void ntp_init(void) {
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
}

void ntp_stop(void) {
    stop_active();
    dns_client_stop(&lookup);
    for (int i = 0; i < CANDIDATE_COUNT; i++) {
        retry_time[i] = nil_time;
    }
    pausing = false;
    pause_count = 0;
}

// Continues the sync of the active candidate, or starts the next sync.
static void poll_active(void) {
    if (lookup_active) {
        poll_lookup();
    }
    // Bit 0 is 1 if the server answered the last request.
    if (!answered && client_started && (sntp_getreachability(0) & 1)) {
        answered = true;
        next_sync = make_timeout_time_ms(is_pool(candidate_server(active)) ? NTP_POOL_SYNC_INTERVAL_MS : NTP_SYNC_INTERVAL_MS);
        pause_count = 0;
    }

    if (answered) {
        if (time_reached(next_sync)) {
            start_sync();
        }
    } else if (active_failed || time_reached(answer_deadline)) {
        printf("ntp: %s %s (%s)\n", active_failed ? "no address for" : "no answer from", candidate_server(active),
               ip_type_name(candidate_type(active)));
        retry_time[active] = make_timeout_time_ms(NTP_PREFERRED_RETRY_MS);
        stop_active();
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
    has_ipv6 = ipv6_ready;
    if (!ipv6_ready && !ipv4_ready) {
        if (active != NO_CANDIDATE || pausing) {
            ntp_stop();
        }
        return;
    }

    if (active != NO_CANDIDATE) {
        poll_active();
    }
    if (active != NO_CANDIDATE && !is_available(active, ipv6_ready, ipv4_ready)) {
        stop_active();
    }

    // Find the first candidate that is available and that does not have to wait.
    int best = NO_CANDIDATE;
    bool any_available = false;
    for (int i = 0; i < CANDIDATE_COUNT && best == NO_CANDIDATE; i++) {
        if (is_available(i, ipv6_ready, ipv4_ready)) {
            any_available = true;
            if (i == active || time_reached(retry_time[i])) {
                best = i;
            }
        }
    }

    if (best == NO_CANDIDATE) {
        if (any_available && !pausing) {
            start_pause();
        }
    } else if (best != active) {
        start_candidate(best);
    }
}

bool ntp_is_configured(void) {
    return candidate_server(0)[0] || candidate_server(IP_TYPE_COUNT)[0];
}

void ntp_get_server(char *name, size_t name_size, char *address, size_t address_size) {
    name[0] = address[0] = '\0';
    if (active != NO_CANDIDATE && address_known) {
        snprintf(name, name_size, "%s", candidate_server(active));
        ipaddr_ntoa_r(&active_address, address, (int)address_size);
    }
}
