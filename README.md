# sensorclock
![Alt text](/assets/1.jpg?raw=true)
![Alt text](/assets/2.jpg?raw=true)

I'm a software engineer by trade and I was looking for a nice project to use [Windows 10 IoT Core](https://dev.windows.com/en-us/iot) running on a Raspberry Pi 2 Model B.
So I decided on an clock inspired by Steve Gardner's [6 Digit LED Clock](http://sdgelectronics.co.uk/ledclock-projects/) project.
Initially I only planned on the clock, but I ended up addeding a bunch of sensors that might be used for some "IoT" in the feature.

Everything is controlled thru I2C, except the RGB leds which use SPI, some GPIO's for the rotary encoder, interrupts from the sensors and control lines to turn off the +3V3 (to reset all I2C devices). Basically any MCU that has I2C, SPI and some GPIO's can be used.

*The new Raspberry Pi 3 is pin compatible and runs even better*

* [Schematic](/hardware/pdf/sensorclock.pdf)
* [Board Top](/hardware/pdf/sensorclock_top.pdf)
* [Board Bottom](/hardware/pdf/sensorclock_bottom.pdf)
* [Gerbers](/hardware/gerber)

## Raspberry Pi Pico W version
A Raspberry Pi Pico W can control the clock. It replaces the Raspberry Pi.

* The [adapter board](/hardware/picow_adapter) (KiCad) connects the Pico W to the Raspberry Pi connector of the clock.
* The [firmware](/software/c) (C, Pico SDK) gets the time from an NTP server through WiFi.
* The [notes](/software/c/NOTES.md) contain the open tasks and the links to the documentation.
* The [changelog](/software/c/CHANGELOG.md) contains the changes for each date.

**CAUTION: If the adapter is on the clock, set the 12 V supply to on before you connect USB. Disconnect USB before you set the 12 V supply to off.**

1. Install the tools. On Ubuntu: `sudo apt install build-essential cmake git python3 gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib`.
2. Go to the directory `software/c`.
3. Run `PICO_SDK_FETCH_FROM_GIT=on cmake -S . -B build`. CMake gets the Pico SDK from the internet.
4. Run `cmake --build build --parallel`.
5. Set the 12 V supply of the clock to on.
6. Connect the USB cable to the Pico.
7. Hold the BOOTSEL button of the Pico. Push the reset button on the adapter and release it. Then release the BOOTSEL button.
8. Copy `build/clock.uf2` to the `RPI-RP2` drive.
9. Open `setup_page/setup.html` from the disk in Chrome or Edge.
10. Connect to the clock and write the data of your WiFi network and your time servers.

If the Pico SDK is already on your computer, set the environment variable `PICO_SDK_PATH` to its directory. Then `PICO_SDK_FETCH_FROM_GIT` is not necessary.

## things learned / improvements / mistakes
* U2 has an invalid I2C address
 * [Workaround] Use ALLCALL to enable SUBADDR1 on all PCA9622's, then disable SUBADDR1 on the good addressed PCA9622's and use SUBADDR1 to address the wrong addressed U2
* The MCP3425 and DS3231 have the same I2C address #fail
 * [Workaround] For now I cut the SDA/SCL traces to the DS3231
* The interconnect between te sensorclock and the Raspberrry Pi 2
 * This is a custom cable which saved time in design process of the board (less complex routing), but in hindsight this was a mistake since the assembly of the cable is quite difficult and error prone.
 
## features
* Windows 10 IoT Core controlled
* Six 7-segment 70mm (2.3") high displays
* Eight APA102C serial controlled RGB led's for ambient lighting or mood indication
* Temperature, humidity, barometric pressure, ambient light and air quality sensors
* Mechanical rotary encoder with switch for user input

## components
* Raspberry Pi 2 Model B
* ~~DS3231 [http://datasheets.maximintegrated.com/en/ds/DS3231.pdf]~~ (address conflict)
* PEC16 [http://www.bourns.com/data/global/pdfs/pec16.pdf]
* APA102C [http://www.adafruit.com/datasheets/APA102.pdf]

### clock
* PCA9622 [https://web.archive.org/web/20200924061255/https://www.nxp.com/docs/en/data-sheet/PCA9622.pdf]
* SA23-11SRWA [http://www.kingbrightusa.com/images/catalog/spec/SA23-11SRWA.pdf]

### sensors
* SparkFun Atmospheric Sensor Breakout - BME280 [https://www.sparkfun.com/products/13676]
* SparkFun Luminosity Sensor Breakout - TSL2561 [https://www.sparkfun.com/products/12055]
* MQ-135 air quality sensor, ADC and loadswitch
 * MCP3425 [http://ww1.microchip.com/downloads/en/DeviceDoc/22072b.pdf]
 * AP2280 [http://www.diodes.com/_files/datasheets/AP2280.pdf]

**!!This is a work in progress, use at your own risk!!**

## renders

![Alt text](/assets/sensorclock_bottom_components.png?raw=true)
![Alt text](/assets/sensorclock_top_components.png?raw=true)
![Alt text](/assets/sensorclock_bottom.png?raw=true)
![Alt text](/assets/sensorclock_top.png?raw=true)
