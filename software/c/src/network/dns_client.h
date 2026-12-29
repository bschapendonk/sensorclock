#pragma once

// This module gets all addresses of a host name from DNS. The DNS client of lwIP gives only the
// first address. Then the clock cannot select between a local and a public IPv6 address.

#include <stdbool.h>

#include "lwip/ip_addr.h"
#include "lwip/udp.h"
#include "network/dns_message.h"
#include "pico/time.h"

#define DNS_SERVER_COUNT 4

typedef enum {
    DNS_IDLE,
    DNS_BUSY,
    DNS_FOUND,     // The answer is available. The name can have no address of this type.
    DNS_ERROR,     // The servers answer, but they do not know the name or have an error.
    DNS_NO_ANSWER, // No server answers.
} dns_state_t;

// One request. Set it to zero before the first use.
typedef struct {
    dns_state_t state;
    char name[64];
    uint16_t type;
    ip_addr_t servers[DNS_SERVER_COUNT];
    int server_count;
    int active_server;     // The server that must answer now.
    int attempt;           // The number of questions until now.
    uint32_t errors;       // Bit n is 1 if server n answered with an error.
    uint16_t id;
    absolute_time_t timeout;
    absolute_time_t end;   // The end of the lifetime of the answer.
    struct udp_pcb *pcb;
    dns_answer_t answer;
} dns_request_t;

// Starts a request. The servers are in the sequence of preference. If the request has an answer
// for the same name and type, and its lifetime did not end, this function keeps that answer.
void dns_client_start(dns_request_t *request, const char *name, bool ipv6, const ip_addr_t *servers, int server_count);

// Continues the request and returns its state. Call this function frequently.
dns_state_t dns_client_poll(dns_request_t *request);

// Stops the request and removes its answer.
void dns_client_stop(dns_request_t *request);

// Returns an address from the answer. index is a number from 0 to answer.count - 1.
ip_addr_t dns_client_get_address(const dns_request_t *request, int index);
