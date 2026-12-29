#pragma once

// The NTP client of lwIP also uses the time of a server that tells that its time is not correct, for example
// a router after a restart. This module removes such an answer before the client receives it.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct pbuf;

// lwIP calls this function for each IP packet (refer to lwipopts.h). Returns 1 if this function removed the
// packet.
int ntp_filter_input(struct pbuf *packet);

// Examines an IPv4 or IPv6 packet. Returns true if it is an NTP answer with a time that is not correct.
// port receives the UDP port of the clock.
bool ntp_filter_is_incorrect(const uint8_t *packet, size_t length, uint16_t *port);
