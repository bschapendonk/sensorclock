# Sensorclock Pico firmware: notes

These notes record the findings, the decisions and the progress of the Pico SDK firmware.
The information comes from the schematics, the PCB file and the source code in this repository.
The text *(not verified)* identifies information that is not sure.

These notes and the comments in the code use Simplified Technical English (ASD-STE100).

## Status

- [x] Examine the hardware and the software.
- [x] Make sure that the toolchain operates correctly.
- [x] Agree on the board, the scope, the time zone and the time source.
- [x] Agree on the NTP design.
- [x] Write the hardware test (`bringup.c`).
- [x] Do the hardware test on the clock.
- [x] Write the clock firmware (`clock.c`).
- [x] Do a test of the night brightness on the clock.
- [x] Do a test of the WiFi chip restart and of the IPv4 server on the clock.
- [ ] Do a test with the WiFi network off.
- [ ] Operate the clock continuously for some days.
- [x] Make a setup page (`setup_page/`) that uses USB.
- [x] Do a test of the setup page with the clock in a browser.
- [x] Add Bluetooth to the setup page.
- [x] Do a test of Bluetooth in the browser, with the button and the PIN.
- [ ] Later: add the sensors. The rotary encoder is not installed on the clock.

## Decisions (2026-12-26)

- **Reference:** The .NET version is the reference for the function of the clock. The CircuitPython
  version did not operate correctly. Use it only as a reference for the pins.
- **Board:** The board is a Pico W (`PICO_BOARD=pico_w`).
- **First version:** The first version is only a clock. The heater stays off. The RGB LEDs show
  only short effects.
- **Time zone:** The time zone is Europe/Amsterdam. Daylight saving time is automatic.
- **Time source:** There is no DS3231. The clock gets the time from an NTP server through WiFi.
  The Pico keeps the time between two syncs.
- **Battery:** There is no battery. After a power failure, the clock shows dashes until the first
  sync. If this becomes a problem, add a DS3231 module. Connect SDA to GP10, SCL to GP11 and VCC
  to 3.3 V.

> **CAUTION:** Do not connect a battery to VSYS. When there is no USB power, Q1 is on. The battery
> then supplies the full 5 V rail of the clock.

## NTP design

- The time is an offset on the 64-bit microsecond timer of the Pico. The firmware does not use the
  RTC of the RP2040. The RTC counts only full seconds, but the decimal point needs half seconds.
  The timer and the RTC do not keep the time without power.
- The user can set two servers. Each server is a host name, an IPv6 address or an IPv4 address.
- A host name can have more than one address. The clock uses the addresses in this sequence: a local IPv6
  address (ULA), a public IPv6 address (GUA), an IPv4 address. Then it uses server 2 in the same
  sequence. If there is no answer for 30 seconds, it uses the next one. After one hour, it tries the
  better one again.
- If DNS gives a ULA, that address is for this network. The ULA also stays the same when the internet
  provider changes the public addresses. RFC 10076 prefers a ULA only if it is in a known local prefix.
  The clock does not do this check, because it uses the next address if the ULA does not answer.
- If a name has more than one address of the same type, the clock uses the first one.
- If no server answers, the clock waits before it tries all servers again. The first pause is
  1 minute. Each pause is two times longer, up to 16 minutes.
- The clock does a sync every 5 minutes. Before each sync, it gets the address of a host name from
  DNS. The DNS client keeps an address until its lifetime in DNS ends. If DNS does not answer, the clock uses
  the last correct address.
- For the NTP Pool, the clock does a sync every 15 minutes and a DNS request every hour. The rules of
  the NTP Pool permit a maximum of 4 or 5 requests each hour.
- The rules of the NTP Pool do not permit its general names as a default in firmware. Thus the
  firmware has no default server. The setup page suggests `2.pool.ntp.org` and `0.pool.ntp.org` for a
  new clock. Only the names that start with 2 have IPv6 addresses.
- A server can refuse an NTP request that comes immediately after a different request. The lwIP
  client then waits before it tries again.
- Before the first sync, the display shows `-- -- --`. The brightness of the dashes and of the RGB
  LEDs slowly increases and decreases.
- The display continues to operate when WiFi or NTP is not available. The clock tries to connect to
  the WiFi network every 30 seconds.
- If there is no sync for 3 hours, the firmware restarts the WiFi chip. This corrects a connection
  that shows as active but does not transmit data.

