#pragma once

// This module shows a brightness or an LED effect for a short time, without a change of the
// settings. The setup page uses it. Core 0 starts a preview, and core 1 shows it.

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    PREVIEW_COLORS, // All LEDs on with a constant level, to examine the brightness.
    PREVIEW_WAIT,
    PREVIEW_SYNC,
    PREVIEW_HOUR,
    PREVIEW_EFFECT_COUNT
} preview_effect_t;

typedef struct {
    bool display_active;
    uint8_t display_brightness;
    bool leds_active;
    uint8_t led_brightness;
    preview_effect_t effect;
    uint32_t effect_ms; // The time in the current cycle of the effect.
} preview_t;

// Shows the display with this brightness for some seconds.
void preview_display(uint8_t brightness);

// Shows an effect with this brightness. PREVIEW_COLORS stops after some seconds. The other
// effects start again and again until preview_stop. They also stop if there is no call of
// preview_keep_active for some seconds, for example because the user closed the page.
// If the effect is already active, only the brightness changes.
void preview_leds(preview_effect_t effect, uint8_t brightness);

// Shows that the setup page is still connected.
void preview_keep_active(void);

// Goes back to the settings immediately.
void preview_stop(void);

// Gets the active previews. The two cores can use this function.
void preview_get(preview_t *preview);
