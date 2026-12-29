#pragma once

// This file contains the default settings and the settings that are not in the setup page.
// The setup page (setup/index.html) changes the settings in the flash memory of the Pico.

// These defaults apply only if there are no settings in the flash memory.

// The time zone, and its rules in POSIX format.
#define DEFAULT_TIME_ZONE_NAME "Europe/Amsterdam"
#define DEFAULT_TIME_ZONE "CET-1CEST,M3.5.0,M10.5.0/3"

// The DNS servers of Quad9.
#define DEFAULT_DNS_IPV6_1 "2620:fe::fe"
#define DEFAULT_DNS_IPV6_2 "2620:fe::9"
#define DEFAULT_DNS_IPV4_1 "9.9.9.9"
#define DEFAULT_DNS_IPV4_2 "149.112.112.112"

// There is no default NTP server. The rules of the NTP Pool do not permit its general names
// as a default in firmware. Thus the setup page suggests them to the user.

// The brightness of the display, from 0 (off) to 255.
#define DEFAULT_BRIGHTNESS_DAY 80
#define DEFAULT_BRIGHTNESS_NIGHT 1
#define DEFAULT_NIGHT_BEGIN_HOUR 22
#define DEFAULT_NIGHT_END_HOUR 8

// The brightness of the RGB LED effects, from 0 (no effects) to 255.
#define DEFAULT_LED_BRIGHTNESS_DAY 30
#define DEFAULT_LED_BRIGHTNESS_NIGHT 0

// The setup page does not show the settings below.

// The WiFi chip permits only the channels 1 to 11 with a European country. An access point can also use
// the channels 12 and 13. The clock finds these only with the worldwide setting.
#define WIFI_COUNTRY CYW43_COUNTRY_WORLDWIDE
// The time between two tries to connect to WiFi.
#define WIFI_CONNECT_RETRY_MS (30 * 1000)

// A scan for WiFi networks usually takes 3 seconds. After this time, it is not active any more.
#define WIFI_SCAN_TIMEOUT_MS (15 * 1000)

// The time between two NTP syncs. The minimum is 15 seconds.
#define NTP_SYNC_INTERVAL_MS (5 * 60 * 1000)
// The time between two syncs with a server of the NTP Pool (pool.ntp.org). The rules of the
// NTP Pool permit a maximum of 4 or 5 requests each hour.
#define NTP_POOL_SYNC_INTERVAL_MS (15 * 60 * 1000)
// The clock gets the address of a host name from DNS at each sync. For the NTP Pool, the
// clock does this only one time in this interval.
#define NTP_POOL_LOOKUP_INTERVAL_MS (60 * 60 * 1000)
// The clock asks each DNS server this number of times. It waits this time for an answer. The second
// time, it waits two times longer.
#define DNS_ATTEMPTS 2
#define DNS_ANSWER_TIMEOUT_MS 1000
// The clock keeps an address until its lifetime ends, but not longer than one day. It also remembers
// for a short time that a name has no address of a type.
#define DNS_MAX_LIFETIME_S (24 * 60 * 60)
#define DNS_NO_ADDRESS_LIFETIME_S 60
// If a server does not give the time in this period, the clock uses the next server.
#define NTP_ANSWER_TIMEOUT_MS (30 * 1000)
// After this time, the clock tries a server with a higher preference again.
#define NTP_PREFERRED_RETRY_MS (60 * 60 * 1000)
// If no server answers, the clock waits. Each pause is two times longer than the previous
// pause, up to the maximum.
#define NTP_FIRST_PAUSE_MS (60 * 1000)
#define NTP_MAX_PAUSE_MS (16 * 60 * 1000)
// If there is no sync for this time, the firmware restarts the WiFi chip. This time must
// be much longer than NTP_SYNC_INTERVAL_MS.
#define NTP_LOST_RESTART_MS (3 * 60 * 60 * 1000)

// The check of a server on the setup page: the number of requests and the time between them.
#define SERVER_CHECK_ATTEMPTS 3
#define SERVER_CHECK_TIMEOUT_MS 1500

// Bluetooth stays on for this time without a connection.
#define BLUETOOTH_ON_TIME_MS (5 * 60 * 1000)
// The user must type the PIN in this time.
#define BLUETOOTH_PAIRING_TIMEOUT_MS (60 * 1000)

// A press of the BOOTSEL button that is shorter than the first time sets Bluetooth to on or off.
// A press that is longer than the second time does a factory reset. Between the two times, the
// display shows the remaining seconds.
#define BUTTON_SHORT_PRESS_MS 2000
#define BUTTON_LONG_PRESS_MS (10 * 1000)

// The maximum time that an operation on the flash memory waits for core 1. Core 1 can need 3 seconds
// to repair the display drivers. Refer to board_transfer_begin.
#define FLASH_TIMEOUT_MS 5000
