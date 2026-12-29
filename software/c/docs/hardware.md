# Hardware

The information comes from the schematic of the clock (`hardware/pdf/sensorclock.pdf`), the PCB file of the
adapter (`picow_adapter.kicad_pcb`), the datasheets and tests on the clock.

## USB power and clock power

> **CAUTION:** If the adapter is on the clock, set the 12 V supply to on before you connect USB. If you do not
> do this, the Pico sends a signal to U8 when U8 has no power. Disconnect USB before you set the 12 V supply
> to off.

You can connect USB while the clock supplies the adapter. Q1 (DMG2305UX, P-channel MOSFET) isolates
the two supplies. The gate connects to VBUS, the source to VSYS and the drain to the +5 V rail of the clock.

- When USB is connected, Q1 is off. The body diode of Q1 conducts only from the clock to VSYS. Thus USB cannot
  supply the 5 V rail of the clock. The diode on the Pico prevents a current from VSYS to USB.
- When USB is not connected, Q1 is on. The clock supplies the Pico.

Do this check to make sure that Q1 is correct *(not measured)*:

1. Disconnect USB.
2. Set the 12 V supply to on.
3. Measure the voltage between pin 40 (VBUS) of the Pico and ground. It must be approximately 0 V.
4. If the voltage is approximately 5 V, do not connect USB.

## Pins of the adapter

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
- GP0, GP1 (UART) and SWD do not connect to the clock.
- SW1 is the reset button. It connects to RUN.

## 3V3 switch

When GP3 is low, the 3V3 regulator of the clock is off. The regulator supplies the I2C devices and the I2C
pull-ups. The Pico has pull-downs on its pins after a reset. Thus the firmware must set GP3 to high before it
uses I2C.

The .NET version does not control this switch. The Raspberry Pi has a pull-up on GPIO5, and this is the
possible cause that it operates correctly *(not verified)*.

## I2C devices

The bus operates at 400 kHz. This is the maximum speed of the TSL2561.

| Address | Device | Notes |
|---------|--------|-------|
| `0x70` | All PCA9622 drivers | LED All Call address |
| `0x71` | U2, hours | Subaddress 1. Refer to "Incorrect address of U2". |
| `0x01` | U3, minutes | |
| `0x02` | U6, seconds | |
| `0x39` | TSL2561 light sensor | The address comes from the UWP code. |
| `0x68` | MCP3425 ADC | The DS3231 has the same address, but it is not in use. |
| `0x77` | BME280 | The address comes from the UWP code. |

`0x01` and `0x02` are reserved addresses. The SDK refuses them only when the parameter assertions are on. The
default is off. Do not enable `PARAM_ASSERTIONS_ENABLE_ALL` or `PARAM_ASSERTIONS_ENABLED_HARDWARE_I2C`.

## Display drivers (PCA9622)

`display.c` uses the names of the registers and bits in the
[datasheet](https://web.archive.org/web/20200924061255/https://www.nxp.com/docs/en/data-sheet/PCA9622.pdf)
(Rev. 5, 2 June 2014).

### Segments

The outputs LED0 to LED15 of each driver connect to these segments. The decimal point of the last digit is
output LED10 of U6.

- Tens digit: C D E G F DP A B
- Ones digit: G F DP A B C D E

### Incorrect address of U2

All address pins of U2 connect to ground. Thus its address is `0x00`, which is the general call address. The
firmware uses subaddress 1 for U2. The function `display_init` does this sequence:

1. Send the software reset to all drivers.
2. Write `MODE1 = 0x09` (`SUB1` and `ALLCALL`) to the All Call address. The oscillators start. This takes a
   maximum of 500 us.
3. Write 0 to all PWM registers and `0xFF` to `LEDOUT0` to `LEDOUT3`, also to the All Call address.
4. Write `MODE1 = 0x01` (`ALLCALL`) to `0x01` and `0x02`. This disables subaddress 1 on U3 and U6.

After this sequence, only U2 answers on `0x71`. The sequence is necessary after each power-on of the 3V3 supply.

### Repair of the drivers

A write operation to the flash memory stops the two cores. If this occurs during an I2C transfer, a driver can
write the remaining data to incorrect registers. This made the seconds dark. The firmware prevents and repairs
this problem:

- Core 1 calls `board_transfer_begin` before it uses I2C and SPI. This disables the interrupt that stops
  core 1. Thus each write operation to the flash memory waits until the transfer is complete.
- The auto-increment option `111` permits a transfer to change only the PWM registers, `GRPPWM` and `GRPFREQ`.
- Each second, `display_check` examines the registers of each driver. If a register is incorrect, the firmware
  sends the software reset and starts the drivers again.
- If this is not sufficient, the firmware sets the 3V3 supply to off for 3 seconds. A driver does a reset only
  if its supply is below 0.2 V. A time of 0.1 seconds is too short, because of the capacitors.

### Brightness

- `GRPPWM` sets the full level of the brightness. The PWM registers of the segments set the part between two
  levels.
- The group control operates at 190 Hz, and the PWM of each output at 97 kHz. At a brightness of 1, the group
  control gives two pulses of 10 us. With only the PWM of the outputs, the pulse is 0.04 us. This is possibly
  too short for the outputs.
- All segments of a driver change together at the end of a transfer (`OCH` = 0).

## RGB LEDs (APA102C)

`rgb_leds.c` uses the names in the [datasheet](https://cdn-shop.adafruit.com/datasheets/APA102.pdf).

- An LED frame has three 1 bits, 5 bits for the global brightness, then blue, green and red. The global
  brightness has only 31 levels. Thus the firmware also scales the colors.
- The datasheet uses 1 bits for the end frame. The firmware uses 0 bits, because only the clock pulses are
  necessary.
- The LEDs read the data at the rising edge of the clock (SPI mode 0).
- The LEDs show random colors at power-on. The 5 V rail supplies them, thus the 3V3 switch does not set them to
  off. The firmware sends the data at each update, because the clock can get power after the Pico.
