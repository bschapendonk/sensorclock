// This is the main program of the clock.
//
// Core 1 controls the display and the RGB LEDs. Core 0 does all other tasks. Thus the
// display does not stop when the WiFi chip starts or connects.

#include <stdio.h>

#include "board.h"
#include "config.h"
#include "display/digits.h"
#include "display/display.h"
#include "display/effects.h"
#include "display/preview.h"
#include "display/rgb_leds.h"
#include "hardware/watchdog.h"
#include "monitor.h"
#include "network/network.h"
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "setup/button.h"
#include "setup/settings.h"
#include "setup/setup.h"
#include "setup/setup_bluetooth.h"
#include "timekeeping.h"

#define REFRESH_MS 10      // Time between two updates of the display.
#define CHECK_MS 1000      // Time between two checks of the display drivers.
#define REPAIR_MS 5000     // Time between two checks when a repair was not successful.
#define STATUS_MS 10000    // Time between two status lines on USB serial.
#define NETWORK_POLL_MS 20 // Maximum time between two calls of network_poll.
#define WATCHDOG_MS 8000   // The hardware maximum is 8388 ms.

// The time without power that resets the display drivers.
#define POWER_OFF_MS 3000
// After the first try, do only one power restart for this number of repairs.
#define POWER_RESTART_INTERVAL 12

// Core 1 increases this number at each update. Core 0 uses it to monitor core 1.
static volatile uint32_t display_refreshes;

// Core 0 writes a number from 0 to 999999 to show it in place of the time, or NO_NUMBER.
#define NO_NUMBER -1
static volatile int32_t display_number = NO_NUMBER;
static volatile bool bluetooth_on;

static void show_values(uint8_t hour, uint8_t minute, uint8_t second, bool dot, float brightness) {
    display_write(DISPLAY_HOUR, hour, false, brightness);
    display_write(DISPLAY_MINUTE, minute, false, brightness);
    display_write(DISPLAY_SECOND, second, dot, brightness);
}

// Shows dashes and slowly changes the brightness. This shows that the clock operates
// but does not have the time.
static void show_dashes(const display_settings_t *settings, const preview_t *preview) {
    // The minimum is 1. Thus the dashes do not go fully off.
    float brightness = 1.0f + effects_breath() * (float)(settings->brightness_day - 1);
    if (preview->display_active) {
        brightness = preview->display_brightness;
    }
    show_values(DIGITS_DASHES, DIGITS_DASHES, DIGITS_DASHES, false, brightness);
    effects_update_leds(false, 0, false, settings, preview, bluetooth_on);
}

static bool is_night(int hour, const display_settings_t *settings) {
    int begin = settings->night_begin_hour;
    int end = settings->night_end_hour;
    // Usually, the night includes midnight.
    return begin <= end ? hour >= begin && hour < end : hour >= begin || hour < end;
}

// Shows a PIN or the remaining seconds before a factory reset.
static void show_number(int32_t number, const display_settings_t *settings) {
    show_values((uint8_t)(number / 10000), (uint8_t)(number / 100 % 100), (uint8_t)(number % 100), false,
                settings->brightness_day);
}

// Shows the local time, or dashes before the first sync.
static void show_time(void) {
    display_settings_t settings;
    settings_get_display(&settings);
    preview_t preview;
    preview_get(&preview);

    int32_t number = display_number;
    if (number != NO_NUMBER) {
        show_number(number, &settings);
        return;
    }

    struct tm now;
    uint32_t milliseconds;
    if (!timekeeping_get_local(&now, &milliseconds)) {
        show_dashes(&settings, &preview);
        return;
    }

    bool night = is_night(now.tm_hour, &settings);
    uint8_t brightness = night ? settings.brightness_night : settings.brightness_day;
    if (preview.display_active) {
        brightness = preview.display_brightness;
    }
    // The last decimal point is on during the second half of each second.
    show_values((uint8_t)now.tm_hour, (uint8_t)now.tm_min, (uint8_t)now.tm_sec, milliseconds >= 500, brightness);
    effects_update_leds(true, now.tm_hour, night, &settings, &preview, bluetooth_on);
}

// Returns the first driver with a problem, or -1 if all drivers are correct.
static int find_bad_driver(void) {
    for (int i = 0; i < DISPLAY_COUNT; i++) {
        if (!display_check(i)) {
            return i;
        }
    }
    return -1;
}

