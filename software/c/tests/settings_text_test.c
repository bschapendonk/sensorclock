#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "setup/settings.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            printf("line %d: %s is not correct\n", __LINE__, #condition); \
            exit(1);                                                      \
        }                                                                 \
    } while (0)

// The parser must not change the memory before and after the settings.
typedef struct {
    uint8_t before[32];
    settings_t settings;
    uint8_t after[32];
} protected_settings_t;

static bool is_unchanged(const uint8_t memory[32]) {
    for (int i = 0; i < 32; i++) {
        if (memory[i] != 0xA5) return false;
    }
    return true;
}

// All texts must have an end, and all numbers must be in their range.
static void check_settings(const settings_t *s) {
    CHECK(memchr(s->wifi_ssid, 0, sizeof(s->wifi_ssid)) && memchr(s->wifi_password, 0, sizeof(s->wifi_password)));
    CHECK(memchr(s->ntp_server1, 0, sizeof(s->ntp_server1)) && memchr(s->ntp_server2, 0, sizeof(s->ntp_server2)));
    CHECK(memchr(s->dns_ipv6_1, 0, sizeof(s->dns_ipv6_1)) && memchr(s->dns_ipv6_2, 0, sizeof(s->dns_ipv6_2)));
    CHECK(memchr(s->dns_ipv4_1, 0, sizeof(s->dns_ipv4_1)) && memchr(s->dns_ipv4_2, 0, sizeof(s->dns_ipv4_2)));
    CHECK(memchr(s->time_zone_name, 0, sizeof(s->time_zone_name)) && memchr(s->time_zone, 0, sizeof(s->time_zone)));
    CHECK(s->wifi_security < WIFI_SECURITY_COUNT);
    CHECK(s->display.brightness_day >= 1 && s->display.night_begin_hour <= 23 && s->display.night_end_hour <= 23);
    CHECK(s->display.led_wait_effect <= 1 && s->display.led_sync_effect <= 1 && s->display.led_hour_effect <= 1);
}

static settings_t parse(const char *text, const char **error) {
    settings_t settings = {.display.brightness_day = 80};
    // The copy has the exact size. Thus the address sanitizer finds a read operation after the end.
    char *copy = strdup(text);
    *error = settings_parse(copy, &settings);
    free(copy);
    return settings;
}

static void test_values(void) {
    const char *error;
    settings_t s = parse("wifi_ssid=My%20WiFi%F0%9F%8C%98 brightness_day=255 night_end_hour=8 unknown=1", &error);
    CHECK(!error && strcmp(s.wifi_ssid, "My WiFi\xF0\x9F\x8C\x98") == 0);
    CHECK(s.display.brightness_day == 255 && s.display.night_end_hour == 8);

    // The keys of an earlier version.
    s = parse("ntp_ipv6=fd00::1 ntp_ipv4=10.0.0.1", &error);
    CHECK(!error && strcmp(s.ntp_server1, "fd00::1") == 0 && strcmp(s.ntp_server2, "10.0.0.1") == 0);

    // The maximum length of a WiFi name is 32 bytes.
    s = parse("wifi_ssid=12345678901234567890123456789012", &error);
    CHECK(!error && strlen(s.wifi_ssid) == 32);
    parse("wifi_ssid=123456789012345678901234567890123", &error);
    CHECK(error);

    static const char *const INCORRECT[] = {
        "brightness_day=0",    "brightness_day=256", "brightness_day=-1", "brightness_day=", "night_begin_hour=24",
        "led_wait_effect=2",   "wifi_ssid=%",        "wifi_ssid=%2",      "wifi_ssid=%GG",   "wifi_ssid=a%00b",
        "ntp_server1=a%0Ab",   "wifi_security=4",    "brightness_day=1x",
    };
    for (size_t i = 0; i < sizeof(INCORRECT) / sizeof(INCORRECT[0]); i++) {
        parse(INCORRECT[i], &error);
        if (!error) printf("accepted: %s\n", INCORRECT[i]);
        CHECK(error);
    }
}

static void test_hosts(void) {
    CHECK(settings_is_host("ntp.example.com") && settings_is_host("ntp.example.com.") && settings_is_host("10.0.0.1"));
    CHECK(settings_is_host("2.pool.ntp.org") && settings_is_host("router"));
    CHECK(!settings_is_host("") && !settings_is_host(".") && !settings_is_host("a..b") && !settings_is_host("-a.b"));
    CHECK(!settings_is_host("a b") && !settings_is_host("10.0.0.256") && !settings_is_host("10.0.1") && !settings_is_host("fd00::1"));
}

