#include "display/rgb_leds.h"

#include "board.h"
#include "hardware/spi.h"
#include "pico/binary_info.h"
#include "pico/stdlib.h"

#define SPI_BAUDRATE (1000 * 1000)

// The names in this file come from the datasheet of the APA102C.
//
// The first three bits of an LED frame are always 1. The other five bits are the "global"
// brightness of the three colors.
#define LED_FRAME_HEADER 0xE0
#define GLOBAL_MAX 31

typedef struct {
    uint8_t header_and_global;
    uint8_t blue, green, red;
} led_frame_t;

// The data for all LEDs. All members are bytes, thus there is no empty space between them.
typedef struct {
    uint8_t start_frame[4]; // Always 0.
    led_frame_t led_frames[RGB_LED_COUNT];
    // The end frame supplies the clock pulses that move the data to the last LED. The datasheet
    // uses only 1 bits. The LEDs do not examine this value. With 0 bits, an incorrect clock
    // pulse cannot make white light.
    uint8_t end_frame[4];
} apa102_data_t;

// Calculates the frame for one LED. The global brightness has only 31 levels. Thus use the
// lowest sufficient level and scale the colors for the remaining part. This gives more levels
// when the brightness is low.
static led_frame_t make_led_frame(rgb_t color, uint8_t brightness) {
    uint32_t global = (brightness * GLOBAL_MAX + 254u) / 255u;
    if (global == 0) {
        return (led_frame_t){.header_and_global = LED_FRAME_HEADER};
    }
    uint32_t multiplier = brightness * GLOBAL_MAX;
    uint32_t divisor = global * 255u;
    uint32_t half = divisor / 2; // For correct rounding. Without it, weak colors become too weak.
    return (led_frame_t){
        .header_and_global = (uint8_t)(LED_FRAME_HEADER | global),
        .blue = (uint8_t)((color.blue * multiplier + half) / divisor),
        .green = (uint8_t)((color.green * multiplier + half) / divisor),
        .red = (uint8_t)((color.red * multiplier + half) / divisor),
    };
}

void rgb_leds_init(void) {
    bi_decl(bi_2pins_with_func(PIN_SPI_SCK, PIN_SPI_TX, GPIO_FUNC_SPI));
    // The LEDs read the data at the rising edge of the clock. This is the default SPI mode (0).
    spi_init(LED_SPI, SPI_BAUDRATE);
    gpio_set_function(PIN_SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SPI_TX, GPIO_FUNC_SPI);
    rgb_leds_off();
}

void rgb_leds_write(const rgb_t colors[RGB_LED_COUNT], const uint8_t brightness[RGB_LED_COUNT]) {
    apa102_data_t data = {0};
    for (int i = 0; i < RGB_LED_COUNT; i++) {
        data.led_frames[i] = make_led_frame(colors[i], brightness[i]);
    }
    spi_write_blocking(LED_SPI, (const uint8_t *)&data, sizeof(data));
}

void rgb_leds_off(void) {
    static const rgb_t off[RGB_LED_COUNT];
    static const uint8_t no_brightness[RGB_LED_COUNT];
    rgb_leds_write(off, no_brightness);
}
