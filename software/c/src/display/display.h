#pragma once

// This module controls the three PCA9622 LED drivers of the display. Each driver
// controls two digits.

#include <stdbool.h>
#include <stdint.h>

typedef enum { DISPLAY_HOUR, DISPLAY_MINUTE, DISPLAY_SECOND, DISPLAY_COUNT } display_t;

// Starts the three drivers. All segments are off after this function. Call the
// function again after each power failure of the clock board.
// Returns false if the drivers do not answer. Use display_check to examine each driver.
bool display_init(void);

// Returns true if the driver answers on its address and if its configuration is correct.
bool display_check(display_t display);

// Shows a number from 0 to 99, or DIGITS_DASHES. dot sets the last decimal point to on.
// brightness is a number from 0 (off) to 255. It can have a fraction, which makes a slow change
// smooth. Returns false if the driver does not answer.
bool display_write(display_t display, uint8_t value, bool dot, float brightness);
