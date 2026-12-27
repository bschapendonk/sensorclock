// This is the hardware test. It does not use WiFi. The display shows 12 34 56 and then
// 88 88 88, and the last decimal point flashes. The test prints the status of the
// display drivers on USB serial.

#include <stdio.h>

#include "board.h"
#include "display/display.h"
#include "display/rgb_leds.h"
#include "pico/stdlib.h"

#define BRIGHTNESS 80

// The numbers for the hours, the minutes and the seconds. The first pattern shows the
// position of each digit. The second pattern shows all segments.
static const uint8_t PATTERNS[][DISPLAY_COUNT] = {{12, 34, 56}, {88, 88, 88}};

int main(void) {
    // Start USB first. Thus the serial port is available if board_init fails.
    stdio_init_all();
    rgb_leds_init();
    board_init();

    bool ready = false;
    for (uint32_t tick = 0;; tick++) {
        // The clock board can get power after the Pico. Thus set the LEDs to off each
        // time, and start the display again after a failure.
        rgb_leds_off();
        if (!ready) {
            ready = display_init();
        }

        // Change the pattern every 6 ticks (3 seconds).
        const uint8_t *pattern = PATTERNS[tick / 6 % count_of(PATTERNS)];
        bool ok[DISPLAY_COUNT];
        for (int i = 0; i < DISPLAY_COUNT; i++) {
            bool dot = i == DISPLAY_SECOND && tick % 2;
            ok[i] = display_check(i) && display_write(i, pattern[i], dot, BRIGHTNESS);
            ready = ready && ok[i];
        }

        printf("hour (0x71): %s, minute (0x01): %s, second (0x02): %s\n",
               ok[DISPLAY_HOUR] ? "ok" : "FAIL",
               ok[DISPLAY_MINUTE] ? "ok" : "FAIL",
               ok[DISPLAY_SECOND] ? "ok" : "FAIL");
        sleep_ms(500);
    }
}
