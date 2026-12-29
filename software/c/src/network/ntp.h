#pragma once

// This module selects the NTP server and gets the time from it. The user can set two
// servers. Each server is an IPv6 address, an IPv4 address or a host name. The first server
// has preference. For a host name, the sequence of preference is in ip_type.h.

#include <stdbool.h>
#include <stddef.h>

// Prepares the NTP client. Call this function one time at the startup.
void ntp_init(void);

// Selects the server and starts the NTP client. The parameters show which addresses the
// Pico has. Call this function frequently.
void ntp_poll(bool ipv6_ready, bool ipv4_ready);

// Stops the NTP client. The next call of ntp_poll starts with the first server again.
void ntp_stop(void);

// Returns true if the settings contain a server.
bool ntp_is_configured(void);

// Gets the name and the address of the server in use. The text is empty if there is none.
void ntp_get_server(char *name, size_t name_size, char *address, size_t address_size);
