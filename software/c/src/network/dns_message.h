#pragma once

// This module makes and reads DNS messages (RFC 1035). It does not use the network.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The maximum size of a DNS message on UDP.
#define DNS_MESSAGE_SIZE 512
#define DNS_MAX_ADDRESSES 8

typedef struct {
    int count;
    // The addresses in the sequence of the answer. An IPv4 address uses the first 4 bytes.
    uint8_t addresses[DNS_MAX_ADDRESSES][16];
    uint32_t lifetime_s; // The shortest lifetime of the addresses.
} dns_answer_t;

typedef enum {
    DNS_MESSAGE_CORRECT, // The answer has the address, or the name has no address of this type.
    DNS_MESSAGE_ERROR,   // The server has an error or does not know the name.
    DNS_MESSAGE_IGNORE,  // The message is not the answer to this question.
} dns_message_result_t;

// Makes a question. The type is DNS_RRTYPE_A for IPv4 or DNS_RRTYPE_AAAA for IPv6. Returns the length, or 0 if the name is not correct.
size_t dns_message_make_question(uint8_t message[DNS_MESSAGE_SIZE], uint16_t id, const char *name, uint16_t type);

// Reads the answer to a question. The id, the name and the type must be the same as in the question.
dns_message_result_t dns_message_read_answer(const uint8_t *message, size_t length, uint16_t id, const char *name,
                                             uint16_t type, dns_answer_t *answer);
