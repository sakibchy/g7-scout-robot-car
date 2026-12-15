# Line sensor probe, 2026-12-15

The board is the RoboticsBD **RBD-1207 "Line Following Sensor 5 Array"**.


## Summary

- **It works.** All 5 channels read separately and see black tape one channel at a time.
- **White reads 0, black reads 1.** The code already expects this.
- **Its range is very short.** It needs to sit about **3 mm** above the floor, mounted firmly.
- **There are no adjustment knobs.** Height and the floor surface are the only things you can change.
- **Marker ink doesn't work** as a line. Use black electrical tape.


## Wiring used

| Sensor pin | Blue Pill pin | Notes |
|---|---|---|
| VCC | 5 V | from the ST-LINK's 5V pin, shared with the ultrasonic sensor |
| GND | G | |
| OUT1 to OUT5 | A15, B3, B4, B5, B8 | sensors S1 to S5. All these pins are 5 V tolerant |

A15, B3 and B4 are JTAG pins after reset. The firmware turns JTAG off and keeps SWD, so the ST-LINK still works.

**Code:** `stm32/src/line.c`.
**Live view:** `stm32/tools/line.sh -w`. In its display, `##` means black (or no surface) and `..` means white.


## Product specs

From the [RoboticsBD product page](https://store.roboticsbd.com/sensors/1207-line-following-sensor-5-array-robotics-bangladesh.html), read 2026-12-15.

| Item | Value |
|---|---|
| Sensors | 5 x TCRT5000 (infrared LED plus light sensor), 15 mm apart |
| Logic chip | 74HC14D Schmitt-trigger inverter, which gives clean digital outputs |
| Supply | 5 V (current not stated) |
| Output | one digital output per sensor |
| Sensing distance | 0.5 to 1 cm |
| Pins, in order | VCC, GND, OUT1 to OUT5 |
| Indicator LEDs | one per sensor |
| Size and weight | 100 x 20 x 12 mm, 16 g, 3 mm mounting holes |
| Adjustment knobs | none (confirmed on our board) |
| Calibration advice | only a seller reply to a review: calibrate with white and black paper |
| Reviews | several complain about short range or channels not detecting. That matches what we saw |

The page calls the output "analogue" in one place. Our measurements show it is digital.


## Measurements

All read from the STM32 over the ST-LINK.

**1. The outputs are actively driven.**
All 5 read the same with the STM32 input floating, with its pull-down on, and with its pull-up on (40 samples each).
So the sensor drives full 5 V and 0 V, and no extra resistors are needed.

**2. Polarity.**
- Pressed flat on white paper: all channels read 0 (light reflected).
- Lifted, or no reflection: all read 1.
- So 1 means black or nothing, 0 means white. This matches `LINE_BLACK_IS_HIGH 1` in `line.c`.

**3. All 5 channels work, each on its own pin.**
While the board was lifted and lowered, the pins changed one at a time (for example 10000, then 11100, then 11111).

**4. The range is very short.**
- On a coin stack of about 5 to 8 mm over white paper: every channel read 1 (no reflection) for 18 seconds.
- Held by hand close to the paper: S1 to S3 sometimes saw white; S4 and S5 never did.
- Only when nearly touching the paper did all 5 see white.
- In practice it works near the low end of its 0.5 to 1 cm rating.

**5. Marker ink is not seen as black.**
Many inks reflect infrared light, so a marker line looks white to the sensor. Use black electrical tape or a laser-printed line.

**6. Black tape test: passed.**
- Setup: sensor on coin shims of about 2 to 3 mm, tape running front to back, paper slid sideways underneath.
- Seen: `00100` (tape under S3 only), `00110` (tape between S3 and S4), and `00000` (all white) with the tape away.
- Earlier attempts failed for two reasons: the sensor was too high, and the tape lay along the sensor row instead of across it.
- A short all-black flash came back about every 1.5 seconds. That was the board rocking as the paper slid.
  With such a short range, 1 to 2 mm of lift reads as black. **The sensor needs a rigid mount.**

**7. JTAG was turned off correctly, with SWD still on.**

| Register | Value | Meaning |
|---|---|---|
| AFIO_MAPR | 0x02000000 | JTAG off, SWD on |
| GPIOA_CRH | 0x488424B4 | PA15 is a floating input |
| GPIOB_CRL | 0x44444444 | PB3, PB4, PB5 are floating inputs |
| GPIOB_CRH | 0x22224444 | PB8 is a floating input; PB12 to PB15 are the motor outputs |


## Setting it up on the car

- **Height:** mount it about **3 to 6 mm** above the floor, with all 5 sensors level. Check it over the real floor.
- **Track:** matte black electrical tape at least **15 mm wide** on a light, matte floor. At that width the line is
  always under at least one sensor. Shiny surfaces and sunlight make it worse.
- **Calibrating this board means choosing the height.** Lower it until every channel reads white over the floor,
  then check each one reads black over the tape. If one channel never sees white, that end sits higher: put a shim under it.
- **In the code:** all five reading black means the sensor can't see the floor (lifted, or off the track).
  Line mode should treat that as "line lost", not "all black".


## Still unknown

- Do the indicator LEDs light over white or over black?
- How much current does it draw? (Needs a multimeter.)
