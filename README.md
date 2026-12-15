# G7 Scout

A multi-mode smart robot car that can follow a person wearing a coloured band.

CSE331L (Microprocessor Interfacing and Embedded Systems Lab), Section 4, Group 7.
Proposal: [docs/proposal.pdf](docs/proposal.pdf).


## What the car does

- Follows a black line.
- Avoids obstacles.
- Shows a radar view of what is in front of it.
- Follows a person wearing a coloured band, using its camera.
- Can be driven from a phone. There is no app to install: the camera board serves the control page itself.
  Join the car's WiFi `G7-Scout` and open `http://192.168.4.1/`.


## How it fits together

There are two boards, joined by a 3-wire serial (UART) link.

| Board | Job |
|---|---|
| **T-SIMCam** (ESP32-S3) | camera, WiFi, the phone control page, finding the coloured band |
| **STM32 Blue Pill** | the main brain: motors, sensors, modes and every safety decision |

```
  phone  --WiFi--  T-SIMCam  --UART--  STM32  --  motors, servo, OLED,
                                                  ultrasonic, line sensor, keypad
```

The STM32 makes every driving decision. The camera board only reports where the band is and what the phone asked for.
If the link drops, the STM32 stops the car by itself.


## Repository

| Folder | Contents | Status |
|---|---|---|
| [tsimcam/](tsimcam/) | camera board firmware: vision, WiFi, phone page, sound meter, updates over WiFi | working |
| [stm32/](stm32/) | Blue Pill firmware: motors, sensors, modes | link, Manual mode, ultrasonic and line sensor working; motors wait on the battery |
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
- `st-flash` or `openocd` with the ST-LINK for the STM32.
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
