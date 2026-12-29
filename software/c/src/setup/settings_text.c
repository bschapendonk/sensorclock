// This file changes settings to text and text to settings. It does not use the hardware.

#include <stdio.h>
#include <string.h>

#include "setup/settings.h"

typedef enum { TYPE_TEXT, TYPE_NUMBER } field_type_t;

typedef struct {
    const char *key;
    field_type_t type;
    size_t offset;
    size_t size; // Only for text: the size of the buffer.
    int min;     // Only for numbers.
    int max;     // Only for numbers.
} field_t;

#define TEXT_FIELD(key, member) {key, TYPE_TEXT, offsetof(settings_t, member), sizeof(((settings_t *)0)->member), 0, 0}
#define NUMBER_FIELD(key, member, min, max) {key, TYPE_NUMBER, offsetof(settings_t, member), 1, min, max}

#define PASSWORD_KEY "wifi_password"

// Do not change a key. The flash memory of a Pico can contain it.
static const field_t FIELDS[] = {
    TEXT_FIELD("wifi_ssid", wifi_ssid),
    TEXT_FIELD(PASSWORD_KEY, wifi_password),
    NUMBER_FIELD("wifi_security", wifi_security, 0, WIFI_SECURITY_COUNT - 1),
    TEXT_FIELD("ntp_server1", ntp_server1),
    TEXT_FIELD("ntp_server2", ntp_server2),
    TEXT_FIELD("dns_ipv6_1", dns_ipv6_1),
    TEXT_FIELD("dns_ipv6_2", dns_ipv6_2),
    TEXT_FIELD("dns_ipv4_1", dns_ipv4_1),
    TEXT_FIELD("dns_ipv4_2", dns_ipv4_2),
    TEXT_FIELD("time_zone_name", time_zone_name),
    TEXT_FIELD("time_zone", time_zone),
    NUMBER_FIELD("brightness_day", display.brightness_day, 1, 255),
    NUMBER_FIELD("brightness_night", display.brightness_night, 0, 255),
    NUMBER_FIELD("night_begin_hour", display.night_begin_hour, 0, 23),
    NUMBER_FIELD("night_end_hour", display.night_end_hour, 0, 23),
    NUMBER_FIELD("led_brightness_day", display.led_brightness_day, 0, 255),
    NUMBER_FIELD("led_brightness_night", display.led_brightness_night, 0, 255),
    NUMBER_FIELD("led_wait_effect", display.led_wait_effect, 0, 1),
    NUMBER_FIELD("led_sync_effect", display.led_sync_effect, 0, 1),
    NUMBER_FIELD("led_hour_effect", display.led_hour_effect, 0, 1),
};

// Keys of an earlier firmware version. The firmware reads them but does not write them.
static const field_t OLD_FIELDS[] = {
    TEXT_FIELD("ntp_ipv6", ntp_server1),
    TEXT_FIELD("ntp_ipv4", ntp_server2),
};

#define FIELD_COUNT (sizeof(FIELDS) / sizeof(FIELDS[0]))

// Returns the value of a hexadecimal digit, or -1 if the character is not correct.
static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// Decodes a percent-encoded value. Control characters are not permitted. Returns false if
// the value is incorrect or too long.
static bool percent_decode(const char *value, size_t length, char *output, size_t size) {
    size_t used = 0;
    for (size_t i = 0; i < length; i++) {
        int c = (unsigned char)value[i];
        if (c == '%') {
            if (i + 2 >= length) return false;
            int high = hex_digit(value[i + 1]);
            int low = hex_digit(value[i + 2]);
            if (high < 0 || low < 0) return false;
            c = high * 16 + low;
            i += 2;
        }
        if (c < 0x20 || c == 0x7F || used + 1 >= size) return false;
        output[used++] = (char)c;
    }
    output[used] = '\0';
    return true;
}

// Reads a number with a maximum of three digits.
static bool parse_number(const char *value, size_t length, int *number) {
    if (length == 0 || length > 3) return false;
    *number = 0;
    for (size_t i = 0; i < length; i++) {
        if (value[i] < '0' || value[i] > '9') return false;
        *number = *number * 10 + value[i] - '0';
    }
    return true;
}

