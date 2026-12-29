#pragma once

// The types of IP addresses, in the sequence of preference. If DNS gives a local IPv6 address, that
// address is for this network. It does not change when the internet provider changes the public
// addresses. RFC 10076 also prefers the local addresses of the network.

#include "lwip/ip_addr.h"

typedef enum {
    IP_TYPE_ULA,  // A local IPv6 address (fc00::/7).
    IP_TYPE_GUA,  // A public IPv6 address.
    IP_TYPE_IPV4,
    IP_TYPE_COUNT
} ip_type_t;

// Returns the type of an address.
static inline ip_type_t ip_type_get(const ip_addr_t *address) {
    if (IP_IS_V4(address)) {
        return IP_TYPE_IPV4;
    }
    return ip6_addr_isuniquelocal(ip_2_ip6(address)) ? IP_TYPE_ULA : IP_TYPE_GUA;
}

// Returns the name of a type for the log.
static inline const char *ip_type_name(ip_type_t type) {
    static const char *const NAMES[] = {"ULA", "GUA", "IPv4"};
    return NAMES[type];
}