// The clock must read the same settings that it wrote to the flash memory.
static void test_write_and_read(void) {
    for (int i = 0; i < 20000; i++) {
        settings_t a = {.display.brightness_day = (uint8_t)(1 + rand() % 255)}, b = {0};
        // Any byte is possible in a WiFi name, but not a control character.
        for (int j = rand() % 33; j > 0; j--) a.wifi_ssid[j - 1] = (char)(0x20 + rand() % 0x5F + (rand() % 2 ? 0x80 : 0));
        for (int j = rand() % 64; j > 0; j--) a.wifi_password[j - 1] = (char)(0x20 + rand() % 0x5F);
        a.display.night_begin_hour = (uint8_t)(rand() % 24);
        char text[SETTINGS_TEXT_SIZE];
        CHECK(settings_format(&a, true, text, sizeof(text)));
        CHECK(settings_parse(text, &b) == NULL && strcmp(a.wifi_ssid, b.wifi_ssid) == 0);
        CHECK(strcmp(a.wifi_password, b.wifi_password) == 0 && memcmp(&a.display, &b.display, sizeof(a.display)) == 0);
        // The setup page must never receive the password.
        CHECK(settings_format(&a, false, text, sizeof(text)) && !strstr(text, "wifi_password"));
    }
    // The longest possible settings must fit in the flash memory.
    settings_t longest;
    memset(&longest, 0xFF, sizeof(longest));
    char *const texts[] = {longest.wifi_ssid, longest.wifi_password, longest.ntp_server1, longest.ntp_server2, longest.dns_ipv6_1,
                           longest.dns_ipv6_2, longest.dns_ipv4_1, longest.dns_ipv4_2, longest.time_zone_name, longest.time_zone};
    const size_t sizes[] = {33, 64, SETTINGS_SERVER_LENGTH + 1, SETTINGS_SERVER_LENGTH + 1, 46, 46, 16, 16, 41, 64};
    for (int i = 0; i < 10; i++) texts[i][sizes[i] - 1] = '\0';
    char text[SETTINGS_TEXT_SIZE];
    CHECK(settings_format(&longest, true, text, sizeof(text)));
    printf("the longest settings have %zu of %d characters\n", strlen(text), SETTINGS_TEXT_SIZE);
    // A buffer that is too small must give an error, and not a write operation after its end.
    for (size_t size = 1; size < 400; size++) {
        char *small = malloc(size);
        CHECK(!settings_format(&longest, true, small, size));
        free(small);
    }
}

static void test_random_messages(int count) {
    static const char MESSAGE[] = "wifi_ssid=Home%20net wifi_password=secret%21pass wifi_security=1 ntp_server1=ntp.example.com "
                                  "dns_ipv6_1=2620%3Afe%3A%3Afe time_zone=CET-1CEST%2CM3.5.0%2CM10.5.0%2F3 brightness_day=80 night_begin_hour=22";
    static const char USEFUL[] = "%= 09aFg.-:\x01\xFF";
    for (int i = 0; i < count; i++) {
        size_t length = strlen(MESSAGE);
        char text[sizeof(MESSAGE)];
        memcpy(text, MESSAGE, sizeof(text));
        for (int j = rand() % 8; j >= 0; j--) {
            text[(size_t)rand() % length] = rand() % 2 ? USEFUL[(size_t)rand() % (sizeof(USEFUL) - 1)] : (char)(1 + rand() % 255);
        }
        text[(size_t)rand() % (length + 1)] = '\0';

        protected_settings_t p = {.settings.display.brightness_day = 80};
        memset(p.before, 0xA5, sizeof(p.before));
        memset(p.after, 0xA5, sizeof(p.after));
        char *copy = strdup(text);
        settings_parse(copy, &p.settings);
        int number;
        char value[SETTINGS_SERVER_LENGTH + 1];
        if (settings_find_number(copy, "brightness_day", 255, &number)) CHECK(number >= 0 && number <= 255);
        if (settings_find_text(copy, "ntp_server1", value, sizeof(value))) settings_is_host(value);
        free(copy);
        CHECK(is_unchanged(p.before) && is_unchanged(p.after));
        check_settings(&p.settings);
    }
}

int main(int argc, char **argv) {
    srand(1);
    test_values();
    test_hosts();
    test_write_and_read();
    test_random_messages(argc > 1 ? atoi(argv[1]) : 200000);
    printf("all tests are successful\n");
}
