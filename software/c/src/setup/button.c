#include "setup/button.h"

#include <stdbool.h>

#include "config.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"
#include "hardware/sync.h"
#include "pico/flash.h"
#include "pico/stdlib.h"

#define POLL_MS 50
#define CHIP_SELECT_INDEX 1

static absolute_time_t press_start;
static bool is_pressed;
static bool long_press_done;

// The button uses the chip select pin of the flash memory. Thus the flash memory is not
// available while this function reads the button. The function must be in RAM, and core 1 must
// not run. This is the method of the official Pico example.
static void __no_inline_not_in_flash_func(read_button)(void *result) {
    uint32_t interrupts = save_and_disable_interrupts();
    hw_write_masked(&ioqspi_hw->io[CHIP_SELECT_INDEX].ctrl, GPIO_OVERRIDE_LOW << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
    // Wait until the level of the pin is stable.
    for (volatile int i = 0; i < 1000; ++i) {
    }
    *(bool *)result = !(sio_hw->gpio_hi_in & (1u << CHIP_SELECT_INDEX));
    hw_write_masked(&ioqspi_hw->io[CHIP_SELECT_INDEX].ctrl, GPIO_OVERRIDE_NORMAL << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
    restore_interrupts(interrupts);
}

button_event_t button_poll(void) {
    static absolute_time_t next_poll;
    if (!time_reached(next_poll)) {
        return BUTTON_NONE;
    }
    next_poll = make_timeout_time_ms(POLL_MS);

    static bool pressed;
    if (flash_safe_execute(read_button, &pressed, FLASH_TIMEOUT_MS) != PICO_OK) {
        return BUTTON_NONE;
    }
    if (pressed && !is_pressed) {
        // The user pushed the button.
        is_pressed = true;
        long_press_done = false;
        press_start = get_absolute_time();
    } else if (pressed && !long_press_done && button_hold_ms() >= BUTTON_LONG_PRESS_MS) {
        long_press_done = true;
        return BUTTON_LONG_PRESS;
    } else if (!pressed && is_pressed) {
        // The user released the button.
        bool short_press = button_hold_ms() < BUTTON_SHORT_PRESS_MS;
        is_pressed = false;
        return short_press ? BUTTON_SHORT_PRESS : BUTTON_NONE;
    }
    return BUTTON_NONE;
}

uint32_t button_hold_ms(void) {
    return is_pressed && !long_press_done ? (uint32_t)(absolute_time_diff_us(press_start, get_absolute_time()) / 1000) : 0;
}
