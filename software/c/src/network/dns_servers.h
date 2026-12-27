#pragma once

// This module makes the list of DNS servers. The servers come only from the settings. The clock does
// not use the servers that DHCP or the IPv6 router supply.
//
// If the clock has an IPv6 address, it uses the IPv6 servers first. If not, it uses the IPv4
// servers first.

#include <stdbool.h>
#include <stddef.h>

#include "network/dns_client.h"

// Makes the list in the sequence of preference and returns the number of servers. ipv6_ready shows
// if the Pico has an IPv6 address.
int dns_servers_get(bool ipv6_ready, ip_addr_t list[DNS_SERVER_COUNT]);

// Writes the addresses of the servers as text, with spaces between them.
void dns_servers_format(bool ipv6_ready, char *text, size_t size);
