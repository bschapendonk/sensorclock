#include "display/display.h"

#include <math.h>

#include "board.h"
#include "display/digits.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

// The names of the registers and the bits come from the datasheet of the PCA9622.
enum {
    REG_MODE1 = 0x00,
    REG_MODE2 = 0x01,
    REG_PWM0 = 0x02, // The first of 16 registers, one for each output.
    REG_GRPPWM = 0x12,
    REG_LEDOUT0 = 0x14, // The first of 4 registers. Each register controls 4 outputs.
    REG_SUBADR1 = 0x18,
    REG_ALLCALLADR = 0x1B,
    REG_COUNT = 0x1C,
};
#define LEDOUT_COUNT 4

// The first byte of a transfer selects a register. These bits (AI2 to AI0) make the driver go to
// the next register after each byte.
#define AUTO_INCREMENT_ALL 0x80
// The driver uses only PWM0 to PWM15, GRPPWM and GRPFREQ, and then goes back to PWM0. Thus a
// transfer with an error cannot change the configuration.
#define AUTO_INCREMENT_BRIGHTNESS 0xE0

#define MODE1_ALLCALL (1 << 0) // The driver answers on the LED All Call address.
#define MODE1_SUB1 (1 << 3)    // The driver answers on I2C subaddress 1.
#define MODE1_SLEEP (1 << 4)   // The oscillator is off. This is the value after power-on.
#define MODE1_WRITABLE_MASK 0x1F

// After power-on: the group control is for dimming (DMBLNK = 0), and the outputs change at the STOP
// condition (OCH = 0). The reserved bits must keep their values.
#define MODE2_DEFAULT 0x05

// An LDR field controls one output. With this value, PWMx and GRPPWM both control the brightness.
#define LDR_PWM_AND_GRPPWM 3
#define LEDOUT_ALL_PWM_AND_GRPPWM (LDR_PWM_AND_GRPPWM * 0x55) // The four fields of one register.

// The software reset (SWRST Call).
#define ADDRESS_SWRST 0x03
#define SWRST_BYTE1 0xA5
#define SWRST_BYTE2 0x5A

// The addresses that more than one driver can use, with their values after power-on.
#define ADDRESS_ALLCALL 0x70
#define ADDRESS_SUB1 0x71
// The address registers contain the address in the bits 7 to 1.
#define ADDRESS_REGISTER(address) ((address) << 1)

// The maximum start time of the oscillator is 500 us.
#define OSCILLATOR_START_US 500
#define I2C_TIMEOUT_US 10000

// The address and the correct mode of each driver.
//
// The address pins of the hour driver (U2) give the incorrect address 0x00. Thus the
// firmware uses subaddress 1 for this driver. The function display_init disables
// subaddress 1 on the other two drivers.
//
// 0x01 and 0x02 are reserved I2C addresses. Do not enable the parameter assertions
// for hardware_i2c, because the SDK then refuses these addresses.
static const struct {
    uint8_t address;
    uint8_t mode1;
} DRIVERS[DISPLAY_COUNT] = {
    [DISPLAY_HOUR] = {ADDRESS_SUB1, MODE1_SUB1 | MODE1_ALLCALL},
    [DISPLAY_MINUTE] = {0x01, MODE1_ALLCALL},
    [DISPLAY_SECOND] = {0x02, MODE1_ALLCALL},
};

// Writes data to a driver. The first byte selects the register. Returns false if the
// driver does not answer.
static bool write_registers(uint8_t address, const uint8_t *data, size_t length) {
    return i2c_write_timeout_us(CLOCK_I2C, address, data, length, false, I2C_TIMEOUT_US) == (int)length;
}

// Writes one register.
static bool write_register(uint8_t address, uint8_t reg, uint8_t value) {
    const uint8_t data[] = {reg, value};
    return write_registers(address, data, sizeof(data));
}

