#pragma once

// This module controls the eight APA102 RGB LEDs.

#include <stdint.h>

#define RGB_LED_COUNT 8

// The color of one RGB LED.
typedef struct {
    uint8_t red, green, blue;
} rgb_t;

// Starts SPI and sets the LEDs to off. They show random colors at power-on.
void rgb_leds_init(void);

// Sends the colors to the LEDs. Each LED has its own brightness, from 0 (off) to 255.
void rgb_leds_write(const rgb_t colors[RGB_LED_COUNT], const uint8_t brightness[RGB_LED_COUNT]);

// Sets all LEDs to off.
void rgb_leds_off(void);
