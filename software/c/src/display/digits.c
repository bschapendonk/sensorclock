#include "display/digits.h"

// Each segment has one bit. DP is the decimal point.
//
//    A
//  F   B
//    G
//  E   C
//    D   DP
enum { A = 1, B = 2, C = 4, D = 8, E = 16, F = 32, G = 64, DP = 128 };

// The segments that are on for the digits 0 to 9.
static const uint8_t SEGMENTS[10] = {
    A | B | C | D | E | F,
    B | C,
    A | B | D | E | G,
    A | B | C | D | G,
    B | C | F | G,
    A | C | D | F | G,
    A | C | D | E | F | G,
    A | B | C,
    A | B | C | D | E | F | G,
    A | B | C | D | F | G,
};

// The segment that connects to each PCA9622 output, in the sequence of the outputs.
// Refer to hardware/pdf/sensorclock.pdf.
static const uint8_t TENS_WIRING[8] = {C, D, E, G, F, DP, A, B};
static const uint8_t ONES_WIRING[8] = {G, F, DP, A, B, C, D, E};

void digits_encode(uint8_t value, bool dot, uint8_t duty_cycle, uint8_t pwm[DIGITS_CHANNELS]) {
    uint8_t tens = value == DIGITS_DASHES ? G : SEGMENTS[value / 10 % 10];
    uint8_t ones = value == DIGITS_DASHES ? G : SEGMENTS[value % 10];
    if (dot) {
        ones |= DP;
    }
    // The tens digit uses LED0 to LED7. The ones digit uses LED8 to LED15.
    for (int i = 0; i < 8; i++) {
        pwm[i] = (tens & TENS_WIRING[i]) ? duty_cycle : 0;
        pwm[8 + i] = (ones & ONES_WIRING[i]) ? duty_cycle : 0;
    }
}
