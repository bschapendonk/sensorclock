#include "network/network.h"

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "network/device_name.h"
#include "network/dns_servers.h"
#include "network/ntp.h"
#include "network/ntp_filter.h"
#include "network/server_check.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "setup/settings.h"
#include "setup/setup_bluetooth.h"
#include "timekeeping.h"

static bool chip_started;
static uint64_t chip_start_us; // The time of the last start of the WiFi chip.
static bool ipv4_ready;
static bool ipv6_ready;
static absolute_time_t next_connect; // The time of the next try to connect.

// Starts the WiFi part of the chip.
static void start_station(void) {
    cyw43_arch_enable_sta_mode();
    device_name_init(cyw43_state.netif[CYW43_ITF_STA].hwaddr);
    netif_set_hostname(&cyw43_state.netif[CYW43_ITF_STA], device_name_get());
    // Disable the power save mode. It causes a delay in the network data, and the time
    // is then less accurate.
    cyw43_wifi_pm(&cyw43_state, CYW43_NONE_PM);
    next_connect = get_absolute_time();
}

// Starts the WiFi chip. If the chip does not start, network_poll tries again later.
static void start_chip(void) {
    chip_start_us = time_us_64();
    next_connect = get_absolute_time();
    chip_started = cyw43_arch_init_with_country(WIFI_COUNTRY) == 0;
    if (!chip_started) {
        printf("wifi: chip does not start\n");
        next_connect = make_timeout_time_ms(WIFI_CONNECT_RETRY_MS);
        return;
    }
    bluetooth_init();
    start_station();
}

void network_init(void) {
    ntp_init();
    start_chip();
}

// Finds which addresses are available and prints each new address.
static void update_addresses(const struct netif *netif) {
    static bool announced[LWIP_IPV6_NUM_ADDRESSES];
    bool link = netif_is_link_up(netif);

    bool ipv4 = link && !ip4_addr_isany(netif_ip4_addr(netif));
    if (ipv4 && !ipv4_ready) {
        printf("wifi: address %s\n", ip4addr_ntoa(netif_ip4_addr(netif)));
    }
    ipv4_ready = ipv4;

    ipv6_ready = false;
    for (int i = 0; i < LWIP_IPV6_NUM_ADDRESSES; i++) {
        bool usable = link && ip6_addr_ispreferred(netif_ip6_addr_state(netif, i));
        if (usable && !announced[i]) {
            printf("wifi: address %s\n", ip6addr_ntoa(netif_ip6_addr(netif, i)));
        }
        announced[i] = usable;
        // A link-local address gives no access to a server on a different network.
        ipv6_ready |= usable && !ip6_addr_islinklocal(netif_ip6_addr(netif, i));
    }
}

int ntp_filter_input(struct pbuf *packet) {
    uint16_t port;
    if (!ntp_filter_is_incorrect(packet->payload, packet->len, &port) || port == server_check_port()) {
        return 0;
    }
    printf("ntp: the server does not have the correct time\n");
    pbuf_free(packet);
    return 1;
}

// Returns true if there was no sync for a long time. WiFi can show a connection that
// does not transmit data. Only the NTP sync shows this problem.
static bool sync_is_lost(void) {
    // Without a network or a server, a sync is not possible.
    if (!settings_get()->wifi_ssid[0] || !ntp_is_configured()) {
        return false;
    }
    uint64_t since_us = MAX(timekeeping_last_sync_us(), chip_start_us);
    return time_us_64() - since_us > NTP_LOST_RESTART_MS * 1000ull;
}

// Stops all tasks that use the network.
static void stop_connection(void) {
    // Stop the NTP client before the network stops.
    ipv4_ready = false;
    ipv6_ready = false;
    if (chip_started) {
        cyw43_arch_lwip_begin();
        ntp_stop();
        server_check_poll(false, false);
        cyw43_arch_lwip_end();
    }
}

void network_restart(void) {
    stop_connection();
    if (chip_started) {
        bluetooth_deinit();
        cyw43_arch_deinit();
    }
    start_chip();
}

void network_reconnect(void) {
    stop_connection();
    if (chip_started) {
        cyw43_arch_disable_sta_mode();
        start_station();
    }
}

// Starts to connect to the WiFi network of the settings. Does not wait for the result.
static void start_connection(void) {
    static const uint32_t AUTH[WIFI_SECURITY_COUNT] = {
        [WIFI_SECURITY_OPEN] = CYW43_AUTH_OPEN,
        [WIFI_SECURITY_WPA2] = CYW43_AUTH_WPA2_AES_PSK,
        [WIFI_SECURITY_WPA2_WPA3] = CYW43_AUTH_WPA3_WPA2_AES_PSK,
        [WIFI_SECURITY_WPA3] = CYW43_AUTH_WPA3_SAE_AES_PSK,
    };
    const settings_t *settings = settings_get();
    bool open = settings->wifi_security == WIFI_SECURITY_OPEN;

    printf("wifi: connecting (last status %d)\n", cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA));
    int error = cyw43_arch_wifi_connect_async(settings->wifi_ssid, open ? NULL : settings->wifi_password,
                                              AUTH[settings->wifi_security]);
    if (error) {
        printf("wifi: connect failed, error %d\n", error);
    }
}

