# G7 Scout

A multi-mode smart robot car that can follow a person carrying a coloured object (right now: a red key fob).

CSE331L (Microprocessor Interfacing and Embedded Systems Lab), Section 4, Group 7.
Proposal: [docs/proposal.pdf](docs/proposal.pdf).


## What the car does

| Feature | Status (2026-12-17) |
|---|---|
| Driven from a phone or PC (W A S D). No app to install: join the car's WiFi `G7-Scout` and open `http://192.168.4.1/` | **works**, on its own battery |
| Obstacle warnings while driving: banner, beeps, spoken warnings, "brake" alarm | **works** |
| Avoids obstacles by itself (Avoid mode) | written, tested with the wheels lifted |
| Follows a person carrying a coloured object, using its camera (Follow mode) | written and simulated; tracker set to a red key fob |
| Follows a black line | sensor works, mode not written |
| Radar view of what is in front | page ready, needs the servo |
| Updates over WiFi, both boards | **works** |

Details: [progress tracker](docs/progress.md).


## How it fits together

There are two boards, joined by a 3-wire serial (UART) link.

| Board | Job |
|---|---|
| **T-SIMCam** (ESP32-S3) | camera, WiFi, the phone control page, finding the coloured target (a red key fob) |
| **STM32 Blue Pill** | the main brain: motors, sensors, modes and every safety decision |

```
  phone  --WiFi--  T-SIMCam  --UART--  STM32  --  motors, servo, OLED,
                                                  ultrasonic, line sensor
```

The STM32 makes every driving decision. The camera board only reports where the band is and what the phone asked for.
If the link drops, the STM32 stops the car by itself.


## Repository

| Folder | Contents | Status |
|---|---|---|
| [tsimcam/](tsimcam/) | camera board firmware: vision, WiFi, phone page, sound meter, updates over WiFi | working |
| [stm32/](stm32/) | Blue Pill firmware: motors, sensors, modes ([how to build and flash](stm32/README.md)) | Manual, Avoid and Follow modes, speed control, safety stops; flashes over WiFi |
| [docs/](docs/) | proposal, guides and plans (see below) | |
| [hardware/](hardware/) | pins, parts, tested wiring, board notes, probe records | |

Most useful documents:
- [Progress tracker](docs/progress.md): what is done and what is next
- [Build guide](docs/build-guide.md): build steps, power wiring, layout, open decisions
- [Pin map](hardware/pinmap.md) and [tested wiring](hardware/wiring-tested.md)
- [Parts list](hardware/bom.md)
- [UART protocol](docs/protocol.md)
- [Ideas for later](docs/ideas.md)


## Tools (Linux)

- PlatformIO (`pio`) builds and flashes both firmwares.
- **Both boards update over WiFi**, with the car on the home WiFi (192.168.0.200) or its own (192.168.4.1):
  - T-SIMCam: `pio run -e ota -t upload --upload-port 192.168.0.200` in `tsimcam/`
  - Blue Pill: `pio run && python3 tools/stm32_flash.py` in `stm32/` (car in Idle). It goes through the T-SIMCam.
- The ST-LINK (`pio run -t upload` in `stm32/`) is the backup for the Blue Pill. If it says "unable to connect", replug it.
- Drive from a PC: open the control page and use W A S D (Space = E-STOP, 1 to 5 = modes).
  Scripted test drive: `python3 tsimcam/tools/drive.py`.
- On Arch, serial ports belong to the `uucp` group. Run `sudo usermod -aG uucp $USER`, then log in again.


## Rules

- Never commit passwords or API keys. Put them in `secrets.h`, which git ignores.
- If you change the UART protocol, update `docs/protocol.md` and both firmwares in the same commit.
- Update `hardware/pinmap.md` before wiring a pin.
- Update `docs/progress.md` when a connection or feature changes status.


## Team

| Name | ID |
|---|---|
| Abdullah Al Sakib Chowdhury | 2222655042 |
| Samia Nawar | 2322030642 |
| Jubayed Ahmed Sahel | 2221173042 |
| Khadiza Tabassum | 2311797042 |
| Ayesha Hossain | 2312918042 |
