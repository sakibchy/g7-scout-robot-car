# G7 Scout

Multi-mode smart robot car with vision-based follow-me.

CSE331L (Microprocessor Interfacing & Embedded Systems Lab), Section 4, Group 7. Proposal: [`docs/proposal.pdf`](docs/proposal.pdf).

The car follows a line, avoids obstacles, shows a radar view on an OLED, and follows a person wearing a coloured band. It can also be driven from a phone: the T-SIMCam serves the control page itself (no separate app), at `http://192.168.4.1/` on its own WiFi `G7-Scout`.

## How it fits together

```
 phone ──WiFi── T-SIMCam (ESP32-S3) ──UART── STM32 Blue Pill ── motors, servo, OLED
               finds the band,                main brain:         ultrasonic, IR line
               video + control page           modes + safety      sensors, keypad
```

The STM32 makes every driving decision. The camera board only reports where the target is and what the app asked for.

## Repository

| Folder | What | Status |
|---|---|---|
| [`tsimcam/`](tsimcam/) | ESP32-S3 firmware: vision, WiFi, phone control page, sound meter / guard, OTA | working on the board (GC2145 camera); STM32 link untested |
| [`stm32/`](stm32/) | Blue Pill (STM32F103C6) firmware: motors, sensors, modes | toolchain + blink working; motors next |
| [`docs/`](docs/) | proposal, **[progress tracker](docs/progress.md)**, [build guide](docs/build-guide.md) (steps, layout, power, open decisions), [UART protocol](docs/protocol.md), [ideas for later](docs/ideas.md) | |
| [`hardware/`](hardware/) | [pin map](hardware/pinmap.md), [tested wiring](hardware/wiring-tested.md), [parts list](hardware/bom.md), board notes, [probe dumps](hardware/probes/) | |

## Toolchain (Linux)

- PlatformIO (`pio`) for both firmwares
- `st-flash` / `openocd` + ST-LINK for the STM32
- On Arch, serial ports are owned by the `uucp` group: run `sudo usermod -aG uucp $USER`, then log in again

## Rules

- Never commit passwords or API keys. Put them in a `secrets.h`, which is gitignored.
- If you change the UART protocol, update `docs/protocol.md` and both firmwares in the same commit.
- Update `hardware/pinmap.md` before wiring a pin.

## Team

| Name | ID |
|---|---|
| Abdullah Al Sakib Chowdhury | 2222655042 |
| Samia Nawar | 2322030642 |
| Jubayed Ahmed Sahel | 2221173042 |
| Khadiza Tabassum | 2311797042 |
| Ayesha Hossain | 2312918042 |
- Update `docs/progress.md` when a connection or feature changes status.
