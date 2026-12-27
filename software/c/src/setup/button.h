#pragma once

// This module reads the BOOTSEL button of the Pico. Use it only from core 0.

#include <stdint.h>

typedef enum {
    BUTTON_NONE,
    BUTTON_SHORT_PRESS, // The user released the button after a short time.
    BUTTON_LONG_PRESS   // The user holds the button for BUTTON_LONG_PRESS_MS.
} button_event_t;

// Returns the new event. Call this function frequently.
button_event_t button_poll(void);

// Returns the time that the user holds the button, or 0.
uint32_t button_hold_ms(void);
