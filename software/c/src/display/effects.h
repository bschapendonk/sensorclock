#pragma once

// This module calculates the light effects.

#include <stdbool.h>

#include "display/preview.h"
#include "setup/settings.h"

// Returns a level that slowly changes from 0 to 1 and back to 0, continuously.
float effects_breath(void);

// Returns the duration of one cycle of an effect.
uint32_t effects_duration_ms(preview_effect_t effect);

// Updates the RGB LEDs. Call this function at each update of the display.
// - Before the first sync, the LEDs are blue and the brightness slowly changes.
// - At the first sync, the LEDs are green for a short time.
// - At each full hour, the LEDs show a rainbow that moves.
// - At all other times, the LEDs are off.
// - If Bluetooth is on, one LED flashes blue with the maximum brightness.
// The settings can disable each effect. The brightness is different at night.
void effects_update_leds(bool has_time, int hour, bool night, const display_settings_t *settings,
                         const preview_t *preview, bool bluetooth);