void network_poll(void) {
    if (!chip_started) {
        if (time_reached(next_connect)) {
            start_chip();
        }
        return;
    }
    if (sync_is_lost()) {
        printf("wifi: no time sync for too long, restarting the chip\n");
        network_restart();
        return;
    }

    cyw43_arch_poll();

    // The poll mode of the WiFi driver does not need this lock, but the SDK recommends it. It
    // is necessary if a later version uses a different mode.
    cyw43_arch_lwip_begin();

    bool was_up = network_is_up();
    update_addresses(&cyw43_state.netif[CYW43_ITF_STA]);
    if (was_up && !network_is_up()) {
        printf("wifi: connection lost\n");
        next_connect = get_absolute_time();
    }

    ntp_poll(ipv6_ready, ipv4_ready);
    server_check_poll(ipv6_ready, ipv4_ready);
    cyw43_arch_lwip_end();

    // Do not connect during a scan, because the chip cannot do the two tasks together.
    if (!network_is_up() && settings_get()->wifi_ssid[0] && time_reached(next_connect) && !network_scan_is_active()) {
        start_connection();
        next_connect = make_timeout_time_ms(WIFI_CONNECT_RETRY_MS);
    }
}

bool network_is_up(void) {
    return ipv4_ready || ipv6_ready;
}

void network_wait_until(absolute_time_t until) {
    // The network functions are not available when the chip is off.
    if (chip_started) {
        cyw43_arch_wait_for_work_until(until);
    } else {
        sleep_until(until);
    }
}

void network_get_status(network_status_t *status) {
    memset(status, 0, sizeof(*status));
    ntp_get_server(status->ntp_server, sizeof(status->ntp_server), status->ntp_address, sizeof(status->ntp_address));
    if (!chip_started) {
        status->wifi = "chip_error";
        return;
    }
    if (!settings_get()->wifi_ssid[0]) {
        status->wifi = "not_configured";
        return;
    }

    if (!network_is_up()) {
        switch (cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA)) {
            case CYW43_LINK_NONET:
                status->wifi = "not_found";
                break;
            case CYW43_LINK_BADAUTH:
                status->wifi = "wrong_password";
                break;
            default:
                status->wifi = "connecting";
        }
        return;
    }

    status->wifi = "connected";
    int32_t rssi;
    if (cyw43_wifi_get_rssi(&cyw43_state, &rssi) == 0) {
        status->rssi = rssi;
    }
    dns_servers_format(ipv6_ready, status->dns_servers, sizeof(status->dns_servers));
    const struct netif *netif = &cyw43_state.netif[CYW43_ITF_STA];
    char *text = status->addresses;
    size_t size = sizeof(status->addresses);
    if (ipv4_ready) {
        snprintf(text, size, "%s", ip4addr_ntoa(netif_ip4_addr(netif)));
    }
    for (int i = 0; i < LWIP_IPV6_NUM_ADDRESSES; i++) {
        if (ip6_addr_ispreferred(netif_ip6_addr_state(netif, i))) {
            size_t used = strlen(text);
            snprintf(text + used, size - used, "%s%s", used ? " " : "", ip6addr_ntoa(netif_ip6_addr(netif, i)));
        }
    }
}

#define SCAN_MAX_RESULTS 24

static network_scan_result_t scan_results[SCAN_MAX_RESULTS];
static size_t scan_count;
static absolute_time_t scan_deadline;

// The WiFi driver calls this function for each access point that it finds.
static int scan_callback(void *context, const cyw43_ev_scan_result_t *found) {
    (void)context;
    if (!found || found->ssid_len == 0 || found->ssid_len > 32 || memchr(found->ssid, 0, found->ssid_len)) {
        return 0;
    }
    char ssid[32 + 1] = {0};
    memcpy(ssid, found->ssid, found->ssid_len);

    // A network can have more than one access point. Keep the strongest signal.
    for (size_t i = 0; i < scan_count; i++) {
        if (strcmp(scan_results[i].ssid, ssid) == 0) {
            scan_results[i].rssi = MAX(scan_results[i].rssi, found->rssi);
            return 0;
        }
    }
    if (scan_count < SCAN_MAX_RESULTS) {
        network_scan_result_t *result = &scan_results[scan_count++];
        memcpy(result->ssid, ssid, sizeof(ssid));
        result->rssi = found->rssi;
        result->open = found->auth_mode == 0;
    }
    return 0;
}

bool network_scan_start(void) {
    if (!chip_started || network_scan_is_active()) {
        return false;
    }
    scan_count = 0;
    scan_deadline = make_timeout_time_ms(WIFI_SCAN_TIMEOUT_MS);
    cyw43_wifi_scan_options_t options = {0};
    return cyw43_wifi_scan(&cyw43_state, &options, NULL, scan_callback) == 0;
}

bool network_scan_is_active(void) {
    // If a scan stops with an error, the WiFi driver does not tell this. Without a time limit, the clock
    // then never connects again, because it does not connect during a scan.
    if (chip_started && cyw43_wifi_scan_active(&cyw43_state) && time_reached(scan_deadline)) {
        printf("wifi: the scan did not stop correctly\n");
        cyw43_state.wifi_scan_state = 0;
    }
    return chip_started && cyw43_wifi_scan_active(&cyw43_state);
}

const network_scan_result_t *network_scan_results(size_t *count) {
    *count = scan_count;
    return scan_results;
}