## DNS design

- The clock uses only the DNS servers in the settings: two IPv6 servers and two IPv4 servers. The
  default servers are the servers of Quad9.
- The clock ignores the DNS servers from DHCP and from the router advertisements (RDNSS).
- If the clock has an IPv6 address, it uses the IPv6 servers first. If not, it uses the IPv4 servers
  first.
- The firmware has its own small DNS client (`dns_client.c`, `dns_message.c`). The client of lwIP gives
  only the first address of a name, and many DNS servers change the sequence of the addresses. Then the
  selection between a ULA and a GUA is random.
- The clock asks each DNS server a maximum of two times. If a server has an error or does not know the
  name, the clock asks the next server.
- Quad9 does not know the names on a local network. If the NTP server has such a name, set the address of
  the local DNS server.

## Check of the servers

The setup page shows a green or a red border on the text fields of the DNS servers and the time servers.
It also shows a text, because some persons do not see the difference between the colors.

- The clock does the check (`server_check.c`), because the computer can have a different network.
- For a time server, the clock sends a request to one address of each type and shows each result. The
  field is green if one address or more answers.
- For a DNS server, the clock asks for the name of the time server. The field is red if the server
  answers but does not know this name.
- The page starts a check only when the list of the servers is open. A result stays valid until the
  value, the other servers or the addresses of the clock change. "Check again" starts a new check.
- The check of a time server uses the DNS servers that are saved in the clock.

## Libraries

The firmware uses the libraries of the SDK if possible: lwIP (network, DHCP, NTP), BTstack (Bluetooth,
ring buffer), the WiFi driver, TinyUSB and mbedTLS. All of them come with the SDK. Decisions for the
other parts (2026-12-26):

- **DNS client:** no library is better. c-ares has good maintenance, but it needs an operating system with
  sockets. SPCDNS has one developer and the LGPL license. lwIP gives only one address, also in its newest
  version.
- **Settings:** littlefs has good maintenance, but it is a full file system for one small text. BTstack has
  a storage for small items (TLV). A change to it would delete or convert the settings of the clock and
  has no advantage now.
- **Display chips and RGB LEDs:** the SDK does not have drivers for the PCA9622 and the APA102. The code is
  small and contains the hardware workarounds.
- **BOOTSEL button:** the code comes from the official Pico example.

## Settings

The settings of the user are in the flash memory of the Pico. A firmware update does not change them.
The `.uf2` file does not contain private data.

- `setup_page/setup.html` changes the settings. The page does not use the internet. Open it from the disk in
  Chrome or Edge. Firefox and Safari possibly do not support USB serial. Keep the files of the directory
  together.
- The page is not one file (since 2026-12-29). Thus the browser can refuse all scripts and styles that are
  in the HTML. The scripts are not modules, because a browser does not permit modules from the disk.
- `config.h` contains the default settings and the settings that are not in the setup page.
- The settings are in two flash sectors near the end of the memory (`settings.c`). The firmware
  writes to them alternately. If the power fails during a write operation, the previous settings
  stay available.
- The last two flash sectors contain the data of the Bluetooth stack.
- `setup.h` describes the messages between the page and the clock. The clock never sends the WiFi
  password.
- The page can show a brightness or an LED effect on the clock without a change of the settings
  (`preview.c`). A preview of the display stops after 5 seconds. A test of an LED effect continues
  until the user stops it. If the page does not send messages for 5 seconds, the test stops.
- The clock examines all new values before it uses them. If one value is incorrect, no setting
  changes.
- The time zone list in the page comes from the IANA database. Two zones in Greenland are not in the
  list, because the C library cannot read their rules. Exceptions to the rules, for example Ramadan
  in Morocco, are not available.

> **CAUTION:** Do a factory reset in the setup page before you give the Pico to other persons. The flash
> memory contains the WiFi password, and it is possible to read it. The factory reset erases it.

## Design rules of the setup page

These rules come from the usability guidelines of the Nielsen Norman Group and from WCAG 2.2:

- Use words that the user knows. Show technical data only in "Technical details".
- Keep items together that the user changes together, for example all settings for the night.
- Each control has one function. A checkbox enables an effect. The button only shows a preview.
- Show at all times what the clock shows and which changes are not saved.
- Let the clock find the WiFi networks. Do not make the user remember a name.
- Blue is for actions. Red is only for errors and for the time.
- The first part of a brightness slider has small steps, because the eye sees small changes better
  when the light is weak.
