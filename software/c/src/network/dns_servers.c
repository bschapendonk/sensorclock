#include "network/dns_servers.h"

#include <stdio.h>
#include <string.h>

#include "setup/settings.h"

int dns_servers_get(bool ipv6_ready, ip_addr_t list[DNS_SERVER_COUNT]) {
    const settings_t *settings = settings_get();
    const char *ipv6_first[] = {settings->dns_ipv6_1, settings->dns_ipv6_2, settings->dns_ipv4_1, settings->dns_ipv4_2};
    const char *ipv4_first[] = {settings->dns_ipv4_1, settings->dns_ipv4_2, settings->dns_ipv6_1, settings->dns_ipv6_2};
    const char **servers = ipv6_ready ? ipv6_first : ipv4_first;

    int count = 0;
    for (int i = 0; i < DNS_SERVER_COUNT; i++) {
        if (ipaddr_aton(servers[i], &list[count])) {
            count++;
        }
    }
    return count;
}

void dns_servers_format(bool ipv6_ready, char *text, size_t size) {
    ip_addr_t list[DNS_SERVER_COUNT];
    int count = dns_servers_get(ipv6_ready, list);
    text[0] = '\0';
    for (int i = 0; i < count; i++) {
        size_t used = strlen(text);
        snprintf(text + used, size - used, "%s%s", used ? " " : "", ipaddr_ntoa(&list[i]));
    }
}
