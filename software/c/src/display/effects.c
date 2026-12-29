#include "display/effects.h"

#include <math.h>
#include <string.h>

#include "display/rgb_leds.h"
#include "pico/stdlib.h"

#define PI_F 3.14159265f
// The duration of the effects.
#define BREATH_MS 4000
#define SYNC_FADE_MS 1500
#define HOUR_RAINBOW_MS 6000
// The third LED shows that Bluetooth is on. It is at the top right of the clock. It has the
// maximum brightness, also at night.
#define BLUETOOTH_LED 2
#define BLUETOOTH_BRIGHTNESS 255
// The time that the LED is on, and then off. This gives 3 flashes each second. More flashes are
// not safe for some persons (WCAG 2.3.1).
#define BLUETOOTH_FLASH_MS 167
// The number of times that the bright spot moves to the last LED and back.
#define HOUR_RAINBOW_SWEEPS 2
// The number of times that the colors go through the full rainbow.
#define HOUR_RAINBOW_COLOR_TURNS 2

// Returns a wave from 0 to 1 and back to 0 for each full turn. The function squares
// the level, because the eye sees small changes better when the light is weak.
static float wave(float turns) {
    float level = (1.0f - cosf(2.0f * PI_F * turns)) / 2.0f;
    return level * level;
}

// Changes a level from 0 to 1 into a color value from 0 to 255.
static uint8_t to_byte(float level) {
    return (uint8_t)(level * 255.0f + 0.5f);
}

float effects_breath(void) {
    return wave((float)(time_us_64() / 1000 % BREATH_MS) / BREATH_MS);
}

// Gives all LEDs the same color.
static void fill_leds(rgb_t leds[RGB_LED_COUNT], rgb_t color) {
    for (int i = 0; i < RGB_LED_COUNT; i++) {
        leds[i] = color;
    }
}

// Shows a rainbow with a bright spot that moves along the LEDs and back.
// progress is the part of the effect that is complete, from 0 to 1.
static void draw_rainbow(rgb_t leds[RGB_LED_COUNT], float progress) {
    // The full effect starts and stops slowly.
    float fade = sinf(PI_F * progress);
    float spot = (1.0f - cosf(2.0f * PI_F * HOUR_RAINBOW_SWEEPS * progress)) / 2.0f * (RGB_LED_COUNT - 1);
    for (int i = 0; i < RGB_LED_COUNT; i++) {
        // An LED near the spot is bright. The other LEDs keep 10% of the brightness.
        float distance = fabsf((float)i - spot);
        float strength = fade * (0.1f + 0.9f * expf(-distance * distance / 2.0f));
        float hue = HOUR_RAINBOW_COLOR_TURNS * progress + (float)i / RGB_LED_COUNT;
        // The three colors use the same wave with a different start point.
        leds[i] = (rgb_t){
            .red = to_byte(strength * wave(hue)),
            .green = to_byte(strength * wave(hue + 1.0f / 3.0f)),
            .blue = to_byte(strength * wave(hue + 2.0f / 3.0f)),
        };
    }
}

// Shows green light that becomes weaker.
static void draw_sync_fade(rgb_t leds[RGB_LED_COUNT], uint32_t elapsed_ms) {
    float left = 1.0f - (float)elapsed_ms / SYNC_FADE_MS;
    fill_leds(leds, (rgb_t){.green = to_byte(left * left)});
}

uint32_t effects_duration_ms(preview_effect_t effect) {
    switch (effect) {
        case PREVIEW_WAIT:
            return BREATH_MS;
        case PREVIEW_SYNC:
            return SYNC_FADE_MS;
        case PREVIEW_HOUR:
            return HOUR_RAINBOW_MS;
        default:
            return 1; // The colors do not change.
    }
}

// Shows an effect for the setup page.
static void draw_preview(rgb_t leds[RGB_LED_COUNT], const preview_t *preview) {
    switch (preview->effect) {
        case PREVIEW_WAIT:
            fill_leds(leds, (rgb_t){.blue = to_byte(wave((float)preview->effect_ms / BREATH_MS))});
            break;
        case PREVIEW_SYNC:
            draw_sync_fade(leds, preview->effect_ms);
            break;
        case PREVIEW_HOUR:
            draw_rainbow(leds, (float)preview->effect_ms / HOUR_RAINBOW_MS);
            break;
        default:
            for (int i = 0; i < RGB_LED_COUNT; i++) {
                float hue = (float)i / RGB_LED_COUNT;
                leds[i] = (rgb_t){to_byte(wave(hue)), to_byte(wave(hue + 1.0f / 3.0f)), to_byte(wave(hue + 2.0f / 3.0f))};
            }
    }
}

// Shows the effect for the condition of the clock.
static void draw_effect(rgb_t leds[RGB_LED_COUNT], bool has_time, int hour, const display_settings_t *settings) {
    // The sequence is WAITING, SYNC_FADE, IDLE. At a full hour, HOUR_RAINBOW starts and
    // then the state is IDLE again.
    static enum { WAITING, SYNC_FADE, HOUR_RAINBOW, IDLE } state = WAITING;
    static uint64_t started_ms;
    static int last_hour;
    uint64_t now_ms = time_us_64() / 1000;

    if (has_time && state == WAITING) {
        state = SYNC_FADE;
        started_ms = now_ms;
        last_hour = hour;
    } else if (has_time && hour != last_hour) {
        // A new hour started.
        last_hour = hour;
        if (settings->led_hour_effect) {
            state = HOUR_RAINBOW;
            started_ms = now_ms;
        }
    }

    uint32_t elapsed_ms = (uint32_t)(now_ms - started_ms);
    switch (state) {
        case WAITING:
            if (settings->led_wait_effect) {
                fill_leds(leds, (rgb_t){.blue = to_byte(effects_breath())});
            }
            break;
        case SYNC_FADE:
            if (elapsed_ms < SYNC_FADE_MS && settings->led_sync_effect) {
                draw_sync_fade(leds, elapsed_ms);
            } else {
                state = IDLE;
            }
            break;
        case HOUR_RAINBOW:
            if (elapsed_ms < HOUR_RAINBOW_MS) {
                draw_rainbow(leds, (float)elapsed_ms / HOUR_RAINBOW_MS);
            } else {
                state = IDLE;
            }
            break;
        case IDLE:
            break;
    }
}

void effects_update_leds(bool has_time, int hour, bool night, const display_settings_t *settings,
                         const preview_t *preview, bool bluetooth) {
    rgb_t leds[RGB_LED_COUNT] = {0};
    uint8_t brightness = night ? settings->led_brightness_night : settings->led_brightness_day;

    draw_effect(leds, has_time, hour, settings);
    if (preview->leds_active) {
        draw_preview(leds, preview);
        brightness = preview->led_brightness;
    }

    uint8_t led_brightness[RGB_LED_COUNT];
    memset(led_brightness, brightness, sizeof(led_brightness));

    // A preview uses all LEDs. Thus do not show Bluetooth during a preview.
    if (bluetooth && !preview->leds_active) {
        bool on = time_us_64() / 1000 / BLUETOOTH_FLASH_MS % 2 == 0;
        leds[BLUETOOTH_LED] = (rgb_t){.blue = on ? 255 : 0};
        led_brightness[BLUETOOTH_LED] = BLUETOOTH_BRIGHTNESS;
    }

    // Send the data each time, also when the LEDs are off. The LEDs show random colors
    // after a power failure of the clock board, and this corrects them.
    rgb_leds_write(leds, led_brightness);
}
