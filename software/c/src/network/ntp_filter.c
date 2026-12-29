#include "network/ntp_filter.h"

#define PROTOCOL_UDP 17
#define UDP_HEADER_SIZE 8
#define NTP_PORT 123
#define NTP_MODE_MASK 0x07
#define NTP_MODE_SERVER 4
// The leap indicator is in the first two bits of an NTP message.
#define NTP_LEAP_NOT_SYNCHRONIZED 3
// A server with a higher stratum is not synchronized. The NTP client examines the stratum 0 (the server
// refuses the request).
#define NTP_STRATUM_MAX 15

static uint16_t get_16(const uint8_t *data) {
    return (uint16_t)(data[0] << 8 | data[1]);
}

bool ntp_filter_is_incorrect(const uint8_t *packet, size_t length, uint16_t *port) {
    // Find the protocol and the size of the IP header.
    size_t header_size;
    uint8_t protocol;
    if (length >= 20 && packet[0] >> 4 == 4) {
        header_size = (packet[0] & 0x0Fu) * 4u;
        protocol = packet[9];
    } else if (length >= 40 && packet[0] >> 4 == 6) {
        header_size = 40;
        protocol = packet[6];
    } else {
        return false;
    }
    if (protocol != PROTOCOL_UDP || length < header_size + UDP_HEADER_SIZE + 2) {
        return false;
    }

    const uint8_t *udp = packet + header_size;
    const uint8_t *ntp = udp + UDP_HEADER_SIZE;
    *port = get_16(udp + 2);
    return get_16(udp) == NTP_PORT && (ntp[0] & NTP_MODE_MASK) == NTP_MODE_SERVER &&
           (ntp[0] >> 6 == NTP_LEAP_NOT_SYNCHRONIZED || ntp[1] > NTP_STRATUM_MAX);
}