- Text has a contrast of 4.5:1 or more. The borders of controls have a contrast of 3:1 or more.
- The page has a light and a dark theme. "Auto" uses the setting of the computer.

## Bluetooth

- Bluetooth Low Energy is off until the user pushes the BOOTSEL button for a short time. The third RGB
  LED (top right) then flashes blue with the maximum brightness. Bluetooth stops after 5 minutes without a connection, or when the user pushes the button
  again.
- The first time, the clock shows a PIN of 6 digits on its display. The user types the PIN on the
  computer. This is the method of the official Pico example `ble_secure_temp_sensor` (setting 3).
- The connection is encrypted (LE Secure Connections). `bluetooth_service.gatt` permits a message only
  after the PIN is correct.
- WiFi and Bluetooth use the same name (`device_name.c`): `sensorclock-` with the last 6 characters of the
  WiFi address. Thus each clock has a different name. Bluetooth has a different address.
- The clock remembers 4 computers in the last two sectors of the flash memory. The factory reset erases
  them. After that, the user must also remove the clock from the Bluetooth devices of the computer.
- The computer starts the pairing, not the clock. If the clock starts it, Windows does the pairing itself
  and Chrome does not ask for the PIN. The page first reads a protected value. The error from the clock
  makes Chrome ask for the PIN.
- The first connection can take more than 30 seconds.
- USB and Bluetooth use the same messages (`setup.h`).
- When the WiFi settings change, the firmware connects to WiFi again without a restart of the chip. Thus
  the Bluetooth connection stays active.

## Security

- A check of all code (2026-12-26) found one important problem: BTstack accepts all pairing methods by
  default. A computer could use the "out of band" method. The clock does not have a secret for this
  method, thus the secret was zero. Such a computer could connect without the PIN. The firmware now
  accepts only the PIN (`sm_set_accepted_stk_generation_methods`).
- Bluetooth stops 5 minutes after the button push. Only a computer with a correct PIN can make this time
  longer.
- The clock keeps a known computer until a new pairing with the correct PIN is complete.
- The page tells the user to stop if the computer does not ask for a PIN the first time. A different
  device can use the same name as the clock.
- DNS and NTP have no encryption. A person with access to the network can change the time of the clock.
- The flash memory contains the WiFi password as plain text. Refer to "Settings".
- `tests/` contains a test of the code that reads DNS messages. It uses messages with random errors.

## Facts from the documentation of the Pico SDK

- The SDK also sends the text of `printf` to the UART (GP0 and GP1) by default. The UART is slow: an answer
  to the setup page stopped core 0 for 40 ms. The firmware now uses only USB, and the same answer takes
  0.8 ms.
- `PICO_USE_STACK_GUARDS` protects the last 32 bytes of each stack. If a stack is full, the core stops and
  the watchdog restarts the Pico. The previous firmware would write to other data.
- The watchdog starts before core 1 and the WiFi chip. Thus it also protects the startup. The maximum time
  on the RP2040 is 8388 ms.
- `watchdog_enable_caused_reboot` tells if the watchdog caused the last restart. The setup page shows this
  below "Technical details".
- `PICO_FLASH_BANK_STORAGE_OFFSET` gives the location of the Bluetooth data. The settings are directly
  before it. The build stops if a new SDK changes this location.
- "Technical details" also shows the git commit of the firmware and the version of the SDK. `version.cmake`
  writes the commit to `version.h` at each build. "-dirty" is for changes that are not in a commit.
- `picotool info -a clock.uf2` shows the pins, the SDK version and the build date.
- The largest measured use of the stack is approximately 2.5 of 4 KB on core 0 and 0.4 KB on core 1. The
  pairing with Bluetooth was not part of this measurement.

## BOOTSEL button

- Push for less than 2 seconds: set Bluetooth to on or off.
- Hold for 10 seconds: do a factory reset. After 2 seconds, the display shows the remaining seconds.
  Release the button to stop the factory reset.
- The button uses a pin of the flash memory. Thus `button.c` reads it from RAM while core 1 waits.

## Use of the two cores

