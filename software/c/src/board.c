#include "board.h"

#include "hardware/i2c.h"
#include "hardware/irq.h"
#include "hardware/spi.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

// 400 kHz is the maximum I2C speed of the TSL2561 sensor, which is on the same bus.
#define I2C_BAUDRATE (400 * 1000)
#define SPI_BAUDRATE (1000 * 1000)

// Sets the level before the direction. Thus the pin does not become high.
static void output_low(uint pin) {
    gpio_init(pin);
    gpio_put(pin, false);
    gpio_set_dir(pin, GPIO_OUT);
}

void board_rgb_leds_write(const rgb_t leds[RGB_LED_COUNT], const uint8_t brightness[RGB_LED_COUNT]) {
    // The data for the APA102 LEDs has three parts: 32 zero bits, one frame for each
    // LED, and 32 more zero bits. The last part supplies the clock pulses that move
    // the data to the last LED.
    uint8_t frame[4 + RGB_LED_COUNT * 4 + 4] = {0};
    for (int i = 0; i < RGB_LED_COUNT; i++) {
        // The LED has only 31 levels of brightness. Use the lowest sufficient level and scale
        // the colors for the remaining part. This gives more levels when the brightness is low.
        uint32_t level = (brightness[i] * 31u + 254u) / 255u;
        uint32_t divisor = level ? level * 255u : 1u;

        uint8_t *led = &frame[4 + i * 4];
        // The first three bits of an LED frame are always 1.
        led[0] = (uint8_t)(0xE0 | level);
        led[1] = (uint8_t)(leds[i].blue * brightness[i] * 31u / divisor);
        led[2] = (uint8_t)(leds[i].green * brightness[i] * 31u / divisor);
        led[3] = (uint8_t)(leds[i].red * brightness[i] * 31u / divisor);
    }
    spi_write_blocking(LED_SPI, frame, sizeof(frame));
}

void board_rgb_leds_off(void) {
    static const rgb_t off[RGB_LED_COUNT];
    static const uint8_t no_brightness[RGB_LED_COUNT];
    board_rgb_leds_write(off, no_brightness);
}

void board_init(void) {
    // Set the heater and the 3V3 supply to off.
    output_low(PIN_HEATER_ENABLE);
    output_low(PIN_SHDN_3V3_N);

    // The RGB LEDs show random colors at power-on. Set them to off.
    spi_init(LED_SPI, SPI_BAUDRATE);
    gpio_set_function(PIN_SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SPI_TX, GPIO_FUNC_SPI);
    board_rgb_leds_off();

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
