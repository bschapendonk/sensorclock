#include "network/server_check.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "lwip/pbuf.h"
#include "lwip/prot/iana.h"
#include "lwip/udp.h"
#include "network/dns_client.h"
#include "network/dns_servers.h"
#include "pico/rand.h"
#include "pico/stdlib.h"

#define NTP_MESSAGE_SIZE 48
#define NTP_CLIENT 0x23 // Version 4, mode 3.
#define NTP_MODE_MASK 0x07
#define NTP_MODE_SERVER 4
#define NTP_STRATUM_MAX 15
#define NTP_LEAP_NOT_SYNCHRONIZED 3 // In the first two bits of the message.
// The positions of two times in an NTP message. The server copies the transmit time of the request
// to the originate time of the answer.
#define NTP_ORIGINATE 24
#define NTP_TRANSMIT 40

// The steps of a check. The function server_check_poll does one step at a time and does not wait.
typedef enum { STEP_NONE, STEP_START, STEP_WAIT_FOR_DNS, STEP_WAIT_FOR_TIME } step_t;

static step_t step;
static bool is_dns_check; // The check is for a DNS server, not for an NTP server.
static char name[64];     // The NTP server, or the name that the DNS server must know.
static ip_addr_t dns_server;
static server_check_t check;

static dns_request_t requests[2]; // IPv6 and IPv4.
static struct udp_pcb *ntp_pcb; // The connection for the NTP requests.
static int attempt;             // The number of times that the clock sent the requests.
static uint64_t random_time;    // The transmit time in the last request.
static uint64_t send_us;        // The time when the clock sent the last request.

// Keeps the result and closes all connections of the check.
static void finish_check(check_result_t result) {
    check.result = result;
    dns_client_stop(&requests[0]);
    dns_client_stop(&requests[1]);
    if (ntp_pcb) {
        udp_remove(ntp_pcb);
        ntp_pcb = NULL;
    }
    step = STEP_NONE;
}

// Removes the previous result and starts a new check. If a check is active, it stops.
static void prepare_check(const char *new_name) {
    finish_check(CHECK_WAITING);
    memset(&check, 0, sizeof(check));
    snprintf(name, sizeof(name), "%s", new_name);
    attempt = 0;
    step = STEP_START;
}

void server_check_start_ntp(const char *server) {
    prepare_check(server);
    is_dns_check = false;
}

void server_check_start_dns(const ip_addr_t *server, const char *new_name) {
    prepare_check(new_name);
    is_dns_check = true;
    dns_server = *server;
}

// Selects one address of each type from the DNS answers, in the sequence of preference.
static void select_addresses(void) {
    for (ip_type_t type = 0; type < IP_TYPE_COUNT; type++) {
        const dns_request_t *request = &requests[type == IP_TYPE_IPV4 ? 1 : 0];
        for (int i = 0; request->state == DNS_FOUND && i < request->answer.count; i++) {
            ip_addr_t address = dns_client_get_address(request, i);
            if (ip_type_get(&address) == type) {
                check.addresses[check.count++].address = address;
                break;
            }
        }
    }
}

// lwIP calls this function for each NTP packet. An answer is correct only if it contains the random time of
// the request.
static void receive_time(void *argument, struct udp_pcb *pcb, struct pbuf *packet, const ip_addr_t *address, u16_t port) {
    (void)argument;
    (void)pcb;
    uint8_t message[NTP_MESSAGE_SIZE];
    size_t length = pbuf_copy_partial(packet, message, sizeof(message), 0);
    pbuf_free(packet);
    if (length < NTP_MESSAGE_SIZE || port != LWIP_IANA_PORT_SNTP || (message[0] & NTP_MODE_MASK) != NTP_MODE_SERVER ||
        memcmp(message + NTP_ORIGINATE, &random_time, sizeof(random_time)) != 0) {
        return;
    }
    for (int i = 0; i < check.count; i++) {
        address_check_t *item = &check.addresses[i];
        if (item->result == CHECK_WAITING && ip_addr_zoneless_eq(&item->address, address)) {
            // A server with the stratum 0 refuses the request. A server with a high stratum has no time.
            uint8_t stratum = message[1];
            bool correct = stratum >= 1 && stratum <= NTP_STRATUM_MAX && message[0] >> 6 != NTP_LEAP_NOT_SYNCHRONIZED;
            item->result = correct ? CHECK_OK : CHECK_REFUSED;
            item->milliseconds = (int)((time_us_64() - send_us + 500) / 1000);
        }
    }
}

// Sends a request to each address that did not answer.
static void send_time_requests(void) {
    if (!ntp_pcb) {
        ntp_pcb = udp_new_ip_type(IPADDR_TYPE_ANY);
        if (!ntp_pcb) {
            return;
        }
        udp_bind(ntp_pcb, IP_ANY_TYPE, 0);
        udp_recv(ntp_pcb, receive_time, NULL);
    }
    uint8_t message[NTP_MESSAGE_SIZE] = {NTP_CLIENT};
    random_time = get_rand_64();
    memcpy(message + NTP_TRANSMIT, &random_time, sizeof(random_time));
    send_us = time_us_64();
    for (int i = 0; i < check.count; i++) {
        if (check.addresses[i].result != CHECK_WAITING) {
            continue;
        }
        struct pbuf *packet = pbuf_alloc(PBUF_TRANSPORT, sizeof(message), PBUF_RAM);
        if (packet) {
            pbuf_take(packet, message, sizeof(message));
            udp_sendto(ntp_pcb, packet, &check.addresses[i].address, LWIP_IANA_PORT_SNTP);
            pbuf_free(packet);
        }
    }
}