- Core 1 controls the display and the RGB LEDs. After the startup, only core 1 uses I2C and SPI.
- Core 0 controls WiFi, NTP, the status text on USB serial and the watchdog.
- Core 1 updates the display and the LEDs 100 times each second. One update takes 1.9 ms of the
  available 10 ms.
- The two cores share only the time. A mutex in `timekeeping.c` prevents access by the two cores at
  the same time.
- If one of the cores stops for 8 seconds, the watchdog restarts the Pico.

## Startup condition

At startup, the function `board_init()` in `board.c` sets these items to a known condition:

| Item | Condition | Equivalent in .NET |
|------|-----------|--------------------|
| Heater switch of the MQ-135 (GP2) | Off | `GasSensorWorker.cs` |
| 8 APA102 RGB LEDs | Off. At power-on, they show random colors. | `Apa102Worker.cs` |
| 3V3 switch (GP3) | Off for 100 ms, then continuously on | None |

The .NET version does not control the 3V3 switch. The Raspberry Pi has a pull-up on GPIO5, and this
is the possible cause that it operates correctly *(not verified)*. The Pico has pull-downs on its
pins after a reset. Thus the Pico firmware must control the switch.

The 5 V rail of the clock supplies the RGB LEDs. The 3V3 switch does not set them to off. If the
clock gets power after the Pico, the LEDs show random colors again. Thus the firmware sends the LED
data at each update.

## RGB LED effects

The effects are in `effects.c`:

- Before the first sync, the LEDs are blue. The brightness slowly increases and decreases.
- At the first sync, the LEDs are green for a short time.
- At each full hour, the LEDs show a rainbow that moves for 6 seconds.
- At all other times, the LEDs are off.

The setup page sets the brightness for the day and for the night, and can disable each effect. The
default brightness at night is 0. Thus the LEDs are off at night.

The LEDs have their own brightness with only 31 levels. The function `board_rgb_leds_write()` also
scales the colors. This gives more levels when the brightness is low.

## Build and install the firmware

There are two programs:

- `clock` is the clock firmware.
- `bringup` is the hardware test. It does not use WiFi. The display shows `12 34 56` and then
  `88 88 88`, and the last decimal point flashes. The program sends the status of the three display
  chips to USB serial.

> **CAUTION:** If the adapter is on the clock, set the 12 V supply to on before you connect USB.
> If you do not do this, the Pico sends a signal to U8 when U8 has no power.

1. Go to the directory `software/c`.
2. Run `cmake -S . -B build && make -C build`.
3. Set the 12 V supply of the clock to on.
4. Connect the USB cable to the Pico.
5. Hold the BOOTSEL button of the Pico.
6. Push the SW1 button on the adapter and release it.
7. Release the BOOTSEL button.
8. Copy `build/clock.uf2` or `build/bringup.uf2` to the `RPI-RP2` drive.
9. If the clock has no settings, open `setup_page/setup.html` and write the settings to the clock.

The development computer uses WSL. Thus the drive and the serial port (a COM port) are in Windows.

> **CAUTION:** Disconnect the USB cable before you set the 12 V supply to off.

## USB power and clock power

It is permitted to connect USB while the clock supplies the adapter. Q1 (DMG2305UX, P-channel
MOSFET) isolates the two supplies. The gate connects to VBUS, the source to VSYS and the drain to
the +5 V rail of the clock.

- When USB is connected, Q1 is off. The body diode of Q1 conducts only from the clock to VSYS.
  Thus USB cannot supply the 5 V rail of the clock. The diode on the Pico prevents a current from
  VSYS to USB.
- When USB is not connected, Q1 is on. The clock supplies the Pico.

To make sure that Q1 is correct, do this check *(not measured)*:

1. Disconnect the USB cable.
2. Set the 12 V supply of the clock to on.
3. Measure the voltage between pin 40 (VBUS) of the Pico and ground.
4. Make sure that the voltage is approximately 0 V.
5. If the voltage is approximately 5 V, do not connect USB.

## Pins of the adapter

This information comes from the nets in `picow_adapter.kicad_pcb`. It agrees with J2 in the
schematic of the clock.