// Repairs the display drivers, for example after a power failure of the clock board. This
// is not necessary for the RGB LEDs, because show_time sends their data at each update.
// Returns false if the repair was not successful.
static bool check_board(void) {
    static uint32_t failures;

    int driver = find_bad_driver();
    if (driver < 0) {
        failures = 0;
        return true;
    }
    printf("display: driver %d is not correct, starting again\n", driver);
    display_init();
    if (find_bad_driver() < 0) {
        printf("display: correct again\n");
        return true;
    }

    // The display is dark during this step. Thus do not do it each time.
    if (failures++ % POWER_RESTART_INTERVAL == 0) {
        printf("display: restarting the 3V3 supply\n");
        board_restart_3v3(POWER_OFF_MS);
        display_init();
        if (find_bad_driver() < 0) {
            printf("display: correct again\n");
            return true;
        }
    }
    return false;
}

// The main loop of core 1.
static void display_core(void) {
    // This lets core 0 stop core 1 for a short time when it writes to the flash memory.
    flash_safe_execute_core_init();

    absolute_time_t next_check = get_absolute_time();
    while (true) {
        absolute_time_t next_refresh = make_timeout_time_ms(REFRESH_MS);
        board_transfer_begin();
        if (time_reached(next_check)) {
            next_check = make_timeout_time_ms(check_board() ? CHECK_MS : REPAIR_MS);
        }
        show_time();
        display_refreshes++;
        monitor_core1();
        board_transfer_end();
        // Do not use sleep_until. Its timer interrupt operates on core 0. Core 1 must also continue when core 0
        // stops.
        busy_wait_until(next_refresh);
    }
}

// Prints the condition of WiFi and NTP on USB serial. The setup page adds the time.
static void print_status(void) {
    const char *wifi = network_is_up() ? "up" : "down";
    uint64_t last_sync_us = timekeeping_last_sync_us();
    if (last_sync_us) {
        printf("status: wifi %s, last sync %lu s ago\n", wifi, (unsigned long)((time_us_64() - last_sync_us) / 1000000));
    } else {
        printf("status: wifi %s, no sync\n", wifi);
    }
}

// Processes the BOOTSEL button and tells core 1 which number it must show.
static void poll_button(void) {
    button_event_t event = button_poll();
    if (event == BUTTON_SHORT_PRESS) {
        bluetooth_enable(!bluetooth_is_enabled());
    } else if (event == BUTTON_LONG_PRESS) {
        printf("button: factory reset\n");
        setup_factory_reset();
    }

    uint32_t hold_ms = button_hold_ms();
    if (hold_ms >= BUTTON_SHORT_PRESS_MS) {
        display_number = (int32_t)((BUTTON_LONG_PRESS_MS - MIN(hold_ms, BUTTON_LONG_PRESS_MS) + 999) / 1000);
    } else {
        display_number = bluetooth_pin();
    }
    bluetooth_on = bluetooth_is_enabled();
}

// The startup and the main loop of core 0.
int main(void) {
    // Start USB first. Thus the serial port is available if a subsequent step fails.
    stdio_init_all();
    monitor_init();
    rgb_leds_init();
    board_init();
    display_init();
    settings_init();
    timekeeping_set_time_zone(settings_get()->time_zone);
    // Start the watchdog before the steps that can stop. Core 1 needs 3 seconds if it must restart the
    // 3V3 supply.
    watchdog_enable(WATCHDOG_MS, true);
    // From this point, only core 1 uses the display and the RGB LEDs.
    multicore_launch_core1(display_core);
    // An operation on the flash memory is possible only after the start of core 1.
    while (display_refreshes == 0) {
        tight_loop_contents();
    }
    watchdog_update();
    monitor_core0(PART_NETWORK);
    network_init();

    uint32_t seen_refreshes = display_refreshes;
    absolute_time_t next_status = get_absolute_time();
    while (true) {
        // Reset the watchdog only if core 1 also operates. Thus the watchdog restarts
        // the Pico when one of the two cores stops.
        if (display_refreshes != seen_refreshes) {
            seen_refreshes = display_refreshes;
            watchdog_update();
        }
        monitor_core0(PART_NETWORK);
        network_poll();
        monitor_core0(PART_SETUP);
        setup_poll();
        bluetooth_poll();
        monitor_core0(PART_BUTTON);
        poll_button();
        if (time_reached(next_status)) {
            next_status = make_timeout_time_ms(STATUS_MS);
            print_status();
        }
        monitor_core0(PART_NETWORK);
        network_wait_until(make_timeout_time_ms(NETWORK_POLL_MS));
    }
}
