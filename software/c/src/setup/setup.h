#pragma once

// This module answers the messages of the setup page. The messages come through USB serial or
// through Bluetooth. Use this module only from core 0.
//
// A message is one line of text:
//   @<number> <command> [key=value ...]
// The answer has the same number. All lines of an answer start with "@":
//   @<number> ok [key=value ...]
//   @<number> error message=<text>
// After it connects, the page sends the character CAN (0x18). The clock then removes an incomplete message and
// does not send the answers for the previous connection.
// Other lines on the serial port are log text. The setup page does not use them as answers.
//
// Commands:
//   get      Returns the settings, but not the WiFi password.
//   set      Changes the given settings, writes them to the flash memory and uses them.
//   factory_reset  Erases all settings and uses the defaults.
//   preview  Shows display_brightness=<0 to 255> for some seconds, or shows an LED effect:
//            effect=<number in preview.h> led_brightness=<0 to 255>. Without a field, the
//            preview stops. The settings do not change.
//   status   Returns the time, the condition of the network, the versions and the reason of
//            the last restart: restart=watchdog or restart=normal.
//            After a restart by the watchdog, stopped=<part> gives the part that stopped (monitor.c).
//   scan     Returns one "@<number> network ..." line for each WiFi network, then "ok".
//   check    Examines a server from the clock. The settings do not change.
//            ntp=<name or address>: returns one "@<number> address ..." line for each type of
//            address, then "ok".
//            dns=<address> name=<name>: asks this DNS server for the name, then returns "ok".
//            The results are in server_check.h.

#include <stdbool.h>
#include <stddef.h>

#include "setup/settings.h"

// Sends one line of text to the setup page.
typedef void (*setup_output_t)(const char *line);

// The received part of a message.
typedef struct {
    char line[SETTINGS_TEXT_SIZE + 32];
    size_t length;
    bool too_long;
} setup_input_t;

// Removes the received part of a message.
void setup_input_reset(setup_input_t *input);

// Adds one received character. At the end of a line, this function processes the message and
// sends the answer to the output.
void setup_input_add(setup_input_t *input, char c, setup_output_t output);

// Erases all settings and restarts the network. Returns false if this is not successful.
bool setup_factory_reset(void);

// Reads the messages from USB serial and answers them. Call this function frequently.
void setup_poll(void);
