#pragma once

// This module makes the name of the clock, for example sensorclock-1a2b3c. WiFi and Bluetooth
// use the same name. The last 6 characters come from the WiFi address (MAC). Thus each clock
// has a different name, and it stays the same after a factory reset.

#include <stdint.h>

#define DEVICE_NAME_SIZE sizeof(DEVICE_NAME_PREFIX "-000000")
#define DEVICE_NAME_PREFIX "sensorclock"

// Call this function when the WiFi address is available.
void device_name_init(const uint8_t mac[6]);

// Returns the name, for example sensorclock-1a2b3c.
const char *device_name_get(void);
