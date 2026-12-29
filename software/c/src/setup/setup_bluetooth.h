#pragma once

// This module connects the setup page through Bluetooth Low Energy. Use it only from core 0.
//
// Bluetooth is off until the user pushes the button. It stops after some minutes without a
// connection. The first time, the user types the PIN that the clock shows on its display.
// After that, the connection is encrypted, and the clock and the computer know each other.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The value of bluetooth_pin if there is no PIN.
#define BLUETOOTH_NO_PIN -1

// Prepares Bluetooth. Call this function after each start of the WiFi chip, because the chip
// is also the Bluetooth chip.
void bluetooth_init(void);

// Prepares for a stop of the chip.
void bluetooth_deinit(void);

// Sets Bluetooth to on or off. It stops automatically after some minutes without a connection.
void bluetooth_enable(bool enable);

// Returns true if Bluetooth is on.
bool bluetooth_is_enabled(void);

// Returns the PIN that the display must show, or BLUETOOTH_NO_PIN.
int32_t bluetooth_pin(void);

// Processes the received messages and stops Bluetooth at the correct time. Call this function
// frequently.
void bluetooth_poll(void);

// Sends one line of text to the setup page.
void bluetooth_send_line(const char *text);

// Returns the maximum number of bytes that the setup page can write at one time.
size_t bluetooth_max_write(void);
