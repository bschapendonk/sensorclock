#include "setup/setup.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "display/preview.h"
#include "lwip/ip_addr.h"
#include "monitor.h"
#include "network/device_name.h"
#include "network/network.h"
#include "network/server_check.h"
#include "pico/stdlib.h"
#include "pico/version.h"
#include "setup/settings.h"
#include "setup/setup_bluetooth.h"
#include "timekeeping.h"
#include "version.h"

// The maximum time between two characters of one message.
#define CHARACTER_TIMEOUT_US 5000
#define RESTART_DELAY_MS 500
// The setup page sends this character (CAN) first. A previous connection possibly stopped in the middle of a
// message. The clock must not use the first part of that message.
#define NEW_CONNECTION 0x18

static setup_input_t usb_input;

// The connection that receives the current answer.
static setup_output_t current_output;

// The number of the scan message that waits for its answer.
static bool scan_active;
static unsigned long scan_number;
static setup_output_t scan_output;

// The server check message that waits for its answer.
static bool check_active;
static unsigned long check_number;
static setup_output_t check_output;

// Sends a line through USB.
static void send_usb(const char *line) {
    printf("%s\n", line);
}

// The network restarts after a factory reset. Wait some time, because Bluetooth must first send
// the answer.
static bool restart_needed;
static absolute_time_t restart_time;

// Sends a line to the connection that sent the message. The parameters are the same as for printf.
static void send_answer(const char *format, ...) {
    static char text[SETTINGS_TEXT_SIZE + 64];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    current_output(text);
}

// Tells the setup page that the command was not successful.
static void send_error(unsigned long number, const char *message) {
    char text[200] = "";
    settings_append(text, sizeof(text), "message", message);
    send_answer("@%lu error %s", number, text);
}

// Sends all settings, but not the WiFi password.
static void handle_get(unsigned long number) {
    static char text[SETTINGS_TEXT_SIZE];
    const settings_t *settings = settings_get();
    settings_format(settings, false, text, sizeof(text));
    settings_append(text, sizeof(text), "wifi_password_set", settings->wifi_password[0] ? "1" : "0");
    if (current_output == bluetooth_send_line) {
        char number_text[8];
        snprintf(number_text, sizeof(number_text), "%u", (unsigned)bluetooth_max_write());
        settings_append(text, sizeof(text), "max_write", number_text);
    }
    send_answer("@%lu ok %s", number, text);
}

// Returns true if the text is an IPv6 address, an IPv4 address, a host name or empty.
static bool is_server(const char *text) {
    ip6_addr_t address;
    return !text[0] || settings_is_host(text) || (strchr(text, ':') && ip6addr_aton(text, &address));
}

// Returns true if the text is an IPv6 address or empty.
static bool is_ipv6(const char *text) {
    ip6_addr_t address;
    return !text[0] || (strchr(text, ':') && ip6addr_aton(text, &address));
}

// Returns true if the text is an IPv4 address or empty.
static bool is_ipv4(const char *text) {
    ip4_addr_t address;
    return !text[0] || (settings_is_host(text) && ip4addr_aton(text, &address));
}

// Examines settings that depend on each other. Returns NULL if they are correct.
static const char *find_settings_error(const settings_t *settings) {
    if (settings->wifi_ssid[0] && settings->wifi_security != WIFI_SECURITY_OPEN && strlen(settings->wifi_password) < 8) {
        return "The WiFi password must have 8 to 63 characters";
    }
    if (!is_server(settings->ntp_server1)) {
        return "The first time server is not correct";
    }
    if (!is_server(settings->ntp_server2)) {
        return "The second time server is not correct";
    }
    if (!settings->ntp_server1[0] && !settings->ntp_server2[0]) {
        return "There is no time server";
    }
    if (!is_ipv6(settings->dns_ipv6_1) || !is_ipv6(settings->dns_ipv6_2)) {
        return "A DNS server is not a correct IPv6 address";
    }
    if (!is_ipv4(settings->dns_ipv4_1) || !is_ipv4(settings->dns_ipv4_2)) {
        return "A DNS server is not a correct IPv4 address";
    }
    if (!settings->dns_ipv6_1[0] && !settings->dns_ipv6_2[0] && !settings->dns_ipv4_1[0] && !settings->dns_ipv4_2[0]) {
        return "There is no DNS server";
    }
    if (!settings->time_zone[0]) {
        return "There is no time zone";
    }
    return NULL;
}

// Returns true if the clock must connect again because of the new settings.
static bool network_changed(const settings_t *a, const settings_t *b) {
    return strcmp(a->wifi_ssid, b->wifi_ssid) != 0 || strcmp(a->wifi_password, b->wifi_password) != 0 ||
           a->wifi_security != b->wifi_security || strcmp(a->ntp_server1, b->ntp_server1) != 0 ||
           strcmp(a->ntp_server2, b->ntp_server2) != 0 || strcmp(a->dns_ipv6_1, b->dns_ipv6_1) != 0 ||
           strcmp(a->dns_ipv6_2, b->dns_ipv6_2) != 0 || strcmp(a->dns_ipv4_1, b->dns_ipv4_1) != 0 ||
           strcmp(a->dns_ipv4_2, b->dns_ipv4_2) != 0;
}

