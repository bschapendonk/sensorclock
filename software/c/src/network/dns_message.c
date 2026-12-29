#include "network/dns_message.h"

#include <string.h>

#include "lwip/prot/dns.h"

// Writes a number of 16 bits. The first byte of a DNS message is the most important byte.
static void put_16(uint8_t *data, uint16_t value) {
    data[0] = (uint8_t)(value >> 8);
    data[1] = (uint8_t)value;
}

// Reads a number of 16 bits.
static uint16_t get_16(const uint8_t *data) {
    return (uint16_t)(data[0] << 8 | data[1]);
}

// Reads a number of 32 bits.
static uint32_t get_32(const uint8_t *data) {
    return (uint32_t)get_16(data) << 16 | get_16(data + 2);
}

size_t dns_message_make_question(uint8_t message[DNS_MESSAGE_SIZE], uint16_t id, const char *name, uint16_t type) {
    memset(message, 0, SIZEOF_DNS_HDR);
    put_16(message, id);
    message[2] = DNS_FLAG1_RD;
    put_16(message + 4, 1); // One question.

    // Each part of the name starts with its length. A part with the length 0 is the end.
    size_t used = SIZEOF_DNS_HDR;
    while (*name) {
        size_t length = strcspn(name, ".");
        if (length == 0 || length > 63 || used + 1 + length + 5 > DNS_MESSAGE_SIZE) {
            return 0;
        }
        message[used++] = (uint8_t)length;
        memcpy(message + used, name, length);
        used += length;
        name += length;
        if (*name == '.') name++;
    }
    if (used == SIZEOF_DNS_HDR) {
        return 0;
    }
    message[used++] = 0;
    put_16(message + used, type);
    put_16(message + used + 2, DNS_RRCLASS_IN);
    return used + 4;
}

// Returns the position after a name, or 0 if the message is not correct.
static size_t skip_name(const uint8_t *message, size_t length, size_t position) {
    while (position < length) {
        uint8_t part = message[position];
        if (part == 0) {
            return position + 1;
        }
        if ((part & 0xC0) == 0xC0) {
            return position + 2; // The rest of the name is at a different position.
        }
        if (part & 0xC0) {
            return 0;
        }
        position += 1u + part;
    }
    return 0;
}

// Reads the addresses of the given type. The records start at the given position.
static void read_records(const uint8_t *message, size_t length, size_t position, uint16_t type, dns_answer_t *answer) {
    size_t address_size = type == DNS_RRTYPE_AAAA ? 16 : 4;
    for (int records = get_16(message + 6); records > 0; records--) {
        // A record has a name, a type, a class, a lifetime, the length of the data and the data.
        position = skip_name(message, length, position);
        if (position == 0 || position + 10 > length) {
            break;
        }
        const uint8_t *record = message + position;
        size_t data_length = get_16(record + 8);
        position += 10;
        if (position + data_length > length) {
            break;
        }
        // Ignore other types, for example an alias (CNAME).
        if (get_16(record) == type && get_16(record + 2) == DNS_RRCLASS_IN && data_length == address_size &&
            answer->count < DNS_MAX_ADDRESSES) {
            memcpy(answer->addresses[answer->count++], message + position, address_size);
            uint32_t lifetime_s = get_32(record + 4);
            if (lifetime_s < answer->lifetime_s) {
                answer->lifetime_s = lifetime_s;
            }
        }
        position += data_length;
    }
}

dns_message_result_t dns_message_read_answer(const uint8_t *message, size_t length, uint16_t id, const char *name,
                                             uint16_t type, dns_answer_t *answer) {
    static uint8_t question[DNS_MESSAGE_SIZE];
    size_t question_length = dns_message_make_question(question, id, name, type);
    if (question_length == 0 || length < SIZEOF_DNS_HDR) {
        return DNS_MESSAGE_IGNORE;
    }
    if (get_16(message) != id || !(message[2] & DNS_FLAG1_RESPONSE)) {
        return DNS_MESSAGE_IGNORE;
    }

    bool error = message[3] & DNS_FLAG2_ERR_MASK;
    answer->count = 0;
    answer->lifetime_s = UINT32_MAX;
    // Some servers send an error without the question.
    if (error && get_16(message + 4) == 0) {
        return DNS_MESSAGE_ERROR;
    }
    // The answer contains the question. Uppercase and lowercase letters can be different.
    if (get_16(message + 4) != 1 || length < question_length) {
        return DNS_MESSAGE_IGNORE;
    }
    for (size_t i = SIZEOF_DNS_HDR; i < question_length; i++) {
        uint8_t a = message[i], b = question[i];
        if (a >= 'A' && a <= 'Z') a |= 0x20;
        if (b >= 'A' && b <= 'Z') b |= 0x20;
        if (a != b) {
            return DNS_MESSAGE_IGNORE;
        }
    }
    if (error) {
        return DNS_MESSAGE_ERROR;
    }

    read_records(message, length, question_length, type, answer);
    return DNS_MESSAGE_CORRECT;
}
