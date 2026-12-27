#include "display/display.h"

#include <string.h>

#include "board.h"
#include "display/digits.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

// All drivers do a reset when they receive these two bytes on this address.
#define ADDR_SOFTWARE_RESET 0x03
#define SOFTWARE_RESET_BYTE1 0xA5
#define SOFTWARE_RESET_BYTE2 0x5A

// All drivers answer on this address at the same time.
#define ADDR_ALLCALL 0x70

// The registers of the PCA9622.
#define REG_MODE1 0x00
#define REG_MODE2 0x01
#define REG_PWM0 0x02
#define REG_GRPPWM 0x12
#define REG_LEDOUT0 0x14
#define REG_SUBADR1 0x18
#define REG_ALLCALLADR 0x1B
#define REG_COUNT 0x1C
// With this bit, the driver goes to the next register after each byte.
#define AUTO_INCREMENT 0x80

#define MODE1_ALLCALL 0x01
#define MODE1_SUBADDR1 0x08
// The other bits of MODE1 are read-only.
#define MODE1_WRITABLE_MASK 0x1F

// The values of these registers after power-on. The firmware does not change them.
#define MODE2_DEFAULT 0x05
#define SUBADR1_DEFAULT 0xE2
#define ALLCALLADR_DEFAULT 0xE0

#define I2C_TIMEOUT_US 10000

// The brightness until the first call of display_set_brightness.
#define START_BRIGHTNESS 80

// The address and the correct mode of each driver.
//
// The address pins of the hour driver (U2) give the incorrect address 0x00. Thus the
// firmware uses the SUBADDR1 address (0x71) for this driver. The function
// display_init disables SUBADDR1 on the other two drivers.
//
// 0x01 and 0x02 are reserved I2C addresses. Do not enable the parameter assertions
// for hardware_i2c, because the SDK then refuses these addresses.
static const struct {
    uint8_t address;
    uint8_t mode1;
} DRIVERS[DISPLAY_COUNT] = {
    [DISPLAY_HOUR] = {0x71, MODE1_SUBADDR1 | MODE1_ALLCALL},
    [DISPLAY_MINUTE] = {0x01, MODE1_ALLCALL},
    [DISPLAY_SECOND] = {0x02, MODE1_ALLCALL},
};

// Writes data to a driver. The first byte is the register. Returns false if the
// driver does not answer.
static bool write_registers(uint8_t address, const uint8_t *data, size_t length) {
    return i2c_write_timeout_us(CLOCK_I2C, address, data, length, false, I2C_TIMEOUT_US) == (int)length;
}

static bool write_register(uint8_t address, uint8_t reg, uint8_t value) {
    const uint8_t data[] = {reg, value};
    return write_registers(address, data, sizeof(data));
}

bool display_init(void) {
    static const uint8_t blank[1 + DIGITS_CHANNELS] = {REG_PWM0 | AUTO_INCREMENT};
    static const uint8_t outputs_on[] = {REG_LEDOUT0 | AUTO_INCREMENT, 0xFF, 0xFF, 0xFF, 0xFF};

    // The reset corrects all registers, also the addresses.
    write_register(ADDR_SOFTWARE_RESET, SOFTWARE_RESET_BYTE1, SOFTWARE_RESET_BYTE2);
    sleep_ms(1);

    // Start the oscillators and enable SUBADDR1 on all drivers.
    if (!write_register(ADDR_ALLCALL, REG_MODE1, MODE1_SUBADDR1 | MODE1_ALLCALL)) {
        return false;
    }
    sleep_ms(10);

    // Set all segments to off before the outputs become active. Then disable SUBADDR1
    // on the minute driver and the second driver. Only the hour driver keeps it.
    return display_set_brightness(START_BRIGHTNESS) &&
           write_registers(ADDR_ALLCALL, blank, sizeof(blank)) &&
           write_registers(ADDR_ALLCALL, outputs_on, sizeof(outputs_on)) &&
           write_register(DRIVERS[DISPLAY_MINUTE].address, REG_MODE1, DRIVERS[DISPLAY_MINUTE].mode1) &&
           write_register(DRIVERS[DISPLAY_SECOND].address, REG_MODE1, DRIVERS[DISPLAY_SECOND].mode1);
}

bool display_check(display_t display) {
    const uint8_t address = DRIVERS[display].address;
    const uint8_t reg = REG_MODE1 | AUTO_INCREMENT;
    uint8_t registers[REG_COUNT];

    if (i2c_write_timeout_us(CLOCK_I2C, address, &reg, 1, true, I2C_TIMEOUT_US) != 1 ||
        i2c_read_timeout_us(CLOCK_I2C, address, registers, REG_COUNT, false, I2C_TIMEOUT_US) != REG_COUNT) {
        return false;
    }

    // Examine all registers that can make the display dark, or that can make a driver
    // unavailable. The mode also shows if there was a power failure after display_init.
    for (int i = 0; i < 4; i++) {
        if (registers[REG_LEDOUT0 + i] != 0xFF) {
            return false;
        }
    }
    return (registers[REG_MODE1] & MODE1_WRITABLE_MASK) == DRIVERS[display].mode1 &&
           registers[REG_MODE2] == MODE2_DEFAULT && registers[REG_SUBADR1] == SUBADR1_DEFAULT &&
           registers[REG_ALLCALLADR] == ALLCALLADR_DEFAULT;
}

bool display_write(display_t display, uint8_t value, bool dot) {
    uint8_t data[1 + DIGITS_CHANNELS] = {REG_PWM0 | AUTO_INCREMENT};
    digits_encode(value, dot, &data[1]);
    return write_registers(DRIVERS[display].address, data, sizeof(data));
}

bool display_set_brightness(uint8_t brightness) {
    return write_register(ADDR_ALLCALL, REG_GRPPWM, brightness);
}
