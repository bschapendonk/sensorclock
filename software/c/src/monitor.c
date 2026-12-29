#include "monitor.h"

#include <stddef.h>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"

// The watchdog has registers that keep their values during a restart. The SDK uses the registers 4 to 7.
#define PART (watchdog_hw->scratch[0])
#define CORE0_TIME (watchdog_hw->scratch[1])
#define CORE1_TIME (watchdog_hw->scratch[2])

static const char *stopped_part;

void monitor_init(void) {
    static const char *const NAMES[PART_COUNT] = {"startup", "network", "setup", "button", "display"};

    if (watchdog_enable_caused_reboot() && PART < PART_COUNT) {
        // The core with the oldest time stopped. The subtraction is also correct when the timer starts at 0
        // again.
        bool core1_stopped = PART != PART_STARTUP && (int32_t)(CORE0_TIME - CORE1_TIME) > 0;
        stopped_part = NAMES[core1_stopped ? PART_DISPLAY : PART];
    }
    monitor_set_part(PART_STARTUP);
}

void monitor_set_part(part_t part) {
    PART = part;
    CORE0_TIME = time_us_32();
}

void monitor_display_updated(void) {
    CORE1_TIME = time_us_32();
}

const char *monitor_stopped_part(void) {
    return stopped_part;
}