| Pico | Signal | J1 pin | Raspberry Pi GPIO | Notes |
|------|--------|--------|-------------------|-------|
| GP2 | HEATER_ENABLE | 11 | 16 | Heater of the MQ-135. Active high. Keep it low. |
| GP3 | SHDN_3V3 | 1 | 5 | Active low. Must be high to supply the I2C devices. |
| GP4 | I2C0 SDA | 3 | I2C1 SDA | |
| GP5 | I2C0 SCL | 5 | I2C1 SCL | |
| GP6 | Encoder A | 15 | 20 | The board has a pull-up and an RC filter. |
| GP7 | Encoder B | 16 | 21 | The board has a pull-up and an RC filter. |
| GP8 | Encoder switch | 14 | 19 | The board has no pull-up. Use the internal pull-up. |
| GP9 | TSL2561 INT | 12 | 17 | |
| GP18 | SPI0 SCK | 9 | SPI0 SCLK | Clock of the APA102. U8 changes it to 5 V. |
| GP19 | SPI0 TX | 7 | SPI0 MOSI | Data of the APA102. U8 changes it to 5 V. |

- The adapter does not connect the INT signal of the DS3231 (J1 pin 13).
- GP0, GP1 (default UART) and SWD do not connect to the clock.
- SW1 is the reset button. It connects to RUN.

## I2C devices

The I2C bus operates at 400 kHz. This is the maximum speed of the TSL2561.

| Address | Device | Notes |
|---------|--------|-------|
| `0x70` | All PCA9622 chips | ALLCALL address |
| `0x71` | U2, hours | SUBADDR1 address. Refer to the workaround below. |
| `0x01` | U3, minutes | |
| `0x02` | U6, seconds | |
| `0x39` | TSL2561 light sensor | The address comes from the UWP code. |
| `0x68` | MCP3425 ADC | The DS3231 has the same address, but it is not in use. |
| `0x77` | BME280 | The address comes from the UWP code. |

## Hardware workarounds

### Incorrect address of U2

All address pins of U2 connect to ground. Thus its address is `0x00`, which is the general call
address. The firmware uses the SUBADDR1 address for U2. This is the sequence:

1. Write `MODE1 = 0x09` (SUBADDR1 and ALLCALL) to the ALLCALL address.
2. Wait 10 ms.
3. Write `GRPPWM = 0x44`, the value `0` to all PWM registers, and `LEDOUT0..3 = 0xFF` to the ALLCALL
   address.
4. Write `MODE1 = 0x01` (ALLCALL) to `0x01` and `0x02`. This disables SUBADDR1 on U3 and U6.

After this sequence, only U2 answers on `0x71`. Do the sequence again after each power-on of the 3V3
supply.

### Reserved I2C addresses

`0x01` and `0x02` are reserved addresses. The SDK refuses them only when the parameter assertions are
on. The default is off. Do not enable `PARAM_ASSERTIONS_ENABLE_ALL` or
`PARAM_ASSERTIONS_ENABLED_HARDWARE_I2C`. A test on the clock showed that the RP2040 can read and
write the two addresses.

### Repair of the display drivers

A write operation to the flash memory stops the two cores. If this occurs during an I2C transfer, a
display driver can write the remaining data to incorrect registers. This made the seconds dark after
the user saved the settings. The firmware prevents and repairs this problem:

- Core 1 calls `board_transfer_begin()` before it uses I2C and SPI. This disables the interrupt that
  stops core 1. Thus each write operation to the flash memory waits until the transfer is complete, also
  the write operations of the Bluetooth stack.
- Each second, `display_check()` examines the registers of each driver.
- If a register is incorrect, the firmware sends the software reset (`0xA5 0x5A` to address `0x03`) and
  starts the drivers again.
- If this is not sufficient, the firmware sets the 3V3 supply to off for 3 seconds. A time of 0.1
  seconds is too short, because the capacitors continue to supply the drivers.

### 3V3 switch

When GP3 is low, the 3V3 regulator of the clock is off. The regulator supplies the I2C devices and
the I2C pull-ups. Set GP3 to high before you use I2C.

## Display

- The outputs LED0 to LED15 of each PCA9622 connect to these segments:
  - Tens digit: C D E G F DP A B
  - Ones digit: G F DP A B C D E
- The .NET version has a table with 100 rows. The Pico firmware uses the segments of 10 digits. A
  test showed that the results are the same for 0 to 99.
- The decimal point of the last digit is output LED10 of U6.
- The decimal point is on during the second half of each second.
- `GRPPWM` sets the brightness. The default value is 80 during the day and 1 from 22:00 to 08:00.
  The .NET version uses 68 and 1.
