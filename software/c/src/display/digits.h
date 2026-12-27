#pragma once

// This module calculates which segments are on for a number of two digits.

#include <stdbool.h>
#include <stdint.h>

// The number of outputs of one PCA9622. Each PCA9622 controls two digits.
#define DIGITS_CHANNELS 16
// Use this value as the number to show two dashes.
#define DIGITS_DASHES 0xFF

// Calculates the PWM values for the outputs LED0 to LED15 of one PCA9622.
// value is a number from 0 to 99, or DIGITS_DASHES.
// dot sets the decimal point of the ones digit to on.
// duty_cycle is the PWM value of the segments that are on.
void digits_encode(uint8_t value, bool dot, uint8_t duty_cycle, uint8_t pwm[DIGITS_CHANNELS]);
