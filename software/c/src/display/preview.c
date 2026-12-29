#include "display/preview.h"

#include "display/effects.h"
#include "pico/mutex.h"
#include "pico/stdlib.h"

#define DISPLAY_PREVIEW_MS 5000
#define COLORS_PREVIEW_MS 3000
#define CONNECTION_TIMEOUT_MS 5000

// Core 0 changes the variables below, and core 1 reads them.
auto_init_mutex(preview_lock);

// A preview is active until its end time.
static uint8_t display_brightness;
static uint64_t display_end_ms;
static uint8_t led_brightness;
static preview_effect_t effect;
static uint64_t effect_start_ms;
static uint64_t effect_end_ms;

// Returns the time after the startup in milliseconds.
static uint64_t now_ms(void) {
    return time_us_64() / 1000;
}

void preview_display(uint8_t brightness) {
    mutex_enter_blocking(&preview_lock);
    display_brightness = brightness;
    display_end_ms = now_ms() + DISPLAY_PREVIEW_MS;
    mutex_exit(&preview_lock);
}

void preview_leds(preview_effect_t new_effect, uint8_t brightness) {
    mutex_enter_blocking(&preview_lock);
    uint64_t now = now_ms();
    // Start the effect again, but not when only the brightness changes.
    if (effect != new_effect || now >= effect_end_ms) {
        effect_start_ms = now;
    }
    effect = new_effect;
    led_brightness = brightness;
    effect_end_ms = now + (new_effect == PREVIEW_COLORS ? COLORS_PREVIEW_MS : CONNECTION_TIMEOUT_MS);
    mutex_exit(&preview_lock);
}

void preview_keep_active(void) {
    mutex_enter_blocking(&preview_lock);
    uint64_t now = now_ms();
    if (effect != PREVIEW_COLORS && now < effect_end_ms) {
        effect_end_ms = now + CONNECTION_TIMEOUT_MS;
    }
    mutex_exit(&preview_lock);
}

void preview_stop(void) {
    mutex_enter_blocking(&preview_lock);
    display_end_ms = 0;
    effect_end_ms = 0;
    mutex_exit(&preview_lock);
}

void preview_get(preview_t *preview) {
    mutex_enter_blocking(&preview_lock);
    uint64_t now = now_ms();
    *preview = (preview_t){
        .display_active = now < display_end_ms,
        .display_brightness = display_brightness,
        .leds_active = now < effect_end_ms,
        .led_brightness = led_brightness,
        .effect = effect,
        .effect_ms = (uint32_t)((now - effect_start_ms) % effects_duration_ms(effect)),
    };
    mutex_exit(&preview_lock);
}