// Sends the first NTP requests. Without a correct network, there is no request.
static void start_time_requests(bool ipv6_ready, bool ipv4_ready) {
    for (int i = 0; i < check.count; i++) {
        if (!(IP_IS_V6(&check.addresses[i].address) ? ipv6_ready : ipv4_ready)) {
            check.addresses[i].result = CHECK_NO_NETWORK;
        }
    }
    step = STEP_WAIT_FOR_TIME;
    send_time_requests();
}

// Starts the check with a request to DNS, or with an NTP request if the server is an address.
static void start_first_step(bool ipv6_ready, bool ipv4_ready) {
    ip_addr_t address;
    if (is_dns_check) {
        if (!(IP_IS_V6(&dns_server) ? ipv6_ready : ipv4_ready)) {
            finish_check(CHECK_NO_NETWORK);
            return;
        }
        send_us = time_us_64();
        dns_client_start(&requests[0], name, true, &dns_server, 1);
        dns_client_start(&requests[1], name, false, &dns_server, 1);
        step = STEP_WAIT_FOR_DNS;
    } else if (ipaddr_aton(name, &address)) {
        check.addresses[check.count++].address = address;
        start_time_requests(ipv6_ready, ipv4_ready);
    } else {
        ip_addr_t servers[DNS_SERVER_COUNT];
        int count = dns_servers_get(ipv6_ready, servers);
        dns_client_start(&requests[0], name, true, servers, count);
        dns_client_start(&requests[1], name, false, servers, count);
        step = STEP_WAIT_FOR_DNS;
    }
}

// Examines if the two DNS requests have a result. If they do, this function starts the next step.
static void wait_for_dns(bool ipv6_ready, bool ipv4_ready) {
    dns_state_t ipv6 = dns_client_poll(&requests[0]);
    dns_state_t ipv4 = dns_client_poll(&requests[1]);
    if (ipv6 == DNS_BUSY || ipv4 == DNS_BUSY) {
        return;
    }
    select_addresses();
    if (check.count == 0) {
        finish_check(ipv6 == DNS_NO_ANSWER && ipv4 == DNS_NO_ANSWER ? CHECK_NO_DNS : CHECK_UNKNOWN_NAME);
    } else if (is_dns_check) {
        check.count = 0;
        finish_check(CHECK_OK);
    } else {
        dns_client_stop(&requests[0]);
        dns_client_stop(&requests[1]);
        start_time_requests(ipv6_ready, ipv4_ready);
    }
}

// Examines if all addresses answered. If not, this function sends the requests again some times.
static void wait_for_time(void) {
    bool waiting = false;
    for (int i = 0; i < check.count; i++) {
        waiting |= check.addresses[i].result == CHECK_WAITING;
    }
    if (waiting && time_us_64() - send_us < SERVER_CHECK_TIMEOUT_MS * 1000) {
        return;
    }
    if (waiting && ++attempt < SERVER_CHECK_ATTEMPTS) {
        send_time_requests();
        return;
    }
    for (int i = 0; i < check.count; i++) {
        if (check.addresses[i].result == CHECK_WAITING) {
            check.addresses[i].result = CHECK_NO_ANSWER;
        }
    }
    finish_check(CHECK_OK);
}

void server_check_poll(bool ipv6_ready, bool ipv4_ready) {
    if (step == STEP_NONE) {
        return;
    }
    if (!ipv6_ready && !ipv4_ready) {
        check.count = 0;
        finish_check(CHECK_NO_NETWORK);
        return;
    }
    switch (step) {
        case STEP_START:
            start_first_step(ipv6_ready, ipv4_ready);
            break;
        case STEP_WAIT_FOR_DNS:
            wait_for_dns(ipv6_ready, ipv4_ready);
            break;
        case STEP_WAIT_FOR_TIME:
            wait_for_time();
            break;
        case STEP_NONE:
            break;
    }
}

uint16_t server_check_port(void) {
    return ntp_pcb ? ntp_pcb->local_port : 0;
}

bool server_check_is_active(void) {
    return step != STEP_NONE;
}

const server_check_t *server_check_get(void) {
    return &check;
}

const char *server_check_result_name(check_result_t result) {
    static const char *const NAMES[] = {
        [CHECK_WAITING] = "waiting",       [CHECK_OK] = "ok",
        [CHECK_NO_ANSWER] = "no_answer",   [CHECK_REFUSED] = "refused",
        [CHECK_NO_NETWORK] = "no_network", [CHECK_UNKNOWN_NAME] = "unknown_name",
        [CHECK_NO_DNS] = "no_dns",
    };
    return NAMES[result];
}
