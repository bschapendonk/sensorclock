# Instructions for AI assistants

This directory contains the C firmware (Pico SDK) of a wall clock with a Pico W, and its setup page. Read
[NOTES.md](NOTES.md) first. It contains the open tasks, the decisions and the list of the other documents. Read
the document in `docs/` for the part that you change.

## Rules

* Work only in `software/c/`. Ask before you change files in other directories.
* Commit and push only when the user tells you to.
* Do not commit private data, for example WiFi data and public IP addresses. Do not show the WiFi password.
* Use Simplified Technical English (ASD-STE100) for all documentation and code comments.
* Use the libraries of the SDK if possible. Refer to "Libraries" in `docs/firmware.md` before you add a library.
* Keep the code and `CMakeLists.txt` simple.
* If you need a tool that is not installed, tell the user.

## Documentation

Update the documentation together with the code. Write each fact in one location only.

* A change that the user or a developer can see: `CHANGELOG.md`, below the date of today.
* A fact, a design or a measurement: the correct file in `docs/`.
* A decision or an open task: `NOTES.md`. Remove a task when it is complete.

## Firmware

* Core 1 controls the display and the RGB LEDs. After the startup, use I2C and SPI only from core 1. Use all other
  functions only from core 0.
* All operations on the flash memory must use `flash_safe_execute`.
* Do not change the keys in `settings_text.c`. The flash memory of a clock can contain them.
* Keep the heater of the gas sensor off.
* Settings of the user are in `src/setup/settings.h` and `setup_page/`. All other settings are in `src/config.h`.
* Write the directory in an include, for example `#include "network/ntp.h"`.

## Setup page

* The page must operate from the disk. Do not use modules, libraries from the internet or a build step.
* Do not put scripts, `style` attributes or `onclick` attributes in the HTML. The browser refuses them.
* Put a JSDoc block above each function.
* Format the files:
  `npx prettier --single-quote --print-width 110 --html-whitespace-sensitivity ignore --write setup_page`

## Build and test

```sh
export PICO_SDK_FETCH_FROM_GIT=on   # Only if PICO_SDK_PATH is not set.
cmake -S . -B build && cmake --build build --parallel

# The test on the computer. Do this after a change of dns_message.c.
cmake -S tests -B build/tests && cmake --build build/tests && ctest --test-dir build/tests
```

* The build must have no warnings.
* Do a test on the clock after each change of the firmware. Before you install firmware, make sure that the 12 V
  supply of the clock is on.
* The computer uses WSL. The Pico is a COM port in Windows. Use `powershell.exe` to read the port and to copy
  `build/clock.uf2` to the `RPI-RP2` drive.
* To start BOOTSEL mode without the button, open the COM port at 1200 baud. Windows shows an error, but the Pico
  restarts correctly.
* If the port is in use, ask the user to disconnect the setup page.
* You cannot see the display and the LEDs. Ask the user to look at them.
* For a test with special code, use a temporary copy of the source. Install the normal firmware again after the test.
* Smart App Control is active in Windows. Do not compile programs for Windows. Use PowerShell scripts.