// Changes one setting. Returns false if the value is not correct.
static bool set_field(const field_t *field, const char *value, size_t length, settings_t *settings) {
    char *target = (char *)settings + field->offset;
    if (field->type == TYPE_TEXT) {
        char text[64];
        if (!percent_decode(value, length, text, field->size)) return false;
        memcpy(target, text, field->size);
        return true;
    }

    int number;
    if (!parse_number(value, length, &number) || number < field->min || number > field->max) return false;
    *(uint8_t *)target = (uint8_t)number;
    return true;
}

// Finds the description of a setting by its key. Returns NULL if the key is not known.
static const field_t *find_field(const field_t *fields, size_t count, const char *key, size_t key_length) {
    for (size_t i = 0; i < count; i++) {
        if (strlen(fields[i].key) == key_length && memcmp(fields[i].key, key, key_length) == 0) {
            return &fields[i];
        }
    }
    return NULL;
}

const char *settings_parse(const char *text, settings_t *settings) {
    while (*text) {
        size_t length = strcspn(text, " ");
        const char *equals = memchr(text, '=', length);
        if (equals) {
            size_t key_length = (size_t)(equals - text);
            const field_t *field = find_field(FIELDS, FIELD_COUNT, text, key_length);
            if (!field) {
                field = find_field(OLD_FIELDS, sizeof(OLD_FIELDS) / sizeof(OLD_FIELDS[0]), text, key_length);
            }
            if (field && !set_field(field, equals + 1, length - key_length - 1, settings)) {
                return field->key;
            }
            // Ignore an unknown key. It can come from a different firmware version.
        }
        text += length;
        text += strspn(text, " ");
    }
    return NULL;
}

bool settings_is_host(const char *text) {
    int labels = 0;
    bool only_numbers = true;
    bool numbers_correct = true;

    // A name has parts with dots between them. A dot at the end is also permitted.
    while (*text) {
        size_t length = strcspn(text, ".");
        if (length == 0 || text[0] == '-' || text[length - 1] == '-') return false;
        for (size_t i = 0; i < length; i++) {
            char c = text[i];
            bool digit = c >= '0' && c <= '9';
            if (!digit && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '-') return false;
            only_numbers = only_numbers && digit;
        }
        int number;
        numbers_correct = numbers_correct && parse_number(text, length, &number) && number <= 255;
        labels++;
        text += length;
        if (*text == '.') text++;
    }
    return labels > 0 && (!only_numbers || (labels == 4 && numbers_correct));
}

// Finds a value. Returns NULL if the text does not contain the key.
static const char *find_value(const char *text, const char *key, size_t *value_length) {
    size_t key_length = strlen(key);
    while (*text) {
        size_t length = strcspn(text, " ");
        if (length > key_length && memcmp(text, key, key_length) == 0 && text[key_length] == '=') {
            *value_length = length - key_length - 1;
            return text + key_length + 1;
        }
        text += length;
        text += strspn(text, " ");
    }
    return NULL;
}

bool settings_find_number(const char *text, const char *key, int max, int *number) {
    size_t length;
    const char *value = find_value(text, key, &length);
    return value && parse_number(value, length, number) && *number <= max;
}

bool settings_find_text(const char *text, const char *key, char *output, size_t size) {
    size_t length;
    const char *value = find_value(text, key, &length);
    return value && percent_decode(value, length, output, size);
}

bool settings_append(char *text, size_t size, const char *key, const char *value) {
    size_t used = strlen(text);
    int written = snprintf(text + used, size - used, "%s%s=", used ? " " : "", key);
    if (written < 0 || (size_t)written >= size - used) return false;
    used += (size_t)written;

    for (; *value; value++) {
        unsigned char c = (unsigned char)*value;
        bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                     c == '-' || c == '_' || c == '.' || c == '~';
        if (used + 4 > size) return false;
        used += (size_t)snprintf(text + used, size - used, plain ? "%c" : "%%%02X", c);
    }
    return true;
}

bool settings_format(const settings_t *settings, bool include_password, char *text, size_t size) {
    text[0] = '\0';
    for (size_t i = 0; i < FIELD_COUNT; i++) {
        const field_t *field = &FIELDS[i];
        const char *source = (const char *)settings + field->offset;
        if (strcmp(field->key, PASSWORD_KEY) == 0 && !include_password) continue;

        char number[4];
        if (field->type == TYPE_NUMBER) {
            snprintf(number, sizeof(number), "%u", *(const uint8_t *)source);
            source = number;
        }
        if (!settings_append(text, size, field->key, source)) return false;
    }
    return true;
}
