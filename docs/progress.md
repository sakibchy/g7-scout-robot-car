# G7 Scout progress

Last updated: 2026-12-15

Related files:
- Tested wiring and how each part was checked: [wiring-tested.md](../hardware/wiring-tested.md)
- Pin plan: [pinmap.md](../hardware/pinmap.md)
- Build steps: [build-guide.md](build-guide.md)

Status words used below: **Done**, **Partly done**, **Waiting for parts**, **Not started**.


## At a glance

| Status | Connections | Features |
|---|---|---|
| Done | 1, 2, 9 | T-SIMCam firmware, Manual mode, safety stops, obstacle rule, Idle mode |
| Partly done | 3, 8 | radar view, battery level |
| Waiting for parts | 4, 5 | |
| Not started | 6, 10 | mode menu, Obstacle mode, Line mode, Follow-me mode |

**The main blocker** is power and motors (connections 3, 4 and 5). The RoboticsBD power parts arrived 2026-12-16, so these can start now.


## Connections

| # | Connection | Status | Next step |
|---|---|---|---|
| 1 | ST-LINK to STM32 | Done | none |
| 2 | T-SIMCam and STM32 (UART) | Done | none (header soldered 2026-12-16, 0 errors) |
| 3 | STM32 to L298N to motors | Partly done | wire the speed pins (motors tested on battery) |
| 4 | Battery and power wiring | Partly done | works without the BMS (buck OUT 5.00 V); BMS gave no output |
| 5 | 5 V to the T-SIMCam | Done | runs from the buck's 5 V rail through the USB-C lead (2026-12-16) |
| 6 | OLED screen | Not started | need the OLED size and pins |
| 7 | ~~4x4 keypad~~ | Dropped | too cumbersome (2026-12-16); modes from the phone |
| 8 | Ultrasonic sensor and servo | Partly done | add the servo |
| 9 | Line sensor | Done | mount it firmly, about 3 mm above the floor |
| 10 | Battery voltage reading | Not started | needs the battery |

### Details

**1. ST-LINK to STM32** (done 2026-12-14)
Flashing and live debugging over SWD.

**2. T-SIMCam and STM32** (done 2026-12-15)
- Wires: T-SIMCam IO45 to A10, IO46 to A9, GND to G.
- Measured 20 frames per second in, 10 out, with no errors.
- Header soldered 2026-12-16: 60 s with 0 errors in both directions. **The GND wire is required** (without it: about 2,000 errors per second).

**3. STM32 to L298N to motors** (partly done)
- Done: direction pins IN1 to IN4 on B12 to B15, tested 2026-12-14.
- Done: both motors on the 2S battery, forward and reverse, 2026-12-16. Direction fixed in software (`motor.c`).
- To do: find which ENA/ENB pin is the input, wire A0 and A1 (speed).

**4. Battery and power wiring** (parts arrived 2026-12-16)
- Plan: 2S 18650 battery, BMS, switch, then the L298N and the 5 V buck converter.
- Parts from RoboticsBD (1,734 BDT) arrived 2026-12-16.
- After delivery: charge the cells to 4.2 V, set the buck to 5.0 V.

**5. 5 V to the T-SIMCam** (done 2026-12-16)
USB-C power lead on the 5 V rail. Don't plug it into the laptop at the same time.

**6. OLED screen** (not started)
I2C on B6 and B7.

**7. 4x4 keypad** (dropped 2026-12-16)
Too cumbersome. Modes are chosen from the phone page; the OLED shows the current mode.

**8. Ultrasonic sensor and servo** (partly done)
- Done: HC-SR04 on A11 (Trig) and A8 (Echo), tested 2026-12-15, accurate to about 1 cm. It must run on 5 V.
- To do: servo on A6 to sweep the sensor for the radar view.

**9. Line sensor** (done 2026-12-15)
- Pins A15, B3, B4, B5, B8. All 5 channels work and see black tape one channel at a time.
- Its range is very short: mount it firmly about 3 mm above the floor or it reads everything as black.

**10. Battery voltage reading** (not started)
A divider made from 10 kΩ resistors into A4. Needs the battery.


