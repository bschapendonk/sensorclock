# Notes

The open tasks and the important decisions of the Pico W firmware. All documentation and all comments in the
code use Simplified Technical English (ASD-STE100). The text *(not verified)* identifies information that is
not sure.

| File | Contents |
|------|----------|
| [CHANGELOG.md](CHANGELOG.md) | The changes for each date |
| [docs/hardware.md](docs/hardware.md) | Pins, power, I2C addresses, workarounds, display drivers and RGB LEDs |
| [docs/firmware.md](docs/firmware.md) | The two cores, settings, watchdog, light effects and libraries |
| [docs/network.md](docs/network.md) | WiFi, NTP, DNS and the check of the servers |
| [docs/setup-page.md](docs/setup-page.md) | Design rules, Bluetooth, BOOTSEL button and security |

The steps to build and install the firmware are in the [README](../../README.md).

## Open tasks

- [ ] Do a test of the setup page in `setup_page/` with the real clock.
- [ ] Do a test of the Bluetooth pairing in Windows. The security correction of 2026-12-26 changed this code.
- [ ] Operate the clock for some days. Then examine "On since" and "Last start" on the setup page. A previous
  version operated for approximately two days, but it did not show automatic restarts.
- [ ] Do a test with the WiFi network off.
- [ ] Later: add the sensors. The rotary encoder is not installed on the clock.

## Decisions

- **Reference:** the .NET version (`software/cs/dotnet`) is the reference for the function of the clock.
- **Function:** the firmware is only a clock. The heater of the gas sensor stays off.
- **Time source:** the clock gets the time from an NTP server through WiFi. The DS3231 is not in use.
- **No battery:** after a power failure, the clock shows dashes until the first sync. If this becomes a
  problem, add a DS3231 module. Connect SDA to GP10, SCL to GP11 and VCC to 3.3 V.

> **CAUTION:** Do not connect a battery to VSYS. When there is no USB power, Q1 is on. The battery then
> supplies the full 5 V rail of the clock.
