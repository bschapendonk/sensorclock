#include "board.h"

#include "hardware/i2c.h"
#include "hardware/irq.h"
#include "pico/binary_info.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

// 400 kHz is the maximum I2C speed of the TSL2561 sensor, which is on the same bus.
#define I2C_BAUDRATE (400 * 1000)

// Sets the level before the direction. Thus the pin does not become high.
static void output_low(uint pin) {
    gpio_init(pin);
    gpio_put(pin, false);
    gpio_set_dir(pin, GPIO_OUT);
}

void board_init(void) {
    // "picotool info" shows the names of the pins.
    bi_decl(bi_2pins_with_func(PIN_I2C_SDA, PIN_I2C_SCL, GPIO_FUNC_I2C));
    bi_decl(bi_1pin_with_name(PIN_HEATER_ENABLE, "Heater (always off)"));
    bi_decl(bi_1pin_with_name(PIN_SHDN_3V3_N, "3V3 supply"));

    // Set the heater and the 3V3 supply to off.
    output_low(PIN_HEATER_ENABLE);
    output_low(PIN_SHDN_3V3_N);

    board_restart_3v3(100);
}

void board_restart_3v3(uint32_t off_ms) {
    // Release the I2C pins. Thus they do not supply the devices when the 3V3 supply is off.
    gpio_deinit(PIN_I2C_SDA);
    gpio_deinit(PIN_I2C_SCL);
    i2c_deinit(CLOCK_I2C);

    gpio_put(PIN_SHDN_3V3_N, false);
    sleep_ms(off_ms);
    gpio_put(PIN_SHDN_3V3_N, true);
    sleep_ms(20);

    // The 3V3 supply also supplies the I2C pull-ups. Thus start I2C after the supply.
    i2c_init(CLOCK_I2C, I2C_BAUDRATE);
    gpio_set_function(PIN_I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_I2C_SCL, GPIO_FUNC_I2C);
}

void board_transfer_begin(void) {
    // Core 0 sends an interrupt to stop core 1. If this interrupt is off, core 0 waits.
    irq_set_enabled(SIO_FIFO_IRQ_NUM(1), false);
}

void board_transfer_end(void) {
    irq_set_enabled(SIO_FIFO_IRQ_NUM(1), true);
}
