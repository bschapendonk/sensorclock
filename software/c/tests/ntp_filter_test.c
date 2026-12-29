#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "network/ntp_filter.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            printf("line %d: %s is not correct\n", __LINE__, #condition); \
            exit(1);                                                      \
        }                                                                 \
    } while (0)

// Makes an NTP packet with an IPv4 or IPv6 header and returns its length.
static size_t make_packet(uint8_t packet[96], int version, uint8_t first_byte, uint8_t stratum) {
    size_t header_size = version == 4 ? 20 : 40;
    memset(packet, 0, 96);
    packet[0] = version == 4 ? 0x45 : 0x60;
    packet[version == 4 ? 9 : 6] = 17; // UDP
    uint8_t *udp = packet + header_size;
    udp[1] = 123;  // From the NTP port,
    udp[2] = 0xC0; // to the port 0xC001 of the clock.
    udp[3] = 0x01;
    udp[8] = first_byte;
    udp[9] = stratum;
    return header_size + 8 + 48;
}

static bool is_incorrect(const uint8_t *packet, size_t length) {
    // The copy has the exact size. Thus the address sanitizer finds a read operation after the end.
    uint8_t *copy = malloc(length ? length : 1);
    memcpy(copy, packet, length);
    uint16_t port = 0;
    bool result = ntp_filter_is_incorrect(copy, length, &port);
    free(copy);
    return result;
}

int main(void) {
    uint8_t packet[96];
    for (int version = 4; version <= 6; version += 2) {
        size_t header_size = version == 4 ? 20 : 40;
        size_t length = make_packet(packet, version, 0x24, 2); // A correct answer.
        CHECK(!is_incorrect(packet, length));
        length = make_packet(packet, version, 0xE4, 2); // Not synchronized.
        CHECK(is_incorrect(packet, length));
        uint16_t port;
        CHECK(ntp_filter_is_incorrect(packet, length, &port) && port == 0xC001);
        length = make_packet(packet, version, 0x24, 16); // An incorrect stratum.
        CHECK(is_incorrect(packet, length));
        length = make_packet(packet, version, 0x24, 0); // The NTP client examines this stratum.
        CHECK(!is_incorrect(packet, length));

        // Other packets must always go to lwIP.
        length = make_packet(packet, version, 0xE3, 0); // A request.
        CHECK(!is_incorrect(packet, length));
        length = make_packet(packet, version, 0xE4, 2);
        packet[header_size + 1] = 53; // DNS
        CHECK(!is_incorrect(packet, length));
        length = make_packet(packet, version, 0xE4, 2);
        packet[version == 4 ? 9 : 6] = 6; // TCP
        CHECK(!is_incorrect(packet, length));

        length = make_packet(packet, version, 0xE4, 2);
        for (size_t i = 0; i <= length; i++) {
            is_incorrect(packet, i);
        }
    }

    // Random packets.
    srand(1);
    for (int i = 0; i < 1000000; i++) {
        size_t length = make_packet(packet, rand() % 2 ? 4 : 6, 0xE4, 16);
        for (int j = rand() % 8; j >= 0; j--) packet[rand() % 96] = (uint8_t)rand();
        is_incorrect(packet, (size_t)rand() % (length + 1));
    }
    printf("all tests are successful\n");
}
