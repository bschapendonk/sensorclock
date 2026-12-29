# Firmware

There are two programs:

- `clock` is the clock firmware.
- `bringup` is a test of the hardware without WiFi. The display shows `12 34 56` and then `88 88 88`, and the last
  decimal point flashes. The program sends the condition of the three display drivers to USB serial. To use it,
  install `build/bringup.uf2`. The settings of the clock do not change.

## Use of the two cores

- Core 1 controls the display and the RGB LEDs. It updates them 100 times each second. One update takes less than
  2 ms.
- Core 0 does all other tasks: WiFi, NTP, Bluetooth, the setup messages, the button and the watchdog.
- The cores share the time, the display settings and the previews. A mutex protects each of them.
- An operation on the flash memory stops the two cores. Refer to "Repair of the drivers" in
  [hardware.md](hardware.md).

## Watchdog and stack

- If one of the cores stops for 8 seconds, the watchdog restarts the Pico. The maximum time of the RP2040 is
  8388 ms.
- `monitor.c` records the active part of core 0 and the time of the two cores. The registers of the watchdog keep
  this data during a restart. The core with the oldest time stopped. The setup page shows the part at "Last start".
- If a stack is full, the stack guard stops the core (`PICO_USE_STACK_GUARDS`). The watchdog then restarts the
  Pico. A test on the two cores was successful. The guard has only 32 bytes. A function with large variables can
  write after the guard. The watchdog also restarted the Pico in this condition, but other data was incorrect.
- Core 1 uses `busy_wait_until` and not `sleep_until`. The timer interrupt of `sleep_until` operates on core 0. Thus
  the display stopped when core 0 stopped.
- The largest measured use of the stack is 2.5 of 4 KB on core 0 and 0.4 of 4 KB on core 1. The pairing with
  Bluetooth was not part of this measurement.

## Time

- Core 1 starts one of its updates exactly at the start of each second. A new second is visible after 0.5 ms. Before
  2026-12-29, this took 2 to 8 ms.
- The precision depends on the network. During 20 minutes, the corrections of the syncs were between -5.3 and
  +2.8 ms. The total was only -1.1 ms, thus the error of the crystal is small.
- The time is an offset on the 64-bit microsecond timer of the Pico. The firmware does not use the RTC of the
  RP2040, because the RTC counts only full seconds. The decimal point needs half seconds.
- The time zone rules use the POSIX format. The C library cannot read the rules of two zones in Greenland. Thus
  they are not in the setup page. Exceptions to the rules, for example Ramadan in Morocco, are not available.

## Settings

- The settings of the user are in the flash memory of the Pico. A firmware update does not change them, and the
  `.uf2` file does not contain private data.
- `config.h` contains the default settings and the settings that are not in the setup page.
- The settings use two flash sectors alternately (`settings.c`). If the power fails during a write operation, the
  previous settings stay available.
- The two sectors are directly before the two sectors of the Bluetooth stack, at the end of the memory. The build
  stops if a new SDK changes this location.
- The firmware examines all new values before it uses them. If one value is incorrect, no setting changes.

> **CAUTION:** Do a factory reset before you give the Pico to other persons. The flash memory contains the WiFi
> password as plain text. The factory reset erases it.

## Light effects

- While the clock has no time, the LEDs are blue and the brightness slowly changes.
- At the first sync, the LEDs are green for a short time.
- At each full hour, the LEDs show a rainbow that moves for 6 seconds.
- While Bluetooth is on, the third LED (top right) flashes blue with the maximum brightness.
- At all other times, the LEDs are off. The default brightness at night is 0.

## Version

`version.cmake` writes the git commit to `version.h` at each build. "-dirty" is for changes that are not in a
commit. `picotool info -a clock.uf2` shows the pins, the version of the SDK and the build date.

## Libraries

The firmware uses the libraries of the SDK if possible: lwIP (network, DHCP, NTP), BTstack (Bluetooth), the WiFi
driver, TinyUSB and mbedTLS. These parts have their own code:

- **DNS client:** the client of lwIP gives only one address. c-ares needs an operating system with sockets. SPCDNS
  has one developer and the LGPL license.
- **Settings:** littlefs is a full file system for one small text. The storage of BTstack (TLV) has no advantage,
  and a change erases the settings of the clocks.
- **Display drivers and RGB LEDs:** the SDK does not have drivers for the PCA9622 and the APA102.
- **BOOTSEL button:** the code comes from the official Pico example.