// Examines the new settings, saves them and uses them.
static void handle_set(unsigned long number, const char *fields) {
    settings_t old = *settings_get();
    settings_t new = old;

    // Examine all fields before one of them becomes active.
    const char *field = settings_parse(fields, &new);
    if (field) {
        char message[80];
        snprintf(message, sizeof(message), "The value of %s is not correct", field);
        send_error(number, message);
        return;
    }
    const char *error = find_settings_error(&new);
    if (error) {
        send_error(number, error);
        return;
    }

    // Use the new settings, also if the flash memory has an error.
    bool saved = settings_save(&new);
    preview_stop();
    timekeeping_set_time_zone(new.time_zone);
    if (saved) {
        send_answer("@%lu ok", number);
    } else {
        send_error(number, "The clock uses the settings, but cannot write them to its memory");
    }
    if (network_changed(&old, &new)) {
        network_reconnect();
    }
}

bool setup_factory_reset(void) {
    bool erased = settings_factory_reset();
    preview_stop();
    timekeeping_set_time_zone(settings_get()->time_zone);
    restart_needed = true;
    restart_time = make_timeout_time_ms(RESTART_DELAY_MS);
    return erased;
}

// Erases all settings.
static void handle_factory_reset(unsigned long number) {
    bool erased = setup_factory_reset();
    if (erased) {
        send_answer("@%lu ok", number);
    } else {
        send_error(number, "The clock cannot erase its memory");
    }
}

// Shows a brightness or an effect on the clock. Without a field, the preview stops.
static void handle_preview(unsigned long number, const char *fields) {
    int brightness, effect;
    if (!*fields) {
        preview_stop();
    } else if (settings_find_number(fields, "display_brightness", 255, &brightness)) {
        preview_display((uint8_t)brightness);
    } else if (settings_find_number(fields, "effect", PREVIEW_EFFECT_COUNT - 1, &effect) &&
               settings_find_number(fields, "led_brightness", 255, &brightness)) {
        preview_leds((preview_effect_t)effect, (uint8_t)brightness);
    } else {
        send_error(number, "The clock cannot show this preview");
        return;
    }
    send_answer("@%lu ok", number);
}

// Adds " key=number" to a text.
static void append_number(char *text, size_t size, const char *key, long value) {
    char number[16];
    snprintf(number, sizeof(number), "%ld", value);
    settings_append(text, size, key, number);
}

// Sends the time, the condition of the network and the data of the firmware.
static void handle_status(unsigned long number) {
    static char text[1536];
    text[0] = '\0';

    struct tm now;
    uint32_t milliseconds;
    if (timekeeping_get_local(&now, &milliseconds)) {
        char time[40];
        strftime(time, sizeof(time), "%Y-%m-%d %H:%M:%S %Z", &now);
        settings_append(text, sizeof(text), "time", time);
        append_number(text, sizeof(text), "sync_age", (long)((time_us_64() - timekeeping_last_sync_us()) / 1000000));
    }
    settings_append(text, sizeof(text), "name", device_name_get());
    append_number(text, sizeof(text), "uptime", (long)(time_us_64() / 1000000));

    settings_append(text, sizeof(text), "version", FIRMWARE_VERSION);
    settings_append(text, sizeof(text), "sdk", PICO_SDK_VERSION_STRING);
    settings_append(text, sizeof(text), "built", __DATE__ " " __TIME__);
    const char *stopped = monitor_stopped_part();
    settings_append(text, sizeof(text), "restart", stopped ? "watchdog" : "normal");
    if (stopped) settings_append(text, sizeof(text), "stopped", stopped);

    network_status_t status;
    network_get_status(&status);
    settings_append(text, sizeof(text), "wifi", status.wifi);
    if (status.rssi) append_number(text, sizeof(text), "rssi", status.rssi);
    settings_append(text, sizeof(text), "addresses", status.addresses);
    settings_append(text, sizeof(text), "ntp_server", status.ntp_server);
    settings_append(text, sizeof(text), "ntp_address", status.ntp_address);
    settings_append(text, sizeof(text), "dns_servers", status.dns_servers);
    send_answer("@%lu ok %s", number, text);
}

// Starts a search for WiFi networks. The function send_scan_result sends the answer.
static void handle_scan(unsigned long number) {
    // If a scan is active for a previous connection, use its results.
    if (!network_scan_is_active() && !network_scan_start()) {
        send_error(number, "The WiFi chip cannot start a scan");
        return;
    }
    scan_active = true;
    scan_number = number;
    scan_output = current_output;
}

