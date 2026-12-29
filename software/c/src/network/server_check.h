#pragma once

// This module examines if a server answers. The setup page uses it to show if a server in a text
// field operates. A new check stops the previous one. Use this module only from core 0.

#include <stdbool.h>

#include "lwip/ip_addr.h"
#include "network/ip_type.h"

typedef enum {
    CHECK_WAITING,
    CHECK_OK,
    CHECK_NO_ANSWER,
    CHECK_REFUSED,      // The server answers, but it does not have the correct time.
    CHECK_NO_NETWORK,   // The clock does not have an address with this IP version.
    CHECK_UNKNOWN_NAME, // DNS answers, but it does not know the name.
    CHECK_NO_DNS,       // No DNS server answers.
} check_result_t;

typedef struct {
    ip_addr_t address;
    check_result_t result;
    int milliseconds; // The time until the answer. Only for CHECK_OK.
} address_check_t;

typedef struct {
    check_result_t result; // CHECK_OK if there is an address to examine.
    // One address of each type. This is the same selection as for a sync.
    int count;
    address_check_t addresses[IP_TYPE_COUNT];
} server_check_t;

// Examines an NTP server. The server is an address or a host name.
void server_check_start_ntp(const char *server);

// Asks a DNS server for the addresses of a name.
void server_check_start_dns(const ip_addr_t *server, const char *name);

// Continues the check. The parameters show which addresses the Pico has. Call this function
// frequently.
void server_check_poll(bool ipv6_ready, bool ipv4_ready);

// Returns the UDP port of the NTP requests, or 0. The check must also receive an answer with an incorrect time.
uint16_t server_check_port(void);

// Returns true until the result is available.
bool server_check_is_active(void);

// Returns the result of the last check.
const server_check_t *server_check_get(void);

// Returns the name of a result in the messages of the setup page.
const char *server_check_result_name(check_result_t result);
