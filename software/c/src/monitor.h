#pragma once

// This module records which part of the firmware operates. If a part stops, the watchdog restarts the
// Pico. The setup page then shows which part stopped.

typedef enum {
    PART_STARTUP,
    PART_NETWORK, // WiFi, NTP and the Bluetooth stack.
    PART_SETUP,   // The messages of the setup page. This includes the flash memory.
    PART_BUTTON,
    PART_DISPLAY, // All tasks of core 1.
    PART_COUNT
} part_t;

// Reads the record of the previous start. Call this function before watchdog_enable, because
// watchdog_enable removes the reason of the restart.
void monitor_init(void);

// Core 0 calls this function before it starts a part.
void monitor_set_part(part_t part);

// Core 1 calls this function at each update of the display.
void monitor_display_updated(void);

// Returns the name of the part that stopped, or NULL if the watchdog did not cause the last restart.
const char *monitor_stopped_part(void);
