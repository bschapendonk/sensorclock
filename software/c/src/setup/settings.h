#pragma once

// This module keeps the settings of the user. The settings are in the flash memory of the
// Pico. Thus they stay available after a power failure and after a firmware update.
//
// The text format is a list of "key=value" fields with spaces between them. The flash
// memory, USB and the setup page use the same format. All special characters in a value
// are percent-encoded (UTF-8), for example %20 for a space.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The maximum length of all settings as text, with the end character.
#define SETTINGS_TEXT_SIZE 2048

#define SETTINGS_SERVER_LENGTH 63

typedef enum {
    WIFI_SECURITY_OPEN,
    WIFI_SECURITY_WPA2,
    WIFI_SECURITY_WPA2_WPA3,
    WIFI_SECURITY_WPA3,
    WIFI_SECURITY_COUNT
} wifi_security_t;

// The settings that core 1 uses.
typedef struct {
    uint8_t brightness_day;
    uint8_t brightness_night;
    uint8_t night_begin_hour;
    uint8_t night_end_hour;
    uint8_t led_brightness_day;
    uint8_t led_brightness_night;
    uint8_t led_wait_effect;
    uint8_t led_sync_effect;
    uint8_t led_hour_effect;
} display_settings_t;

typedef struct {
    char wifi_ssid[32 + 1];
    char wifi_password[63 + 1];
    uint8_t wifi_security;
    // An IPv6 address, an IPv4 address or a host name. The first server has preference.
    char ntp_server1[SETTINGS_SERVER_LENGTH + 1];
    char ntp_server2[SETTINGS_SERVER_LENGTH + 1];
    // The IP addresses of the DNS servers.
    char dns_ipv6_1[45 + 1];
    char dns_ipv6_2[45 + 1];
    char dns_ipv4_1[15 + 1];
    char dns_ipv4_2[15 + 1];
    char time_zone_name[40 + 1]; // Only for the setup page, for example Europe/Amsterdam.
    char time_zone[63 + 1];      // The rules in POSIX format.
    display_settings_t display;
} settings_t;

// Reads the settings from the flash memory. If there are none, the defaults apply.
void settings_init(void);

// Returns the current settings. Use this function only from core 0.
const settings_t *settings_get(void);

// Copies the settings for the display. The two cores can use this function.
void settings_get_display(display_settings_t *display);

// Changes the fields that are in the text. The other fields stay the same.
// Returns NULL, or a text that tells which field is incorrect.
const char *settings_parse(const char *text, settings_t *settings);

// Writes the settings as text. The password is only in the text if include_password is
// true. Returns false if the buffer is too small.
bool settings_format(const settings_t *settings, bool include_password, char *text, size_t size);

// Makes the settings active and writes them to the flash memory. Returns false if the
// flash memory does not contain the correct data after the write operation.
bool settings_save(const settings_t *settings);

// Returns true if the text is a correct host name or IPv4 address.
bool settings_is_host(const char *text);

// Finds a number from 0 to max in the text. Returns false if the text does not contain a
// correct number with this key.
bool settings_find_number(const char *text, const char *key, int max, int *number);

// Finds a text value. Returns false if the text does not contain a correct value with this key.
bool settings_find_text(const char *text, const char *key, char *output, size_t size);

// Erases all settings from the flash memory, also the WiFi password and the known Bluetooth
// devices, and uses the defaults. Call network_restart after this function.
// Returns false if the flash memory still contains settings.
bool settings_factory_reset(void);

// Adds " key=value" to a text, with a percent-encoded value. Returns false if the buffer
// is too small.
bool settings_append(char *text, size_t size, const char *key, const char *value);
