#include "network/dns_client.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "config.h"
#include "lwip/pbuf.h"
#include "lwip/prot/dns.h"
#include "pico/rand.h"

#define FIRST_DYNAMIC_PORT 49152
#define NO_SERVER -1

// Removes the UDP connection of the request.
static void close_connection(dns_request_t *request) {
    if (request->pcb) {
        udp_remove(request->pcb);
        request->pcb = NULL;
    }
}

// Makes the function dns_client_poll send the next question immediately.
static void end_question(dns_request_t *request) {
    request->active_server = NO_SERVER;
    request->timeout = get_absolute_time();
}

// lwIP calls this function for each packet that the connection receives.
static void receive_answer(void *argument, struct udp_pcb *pcb, struct pbuf *packet, const ip_addr_t *address, u16_t port) {
    (void)pcb;
    static uint8_t message[DNS_MESSAGE_SIZE];
    dns_request_t *request = argument;
    size_t length = pbuf_copy_partial(packet, message, sizeof(message), 0);
    pbuf_free(packet);

    // Ignore a late answer from the previous server.
    if (request->state != DNS_BUSY || request->active_server == NO_SERVER || port != DNS_SERVER_PORT ||
        !ip_addr_zoneless_eq(address, &request->servers[request->active_server])) {
        return;
    }
    switch (dns_message_read_answer(message, length, request->id, request->name, request->type, &request->answer)) {
        case DNS_MESSAGE_CORRECT: {
            uint32_t lifetime_s = request->answer.count ? request->answer.lifetime_s : DNS_NO_ADDRESS_LIFETIME_S;
            request->end = make_timeout_time_ms(MIN(lifetime_s, DNS_MAX_LIFETIME_S) * 1000);
            request->state = DNS_FOUND;
            break;
        }
        case DNS_MESSAGE_ERROR:
            // A different server can possibly know the name.
            request->errors |= 1u << request->active_server;
            end_question(request);
            break;
        case DNS_MESSAGE_IGNORE:
            break;
    }
}

// Sends the question to the active server. Each question uses a new connection.
static void send_question(dns_request_t *request) {
    uint8_t message[DNS_MESSAGE_SIZE];
    // A random id and a random port make it difficult for a different device to send a false answer.
    request->id = (uint16_t)get_rand_32();
    size_t length = dns_message_make_question(message, request->id, request->name, request->type);

    close_connection(request);
    request->pcb = udp_new_ip_type(IPADDR_TYPE_ANY);
    struct pbuf *packet = pbuf_alloc(PBUF_TRANSPORT, (u16_t)length, PBUF_RAM);
    if (request->pcb && packet && length) {
        u16_t port = (u16_t)(FIRST_DYNAMIC_PORT + get_rand_32() % (0x10000 - FIRST_DYNAMIC_PORT));
        if (udp_bind(request->pcb, IP_ANY_TYPE, port) != ERR_OK) {
            udp_bind(request->pcb, IP_ANY_TYPE, 0);
        }
        udp_recv(request->pcb, receive_answer, request);
        pbuf_take(packet, message, (u16_t)length);
        udp_sendto(request->pcb, packet, &request->servers[request->active_server], DNS_SERVER_PORT);
    }
    if (packet) {
        pbuf_free(packet);
    }
}

void dns_client_start(dns_request_t *request, const char *name, bool ipv6, const ip_addr_t *servers, int server_count) {
    uint16_t type = ipv6 ? DNS_RRTYPE_AAAA : DNS_RRTYPE_A;
    if (request->state == DNS_FOUND && request->type == type && strcasecmp(request->name, name) == 0 &&
        !time_reached(request->end)) {
        return;
    }
    dns_client_stop(request);
    snprintf(request->name, sizeof(request->name), "%s", name);
    request->type = type;
    request->server_count = MIN(server_count, DNS_SERVER_COUNT);
    memcpy(request->servers, servers, (size_t)request->server_count * sizeof(servers[0]));
    request->state = request->server_count ? DNS_BUSY : DNS_NO_ANSWER;
    end_question(request);
}

dns_state_t dns_client_poll(dns_request_t *request) {
    if (request->state != DNS_BUSY) {
        close_connection(request);
        return request->state;
    }
    if (!time_reached(request->timeout)) {
        return DNS_BUSY;
    }

    // Do not ask a server again that answered with an error.
    int count = request->server_count;
    while (request->attempt < count * DNS_ATTEMPTS && (request->errors & (1u << request->attempt % count))) {
        request->attempt++;
    }
    if (request->attempt == count * DNS_ATTEMPTS) {
        // The clock asked all servers.
        close_connection(request);
        request->state = request->errors ? DNS_ERROR : DNS_NO_ANSWER;
        return request->state;
    }
    request->active_server = request->attempt % count;
    send_question(request);
    // Wait longer the second time.
    request->timeout = make_timeout_time_ms(DNS_ANSWER_TIMEOUT_MS * (1 + request->attempt / count));
    request->attempt++;
    return DNS_BUSY;
}

void dns_client_stop(dns_request_t *request) {
    close_connection(request);
    memset(request, 0, sizeof(*request));
}

ip_addr_t dns_client_get_address(const dns_request_t *request, int index) {
    ip_addr_t address;
    const uint8_t *bytes = request->answer.addresses[index];
    if (request->type == DNS_RRTYPE_AAAA) {
        ip_addr_set_zero_ip6(&address);
        memcpy(ip_2_ip6(&address)->addr, bytes, 16);
    } else {
        IP_ADDR4(&address, bytes[0], bytes[1], bytes[2], bytes[3]);
    }
    return address;
}
