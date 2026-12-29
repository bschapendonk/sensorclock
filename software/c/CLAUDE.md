# Instructions for AI assistants

This directory contains the firmware for the Pico W that controls the sensorclock. The firmware
uses the Pico SDK (C).

Read `NOTES.md` first. It contains the decisions, the pins, the hardware workarounds, the test
results and the open tasks.

## Rules

* Work only in `software/c/`. Ask before you change files in other directories.
* Use Simplified Technical English (ASD-STE100) for all documentation, notes and code comments.
* Update `NOTES.md` when you make a decision, find a problem or complete a test.
* Commit and push only when the user tells you to.
* If you need a tool that is not installed, tell the user.
* Do not commit private data. This includes the WiFi data and the public IP addresses of the
  network. Private settings are only in the flash memory of the Pico. Do not show the WiFi password.
* Put the settings of the user in `src/setup/settings.h` and `setup_page/`. Put all other settings in
  `src/config.h`.

## Directories

* `setup_page/`: the setup page. The user opens `setup.html` from the disk.
* `src/`: the main program, the board, the time and `config.h`.
* `src/display/`: the digits (PCA9622), the RGB LEDs (APA102) and the previews.
* `src/network/`: WiFi, DNS, NTP and the check of the servers.
* `src/setup/`: the settings, the messages of the setup page, Bluetooth and the button.
* `src/libraries/`: the configuration of lwIP and BTstack.
* `tests/`: tests that run on the computer.

## Code

* Use the libraries of the SDK if possible. Refer to "Libraries" in `NOTES.md` before you add a library.
* Write the directory in an include, for example `#include "network/ntp.h"`.
* `clock` is the clock firmware. `bringup` is the hardware test without WiFi.
* Core 1 controls the display and the RGB LEDs. Core 0 does all other tasks. After the startup, use
  I2C and SPI only from core 1, and use the network functions only from core 0.
* Do not change the keys in `settings_text.c`. The flash memory of a Pico can contain them.
* All operations on the flash memory must use `flash_safe_execute`. Refer to `board_transfer_begin`.
* Keep the heater of the gas sensor off.

## Setup page

* The page must operate from the disk. Thus do not use JavaScript modules, libraries from the internet or
  a build step.
* The Content Security Policy permits only the files in the directory. Do not put scripts, `style`
  attributes or `onclick` attributes in the HTML.
* Put a documentation block (JSDoc) above each function.
* Format the files after a change:
  `npx prettier --single-quote --print-width 110 --html-whitespace-sensitivity ignore --write setup_page`.

## Build and test

* Build: `cmake -S . -B build && make -C build`
  If the SDK is not installed, set `PICO_SDK_FETCH_FROM_GIT=on` first. CMake then gets the SDK.
* Test on the computer: `cmake -S tests -B build/tests && make -C build/tests && ctest --test-dir build/tests`.
  Do this after a change of `dns_message.c`.
* Smart App Control is active on the computer. Do not compile programs for Windows. Use PowerShell scripts.
* The computer uses WSL. The Pico is a COM port in Windows, not a device in Linux. Use
  `powershell.exe` to read the serial port and to copy the `.uf2` file to the `RPI-RP2` drive.
* To start BOOTSEL mode without the button, open the COM port at 1200 baud. Windows shows an error,
  but the Pico restarts correctly.
* Before you install firmware, make sure that the 12 V supply of the clock is on, or that the adapter
  is not on the clock.
* The serial port does not show the display or the LEDs. Ask the user to look at them.
* For a test with special settings, use a temporary copy of the source. Install the normal firmware
  again after the test.

## Other parts of the repository

* `software/cs/dotnet`: the .NET version. This is the reference for the function of the clock.
* `software/cs/uwp`: an old version. Use it only as an example for the sensors.
* `software/python/circuitpython`: the first version for the Pico W. It does not operate correctly.
* `hardware/picow_adapter`: the adapter board for the Pico W (KiCad).
* `hardware/`: the clock board (DipTrace). The schematic is `hardware/pdf/sensorclock.pdf`.
* `README.md`: general information. Some links to datasheets are old and possibly do not operate.
