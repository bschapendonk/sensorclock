#pragma once

// This module controls WiFi and NTP. Use it only from core 0.

#include <stdbool.h>
#include <stddef.h>

#include "pico/time.h"

// Starts the WiFi chip. The function network_poll makes the connection.
void network_init(void);

// Operates the network. It connects to WiFi, connects again after a failure, and
// controls the NTP client. Call this function frequently.
void network_poll(void);

// Restarts the WiFi chip and connects with the current settings. This stops Bluetooth.
void network_restart(void);

// Connects to WiFi again with the current settings. Bluetooth continues.
void network_reconnect(void);

typedef struct {
    const char *wifi;       // The condition of the connection.
    int rssi;               // The signal level in dBm, or 0 if there is no connection.
    char addresses[256];    // The IP addresses with spaces between them.
    char ntp_server[64];    // The NTP server in use, or an empty text.
    char ntp_address[48];   // The IP address of this server.
    char dns_servers[192];  // The DNS servers with spaces between them.
} network_status_t;

// Gets the condition of the network for the setup page.
void network_get_status(network_status_t *status);

typedef struct {
    char ssid[32 + 1];
    int rssi;
    bool open; // The network has no password.
} network_scan_result_t;

// Starts a search for WiFi networks. The search takes some seconds.
bool network_scan_start(void);
// Returns true until the search is complete.
bool network_scan_is_active(void);

// Returns the networks that the last search found.
const network_scan_result_t *network_scan_results(size_t *count);

// Waits until the given time, or until there is network data to process.
void network_wait_until(absolute_time_t until);

// Returns true if the Pico has an IPv4 or IPv6 address that it can use.
bool network_is_up(void);
