# Changelog

The important changes of the Pico W firmware and its setup page, with the newest date first. The version of
the firmware is the git commit. The setup page shows it in "Technical details".

## 2026-12-29

### Added

- The setup page shows the git commit, the version of the Pico SDK and the reason of the last start.
- Tests on the computer of the code that reads the settings and the NTP messages.
- After an automatic restart, the setup page shows which part of the firmware stopped.
- If the stack of a core is full, the clock restarts. Before, the core changed other data in this condition.

### Changed

- The setup page is now in the directory `setup/`, with separate files for the style and the scripts.
- The browser refuses scripts and styles that are in the HTML of the setup page.
- A new second appears 0.5 ms after its start (before: 2 to 8 ms).
- The functions of the firmware have clearer names and more comments.
- The display continues if core 0 stops, until the watchdog restarts the clock.
- The watchdog starts earlier. Thus it also protects the start of the WiFi chip.
- Three functions with more than 60 lines are now shorter. The clock operates the same.
- The notes are divided into `NOTES.md`, `CHANGELOG.md` and the files in `docs/`.

### Fixed

- The clock finds WiFi networks on the channels 12 and 13.
- The clock no longer uses the time of a server that tells that its time is not correct.
- A WiFi scan with an error no longer prevents a new connection.
- If the connection stops while the page saves the settings, the clock no longer saves an incomplete value.
- An answer for a previous connection no longer goes to a new connection.
- The page no longer loses a change that the user makes while the clock saves the settings.
- An answer to the setup page no longer stops core 0 for 40 ms. The firmware also sent all text to the UART.

## 2026-12-27

### Changed

- The code of the display drivers and the RGB LEDs uses the names in the datasheets.
- The segments and the brightness go to a display driver in one transfer. An incorrect transfer can no
  longer change the configuration of the driver.
- The brightness of the dashes changes smoothly.

### Fixed

- Weak colors of the RGB LEDs no longer become dark.

## 2026-12-26

### Added

- The clock firmware: time from NTP through WiFi (IPv6 and IPv4), daylight saving time, and a lower brightness
  at night.
- `bringup`, a test of the hardware without WiFi.
- Light effects: while the clock has no time, at the first sync and at each full hour.
- The setup page, through USB or through Bluetooth with a PIN. The settings are in the flash memory.
- Previews of the brightness and of the light effects.
- Host names for the time servers, and settings for the DNS servers.
- A check of the DNS servers and the time servers on the setup page.
- The BOOTSEL button sets Bluetooth to on or off, and can do a factory reset.
- Each clock has a different name.
- The clock uses all addresses of a time server: first a ULA, then a GUA, then IPv4.
- Automatic repair of the display drivers. A restart of the WiFi chip after 3 hours without a sync.

### Changed

- Core 1 controls the display. Before, the display stopped for 0.9 seconds when the WiFi chip started.
- The clock no longer uses the DNS servers from DHCP and from the router.

### Fixed

- The seconds no longer become dark after the user saves the settings.

### Security

- Bluetooth accepts only a pairing with the PIN. Before, a different pairing method was possible without the
  PIN.
- An unknown computer can no longer keep Bluetooth on, or remove a known computer from the clock.