// Sends the results when the scan is complete.
static void send_scan_result(void) {
    if (!scan_active || network_scan_is_active()) {
        return;
    }
    scan_active = false;
    current_output = scan_output;
    size_t count;
    const network_scan_result_t *results = network_scan_results(&count);
    for (size_t i = 0; i < count; i++) {
        char text[160] = "";
        settings_append(text, sizeof(text), "ssid", results[i].ssid);
        append_number(text, sizeof(text), "rssi", results[i].rssi);
        append_number(text, sizeof(text), "open", results[i].open);
        send_answer("@%lu network %s", scan_number, text);
    }
    send_answer("@%lu ok", scan_number);
}

// Starts the check of a server. The function send_check_result sends the answer.
static void handle_check(unsigned long number, const char *fields) {
    char server[SETTINGS_SERVER_LENGTH + 1], name[SETTINGS_SERVER_LENGTH + 1];
    if (settings_find_text(fields, "ntp", server, sizeof(server)) && server[0] && is_server(server)) {
        server_check_start_ntp(server);
    } else if (settings_find_text(fields, "dns", server, sizeof(server)) && server[0] && (is_ipv6(server) || is_ipv4(server)) &&
               settings_find_text(fields, "name", name, sizeof(name)) && settings_is_host(name)) {
        ip_addr_t address;
        ipaddr_aton(server, &address);
        server_check_start_dns(&address, name);
    } else {
        send_error(number, "This is not a correct address or name");
        return;
    }
    check_active = true;
    check_number = number;
    check_output = current_output;
}

// Sends the result when the check is complete.
static void send_check_result(void) {
    if (!check_active || server_check_is_active()) {
        return;
    }
    check_active = false;
    current_output = check_output;
    const server_check_t *check = server_check_get();
    for (int i = 0; i < check->count; i++) {
        const address_check_t *item = &check->addresses[i];
        char text[128] = "";
        settings_append(text, sizeof(text), "address", ipaddr_ntoa(&item->address));
        settings_append(text, sizeof(text), "result", server_check_result_name(item->result));
        if (item->result == CHECK_OK) append_number(text, sizeof(text), "milliseconds", item->milliseconds);
        send_answer("@%lu address %s", check_number, text);
    }
    send_answer("@%lu ok result=%s", check_number, server_check_result_name(check->result));
}

// Finds the command in a message and starts the correct function.
static void handle_message(char *text) {
    if (text[0] != '@') {
        return;
    }
    preview_keep_active();
    // Divide the message "@<number> <command> <fields>" into its three parts.
    char *command;
    unsigned long number = strtoul(text + 1, &command, 10);
    command += strspn(command, " ");
    char *fields = command + strcspn(command, " ");
    if (*fields) {
        *fields++ = '\0';
    }

    if (strcmp(command, "get") == 0) {
        handle_get(number);
    } else if (strcmp(command, "set") == 0) {
        handle_set(number, fields);
    } else if (strcmp(command, "factory_reset") == 0) {
        handle_factory_reset(number);
    } else if (strcmp(command, "preview") == 0) {
        handle_preview(number, fields);
    } else if (strcmp(command, "status") == 0) {
        handle_status(number);
    } else if (strcmp(command, "scan") == 0) {
        handle_scan(number);
    } else if (strcmp(command, "check") == 0) {
        handle_check(number, fields);
    } else {
        send_error(number, "The clock does not know this command");
    }
}

void setup_input_reset(setup_input_t *input) {
    memset(input, 0, sizeof(*input));
}

// Removes all data of the previous connection.
static void start_new_connection(setup_input_t *input, setup_output_t output) {
    setup_input_reset(input);
    if (scan_output == output) scan_active = false;
    if (check_output == output) check_active = false;
}

void setup_input_add(setup_input_t *input, char c, setup_output_t output) {
    if (c == NEW_CONNECTION) {
        start_new_connection(input, output);
        return;
    }
    if (c != '\n' && c != '\r') {
        if (input->length < sizeof(input->line) - 1) {
            input->line[input->length++] = c;
        } else {
            input->too_long = true;
        }
        return;
    }
    if (input->length > 0 && !input->too_long) {
        current_output = output;
        handle_message(input->line);
    }
    // The message can contain the WiFi password. Do not keep it.
    setup_input_reset(input);
}

void setup_poll(void) {
    if (restart_needed && time_reached(restart_time)) {
        restart_needed = false;
        network_restart();
    }
    send_scan_result();
    send_check_result();

    int c;
    while ((c = getchar_timeout_us(usb_input.length ? CHARACTER_TIMEOUT_US : 0)) >= 0) {
        setup_input_add(&usb_input, (char)c, send_usb);
        if (usb_input.length == 0) {
            return;
        }
    }
}