- The brightness can have a fraction. `GRPPWM` sets the full level, and the PWM registers of the segments
  set the part between two levels. Thus the slow change of the dashes is smooth at a low level.

### Facts from the datasheet of the PCA9622 (Rev. 5, 2 June 2014)

- `display.c` uses the names of the registers and bits in the datasheet.
- The auto-increment option `111` uses only the PWM registers, `GRPPWM` and `GRPFREQ`. The firmware sends
  the segments and the brightness in one transfer with this option. A transfer that is too long cannot
  change the configuration. The full auto-increment can do this.
- The outputs change at the end of a transfer (`OCH` = 0). Thus all segments of a driver change together.
- The group control operates at 190 Hz, and the PWM of each output at 97 kHz. At a brightness of 1, the
  group control gives two pulses of 10 us. With only the PWM of the outputs, the pulse is 0.04 us. This is
  possibly too short for the outputs. Thus `GRPPWM` is the better selection for a low brightness.
- A power restart resets the driver only if the supply goes below 0.2 V. This is the reason for the
  3 seconds in `board_restart_3v3`.
- The oscillator starts in a maximum of 500 us.
- The maximum I2C speed is 1 MHz. The TSL2561 on the same bus permits only 400 kHz.
- The driver can update more than one chip at the same time with a repeated START. The firmware does not
  use this. The SDK disables the I2C controller when the address changes, and it is not known if the bus
  then stays active. The difference is only approximately 1 ms, which is not visible.

### Facts from the datasheet of the APA102C

- An LED frame has three 1 bits, 5 bits for the global brightness, then blue, green and red. `rgb_leds.c`
  uses these names.
- The datasheet uses 1 bits for the end frame. The firmware uses 0 bits, because only the clock pulses are
  necessary.
- The LEDs read the data at the rising edge of the clock (SPI mode 0).


## Errors in the CircuitPython version

Do not use these parts of the CircuitPython version again:

- After an NTP error, the code tries again immediately and does not release the CPU. The display
  stops.
- The code does not catch a WiFi error at startup. Without WiFi, the clock does not start.
- `hour`, `minute` and `second` start at `0`. If a value is 0 at startup, the display does not show
  it until the value changes. If the hour is 0 at startup, the night brightness does not start.
- `_settings.toml` does not contain `NTP_SERVER` and `TZ_NAME`, but `code.py` reads them.
- The code for the decimal point is not active.
- The mDNS name is `custom-mdns-hostname`, which is only an example.

## Toolchain

- The toolchain has Pico SDK 2.3.1, `arm-none-eabi-gcc` 14.2.1 and CMake 4.2.3.
- `picotool` is not installed. Thus each new build directory downloads and builds it.
- `CMakeLists.txt` sets `PICO_BOARD` to `pico_w`.
- Each program that uses USB serial must have `pico_enable_stdio_usb` in `CMakeLists.txt`.

## References

- Schematic of the clock: `hardware/pdf/sensorclock.pdf`
- Datasheet of the PCA9622: the link in `README.md` is a copy, because the page of NXP does not operate.
- Datasheet of the APA102C: <https://cdn-shop.adafruit.com/datasheets/APA102.pdf>
- Reference code: `software/cs/dotnet/SensorClock/Workers/ClockWorker.cs`

## Log

The events 1 to 30 occurred on 2026-12-26 and 2026-12-27.

1. Examined the repository. Compared the pins and the digit table with the schematic.
2. Wrote the hardware test. The segments agree with the .NET table for 0 to 99, with and without the
   decimal point.
3. Installed the hardware test from a different computer. There was no serial port, and the display
   stayed dark. The cause is not known.
4. Installed the hardware test from the laptop, with the adapter not on the clock. The serial port
   operated correctly. The test now starts USB before it starts the board.
5. Did the hardware test on the clock, with USB and clock power connected. The three display chips
   answered in 40 of 40 checks.
6. Wrote the clock firmware. It connects to WiFi, gets IPv4 and IPv6 addresses, and does a sync
   through IPv6. A WiFi name with an emoji is permitted. The time zone rules are correct for all
   changes from 2026 to 2059.
7. Did a test of the night brightness with a changed time zone. The brightness changes correctly at
   22:00 and 08:00.
8. Moved all settings to `config.h` and `secrets.h`. Did a test of the WiFi chip restart: the time
   was available again in approximately 20 seconds. Did a test with an incorrect IPv6 server: the
   clock changed to the IPv4 server.
