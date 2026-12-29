#pragma once

// This module controls the pins and the power switches of the clock board.

#include <stdint.h>

// The pins of the adapter. Refer to docs/hardware.md for the full table.
#define PIN_HEATER_ENABLE 2
#define PIN_SHDN_3V3_N 3 // Active low: a low level sets the 3V3 supply to off.
#define PIN_I2C_SDA 4
#define PIN_I2C_SCL 5
#define PIN_SPI_SCK 18
#define PIN_SPI_TX 19

#define CLOCK_I2C i2c0
#define LED_SPI spi0

// Sets the clock board to a known condition. The heater of the gas sensor is
// off. The 3V3 supply is on, and I2C is ready.
void board_init(void);

// Sets the 3V3 supply to off for the given time and starts I2C again. The I2C devices reset
// only if their capacitors are empty. This takes approximately 3 seconds.
void board_restart_3v3(uint32_t off_ms);

// An operation on the flash memory stops core 1. If this occurs during a transfer to a display
// driver, the driver can write data to incorrect registers. Core 1 calls these functions
// before and after it uses I2C and SPI. Each operation on the flash memory then waits, also
// the operations of the Bluetooth stack.
void board_transfer_begin(void);
void board_transfer_end(void);
