#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lwip/prot/dns.h"
#include "network/dns_message.h"

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            printf("line %d: %s is not correct\n", __LINE__, #condition); \
            exit(1);                                                   \
        }                                                              \
    } while (0)

#define NAME "ntp.example.com"
#define ID 7

static size_t add(uint8_t *message, size_t length, const uint8_t *data, size_t size) {
    memcpy(message + length, data, size);
    return length + size;
}

// Makes an answer with an alias, a public address and a local address.
static size_t make_answer(uint8_t message[DNS_MESSAGE_SIZE]) {
    static const uint8_t ALIAS[] = {0xC0, 12, 0, 5, 0, 1, 0, 0, 0, 9, 0, 2, 0xC0, 12};
    static const uint8_t PUBLIC[] = {0xC0, 12, 0, 28, 0, 1, 0, 0, 1, 44, 0, 16, 0x20, 1, 0xD, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    static const uint8_t LOCAL[] = {0xC0, 12, 0, 28, 0, 1, 0, 0, 1, 0, 0, 16, 0xFD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    // The letters in the question of the answer can be different.
    size_t length = dns_message_make_question(message, ID, "nTp.Example.COM", DNS_RRTYPE_AAAA);
    message[2] |= DNS_FLAG1_RESPONSE;
    message[7] = 3; // The number of records.
    length = add(message, length, ALIAS, sizeof(ALIAS));
    length = add(message, length, PUBLIC, sizeof(PUBLIC));
    return add(message, length, LOCAL, sizeof(LOCAL));
}

static dns_message_result_t read_answer(const uint8_t *message, size_t length, dns_answer_t *answer) {
    // The copy has the exact size. Thus the address sanitizer finds a read operation after the end.
    uint8_t *copy = malloc(length ? length : 1);
    memcpy(copy, message, length);
    dns_message_result_t result = dns_message_read_answer(copy, length, ID, NAME, DNS_RRTYPE_AAAA, answer);
    free(copy);
    return result;
}

int main(void) {
    uint8_t message[DNS_MESSAGE_SIZE];
    dns_answer_t answer;

    // Names that are not correct.
    char long_part[65];
    memset(long_part, 'a', 64);
    long_part[64] = '\0';
    CHECK(dns_message_make_question(message, ID, "", DNS_RRTYPE_A) == 0);
    CHECK(dns_message_make_question(message, ID, "a..b", DNS_RRTYPE_A) == 0);
    CHECK(dns_message_make_question(message, ID, long_part, DNS_RRTYPE_A) == 0);

    // All addresses are available, in the sequence of the answer.
    size_t length = make_answer(message);
    CHECK(read_answer(message, length, &answer) == DNS_MESSAGE_CORRECT);
    CHECK(answer.count == 2 && answer.addresses[0][0] == 0x20 && answer.addresses[1][0] == 0xFD);
    CHECK(answer.lifetime_s == 256);

    // An answer to a different question.
    CHECK(dns_message_read_answer(message, length, ID + 1, NAME, DNS_RRTYPE_AAAA, &answer) == DNS_MESSAGE_IGNORE);
    CHECK(dns_message_read_answer(message, length, ID, "ntp.example.org", DNS_RRTYPE_AAAA, &answer) == DNS_MESSAGE_IGNORE);
    CHECK(dns_message_read_answer(message, length, ID, NAME, DNS_RRTYPE_A, &answer) == DNS_MESSAGE_IGNORE);

    // The server does not know the name.
    message[3] |= 3;
    CHECK(read_answer(message, length, &answer) == DNS_MESSAGE_ERROR);
    make_answer(message);

    // Incomplete messages.
    for (size_t i = 0; i < length; i++) {
        read_answer(message, i, &answer);
    }

    // Messages with random errors.
    srand(1);
    for (int i = 0; i < 500000; i++) {
        uint8_t damaged[DNS_MESSAGE_SIZE];
        memcpy(damaged, message, length);
        for (int j = rand() % 6; j >= 0; j--) {
            damaged[rand() % length] = (uint8_t)rand();
        }
        size_t size = SIZEOF_DNS_HDR + (size_t)rand() % (length - SIZEOF_DNS_HDR + 1);
        if (read_answer(damaged, size, &answer) != DNS_MESSAGE_IGNORE) {
            CHECK(answer.count >= 0 && answer.count <= DNS_MAX_ADDRESSES);
        }
    }
    printf("all tests are successful\n");
}