9. Changed the sync interval to 5 minutes. The second sync corrected the time by 2.8 ms.
10. Added the effects for the dashes and the RGB LEDs.
11. Moved the display to core 1. The maximum time between two updates was 21 ms, also during a
    restart of the WiFi chip. Before this change, the display stopped for approximately 0.9 seconds.
    Stopped core 1 intentionally: the watchdog restarted the Pico.
12. Changed the update rate from 50 to 100 each second, and I2C from 100 kHz to 400 kHz. A test with
    36,000 write and 27,000 read operations showed no errors.
13. Added the setup page, the settings in the flash memory and the messages on USB serial. Moved the
    settings from `secrets.h` to the flash memory of the Pico and removed `secrets.h` from the build.
    The settings stayed available after a firmware update. A test on the Pico with 89 time zone rules
    showed that 87 agree with the IANA database from 2027 to 2032. The rules of Greenland do not
    operate. Cuba has an exception in the winter of 2026.
14. Did a test of the setup page in a browser. With an incorrect WiFi password, the clock continued to
    show the time. With the correct password, it connected again.
15. Added the previews of the brightness and of the LED effects. The clock answered 120 preview messages
    in 21 ms on average. Changed the default brightness to 80 during the day and 1 at night. The
    settings stayed available after the firmware update.
16. The seconds were dark after the user saved the settings. A test with 300 save operations showed
    incorrect registers in all three drivers. After the correction, the same test showed no errors.
    Changed the registers intentionally: the firmware repaired the drivers each time.
17. Made a new design for the setup page with the design rules above. A test in Edge with a simulated
    clock was successful.
18. Added host names for the NTP servers and the DNS settings. The previous NTP addresses stayed
    available after the update. The clock used the DNS servers from DHCP and from RDNSS. Tests with
    the NTP Pool, an incorrect name, Quad9 and a DNS request before each sync were successful.
19. Compared the network code with the official Pico examples and the documentation in the SDK. Changed
    the number of buffers, the address check of DHCP and the locks. The IPv4 address is now available
    some seconds earlier.
20. Added the factory reset and separate DNS fields for IPv6 and IPv4. A test on the clock showed that
    the factory reset erases the full settings memory.
21. Removed the DNS servers from DHCP and from RDNSS. The clock uses only the servers in the settings.
22. Added Bluetooth and the BOOTSEL button. A test with 300 save operations while Bluetooth was on showed
    no errors in the display drivers. Pairing with the PIN on a Windows computer was successful.
23. Did a test of Bluetooth in Chrome on Windows. The clock refused an incorrect PIN and accepted the
    correct PIN. The next connection did not need a PIN. The button and the factory reset with the button
    operated correctly.
24. Did a factory reset and a full setup through Bluetooth, without USB. All steps were successful. After
    the factory reset, it was necessary to remove the clock from the Bluetooth devices of Windows.
25. The time server of the user has a ULA and a GUA, and the DNS server changes their sequence. Added the
    DNS client that gets all addresses. The clock selected the ULA each time. A test with an incorrect
    ULA showed that the clock changes to the GUA after 30 seconds.
26. Added the check of the servers to the setup page. Tests on the clock and in Edge were successful.
27. Did the security check and corrected the problems. A new test of the pairing in Windows is necessary.
28. Moved the source files to `src/`. The function of the firmware did not change.
29. Compared the code of the PCA9622 and the APA102 with the datasheets. Moved the code of the RGB LEDs to
    `rgb_leds.c`. The segments and the brightness now go to a driver in one transfer. A test on the clock
    with a transfer that was too long showed that the configuration stays correct. With the previous
    option, the same transfer changed it. 20,000 write operations and 5,000 checks showed no errors.
30. Corrected the rounding of the RGB colors. The mean error is now 0.25 steps (before: 0.52). Weak colors
    do not become dark.
31. Compared the firmware with the documentation of the Pico SDK (2026-12-29). Filled the stack of each core
    intentionally: the Pico restarted, got the time again and showed the correct reason.
32. Added the git commit and the version of the SDK to the technical details of the setup page.
33. Divided the setup page into separate files with documentation. A test in Edge with a simulated clock was
    successful. Images of the old page and the new page are the same, but one button moved some pixels and a
    dash replaces a colon.