## Modes and features

| Feature | Status | Notes |
|---|---|---|
| T-SIMCam firmware | Done | camera, WiFi, phone page, colour tracker, updates over WiFi |
| Manual mode (drive from the phone) | Done | **drove on its own battery 2026-12-16** (wheels lifted, full speed only until A0/A1 are wired) |
| Safety stops | Done | E-STOP, phone page closed, link lost for 200 ms: all three tested |
| Several phones at once | Done | one driver at a time, takeover after 1 s idle, E-STOP latched until released (2026-12-15) |
| Obstacle rule in Manual | Done | no forward driving under 20 cm, slower from 50 cm; reverse still allowed |
| Idle mode and laptop motor test | Done | `stm32/tools/motor.sh` |
| Radar view on the phone | Partly done | phone page ready; needs the servo (connection 8) |
| Battery level on the phone | Partly done | phone page ready; needs connection 10 |
| Mode menu | Not started | on the phone page; the OLED shows the current mode (6) |
| Obstacle mode | Not started | needs the servo (8) |
| Line mode | Not started | sensor ready (9); needs the motors |
| Follow-me mode | Not started | colour tracking works on the T-SIMCam; the STM32 steering code is not written |


## To do

1. Solder the T-SIMCam header pins IO45, IO46 and GND.
2. ~~Receive the RoboticsBD order~~ (arrived 2026-12-16).
3. Find a soldering iron. The BMS needs soldering too.
4. Buy locally: zip ties and a bright green band.


## Log

### 2026-12-14
- STM32 identified as an F103C6. Blink and the 72 MHz clock verified.
- L298N tested on the bench. The STM32 drives IN1 to IN4.
- The 9 V battery was too weak for the motors, so the power parts went into the cart.

### 2026-12-15
- UART link to the T-SIMCam working on IO45 and IO46. Measured with no errors ([report](../hardware/probes/uart-link-2026-12-15.md)).
- Manual mode written. All three safety stops tested.
- Ultrasonic sensor working. It needs 5 V: on 3.3 V it gets stuck.
- Obstacle rule added to Manual mode and tested.
- Line sensor wired and tested. Short range; needs a firm, low mount ([report](../hardware/probes/line-sensor-2026-12-15.md)).
- Wrote `wiring-tested.md`.
- Multi-phone fix on the T-SIMCam: one driver at a time, latched E-STOP. Tested with two simulated pages.
- T-SIMCam can join a phone hotspot (second known network); with no known network it runs its own WiFi only.

### 2026-12-16
- RoboticsBD power order arrived (cells, 2S holder, BMS, USB-C lead, power wire, servo bracket, foam tape).
- Motor test on the 2S battery: both wheels spin forward and reverse (left motor's loose wires fixed). Both were reversed; flipped in `motor.c`.
- Keypad dropped (too cumbersome). Modes come from the phone only; its 8 pins are spare now.
- T-SIMCam header soldered. UART link clean in both directions (0 errors in 60 s) once the GND wire was connected.
- BMS soldered (pads 0V/4.2V/8.4V = green/orange/yellow; P+ = **blue**, P- = **red**, colours swapped and labelled). Voltages not measured yet.
- Power wired without the BMS (it gave no output): battery, switch, splitters, L298N and buck all power up. Buck IN 8.36 V, OUT set to 5.00 V.
- **First drive on battery:** Blue Pill and T-SIMCam on the 5 V rail, link 10/s with 0 errors, Manual mode over WiFi: forward, back, spins and E-STOP all work (wheels lifted).

### 2026-12-17
- Camera flip fixed (library bug), set to Flip + Mirror. Camera tilt adjusted; tracker hue min raised 35 -> 45 (the floor read as green).
- Obstacle mode written and simulated (not tried on the car yet: no ultrasonic fitted).
- Software speed control on IN1-IN4 (100 Hz): the page Speed slider works without wiring ENA/ENB.
- ST-LINK got stuck; replugging it fixed it.
- **WiFi flashing for the Blue Pill** through the T-SIMCam: `python3 tools/stm32_flash.py` in `stm32/`, about 3.5 s.