// Reads all registers of a driver. Returns false if the driver does not answer.
static bool read_all_registers(uint8_t address, uint8_t registers[REG_COUNT]) {
    const uint8_t first = REG_MODE1 | AUTO_INCREMENT_ALL;
    return i2c_write_timeout_us(CLOCK_I2C, address, &first, 1, true, I2C_TIMEOUT_US) == 1 &&
           i2c_read_timeout_us(CLOCK_I2C, address, registers, REG_COUNT, false, I2C_TIMEOUT_US) == REG_COUNT;
}

bool display_init(void) {
    static const uint8_t all_segments_off[1 + DIGITS_CHANNELS] = {REG_PWM0 | AUTO_INCREMENT_BRIGHTNESS};
    static const uint8_t outputs_on[1 + LEDOUT_COUNT] = {
        REG_LEDOUT0 | AUTO_INCREMENT_ALL,
        LEDOUT_ALL_PWM_AND_GRPPWM,
        LEDOUT_ALL_PWM_AND_GRPPWM,
        LEDOUT_ALL_PWM_AND_GRPPWM,
        LEDOUT_ALL_PWM_AND_GRPPWM,
    };
    static const uint8_t reset[] = {SWRST_BYTE1, SWRST_BYTE2};

    // The reset gives all registers the values that they have after power-on.
    write_registers(ADDRESS_SWRST, reset, sizeof(reset));
    sleep_ms(1);

    // Start the oscillators (SLEEP = 0) and enable subaddress 1 on all drivers.
    if (!write_register(ADDRESS_ALLCALL, REG_MODE1, MODE1_SUB1 | MODE1_ALLCALL)) {
        return false;
    }
    sleep_us(OSCILLATOR_START_US);

    // Set all segments to off before the outputs become active. Then disable subaddress 1
    // on the minute driver and the second driver. Only the hour driver keeps it.
    return write_registers(ADDRESS_ALLCALL, all_segments_off, sizeof(all_segments_off)) &&
           write_registers(ADDRESS_ALLCALL, outputs_on, sizeof(outputs_on)) &&
           write_register(DRIVERS[DISPLAY_MINUTE].address, REG_MODE1, DRIVERS[DISPLAY_MINUTE].mode1) &&
           write_register(DRIVERS[DISPLAY_SECOND].address, REG_MODE1, DRIVERS[DISPLAY_SECOND].mode1);
}

bool display_check(display_t display) {
    uint8_t registers[REG_COUNT];
    if (!read_all_registers(DRIVERS[display].address, registers)) {
        return false;
    }

    // Examine all registers that can make the display dark, or that can make a driver
    // unavailable. After a power failure, SLEEP is 1 again.
    for (int i = 0; i < LEDOUT_COUNT; i++) {
        if (registers[REG_LEDOUT0 + i] != LEDOUT_ALL_PWM_AND_GRPPWM) {
            return false;
        }
    }
    return (registers[REG_MODE1] & MODE1_WRITABLE_MASK) == DRIVERS[display].mode1 &&
           registers[REG_MODE2] == MODE2_DEFAULT &&
           registers[REG_SUBADR1] == ADDRESS_REGISTER(ADDRESS_SUB1) &&
           registers[REG_ALLCALLADR] == ADDRESS_REGISTER(ADDRESS_ALLCALL);
}

bool display_write(display_t display, uint8_t value, bool dot, float brightness) {
    // GRPPWM sets the full levels of the brightness. The PWM registers of the segments set the part
    // between two levels. The segments always use more than the half of their range, thus their
    // pulses do not become too short.
    float group_level = ceilf(brightness);
    uint8_t duty_cycle = group_level > 0 ? (uint8_t)(brightness / group_level * 255.0f + 0.5f) : 0;

    // One transfer: the first register, then the 16 segments, then the brightness.
    // The registers PWM0 to PWM15 and GRPPWM are adjacent. All outputs change together at the end of
    // the transfer.
    uint8_t data[1 + DIGITS_CHANNELS + 1] = {REG_PWM0 | AUTO_INCREMENT_BRIGHTNESS};
    digits_encode(value, dot, duty_cycle, &data[1]);
    data[1 + DIGITS_CHANNELS] = (uint8_t)group_level;
    return write_registers(DRIVERS[display].address, data, sizeof(data));
}
