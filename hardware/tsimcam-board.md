# LilyGO T-SIMCam V1.3: board probe results

Probed 2026-12-14 with `tsimcam/tools/probe.sh`. Raw output: [probes/tsimcam-20261214-0149.txt](probes/tsimcam-20261214-0149.txt).
Camera details are in [tsimcam-gc2145.md](tsimcam-gc2145.md).
Pin facts come from the V1.3 schematic and an earlier live probe of this board.


## Summary

- ESP32-S3 at 240 MHz with **8 MB PSRAM** and **16 MB flash**.
- WiFi is **2.4 GHz only**.
- Power is **USB-C only**: there is no 5 V pin.
- Almost every pin is used by the board itself. We use IO45/IO46 on the 6-pin header for the STM32 link.
- Security fuses are untouched, so nothing irreversible has been done to the chip.


## Chip

| Item | Value |
|---|---|
| Chip | ESP32-S3 (QFN56), revision v0.2 |
| CPU | dual core, 240 MHz, plus a low-power core |
| Radio | WiFi (2.4 GHz) and Bluetooth 5 LE |
| PSRAM | 8 MB, inside the chip package (AP Memory, 3.3 V) |
| Flash | 16 MB, Winbond W25Q128, quad SPI, 3.3 V |
| Crystal | 40 MHz |
| USB | built-in USB serial/JTAG, ID `303a:1001` |
| WiFi MAC | `e4:b0:63:8a:ee:5c` |
| Optional unique ID | `66 23 83 11 81 ca ea 3f ea a7 06 72 dd 50 8c a1` |


## Security fuses

All at factory defaults:
- Secure boot: off
- Flash encryption: off
- Keys: none burned
- JTAG and USB-JTAG: still enabled
- Download mode: enabled

Only the factory calibration fuses (ADC, temperature, voltage regulator) are set.


## Flash layout

Partition table at 0x8000, the standard `default_16MB.csv` layout:

| Name | Type | Offset | Size |
|---|---|---|---|
| nvs | settings storage | 0x9000 | 20 KB |
| otadata | update state | 0xE000 | 8 KB |
| app0 | app slot 1 | 0x10000 | 6400 KB |
| app1 | app slot 2 | 0x650000 | 6400 KB |
| spiffs | file storage | 0xC90000 | 3456 KB |
| coredump | crash dumps | 0xFF0000 | 64 KB |

Two app slots make updates over WiFi possible. Our firmware is about 0.9 MB of the 6.25 MB slot.


## Memory at runtime

- Internal heap: about 339 KB in total. Live use per part (camera, WiFi, encoders) is shown at `http://<board>/mem`.
- PSRAM: 8 MB, about 1 MB used.


## Pins

| GPIO | Use |
|---|---|
| 0 | BOOT button (pressed = low) |
| 1 | power enable (must stay high) |
| 2 | microphone data |
| 3 | battery voltage sense (ADC) |
| 4, 5 | camera SDA, SCL |
| 6 to 17 | camera data and timing lines |
| 18 | IR-cut filter |
| 19, 20 | USB |
| 21 | Mini PCIe status LED (input) |
| 38, 39, 40, 47 | microSD card (MOSI, SCK, MISO, CS) |
| 41, 42 | microphone clock lines |
| 43, 44 | P1 header (a small JST socket) |
| **45, 46** | Mini PCIe modem UART, on the 6-pin header. **Our STM32 link:** IO45 to PA10, IO46 to PA9 |
| 48 | Mini PCIe reset |

**Free pins:** effectively none, apart from GPIO0 (the BOOT button).

**IO45 warning:** IO45 is a boot strapping pin. It may only connect to the STM32's RX pin (an input),
never to anything that drives it high while the board powers up.


## Onboard parts

| Part | Notes |
|---|---|
| Microphone | MEMS MSM261S4030H0R, I2S, left channel. Used by the sound meter and guard mode |
| Speaker | none (no DAC or amplifier) |
| Mini PCIe and nano-SIM | socket only. **No modem is fitted** (it didn't answer `AT`) |
| microSD | SPI mode. Not used by our firmware |
| Power | USB-C 5 V only, regulated to 3.3 V. There is also a 1-cell Li-Po connector with a charger |


## Health on the car (2026-12-17)

- Chip temperature **62 °C** after 12 minutes of camera, tracker and WiFi (49.5 °C earlier the same day). The ESP32-S3
  is rated to 105 °C, and its own sensor is rough, so this is fine; watch it if the board gets closed in a box.
- Video 15 to 19 fps, tracker 34.5 fps, internal heap 79 KB free (lowest 51 KB), WiFi -74 to -77 dBm on the home network.
- Of the frames the STM32 sends to it, 3 in 3,950 failed their check since boot (the known Blue Pill → T-SIMCam byte errors).

## Quirks

- **esptool's reset can leave the board stuck in download mode** (no app, no WiFi).
  Fix: press RESET, or pulse RTS from the host (DTR low, RTS high for 100 ms, then RTS low). The probe script does this.
- **Opening the USB serial port from Python** with default settings can reset the board.
- **USB cables:** the USB-B to USB-C cable from the kit is effectively charge-only.
  It gives `error -71` or "device not accepting address". Use the USB-C to USB-C cable, or flash over WiFi.
- **Serial port permissions on Arch-based Linux:** the port belongs to the `uucp` group, not `dialout`.
