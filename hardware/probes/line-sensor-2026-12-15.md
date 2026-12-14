# Line sensor probe: RoboticsBD RBD-1207 "Line Following Sensor 5 Array", 2026-12-15

## Wiring during the probe

| Sensor | Blue Pill | Notes |
|---|---|---|
| VCC | 5 V (ST-LINK 5V pin, shared with the HC-SR04) | spec: 5 V |
| GND | G | |
| OUT1 … OUT5 | A15, B3, B4, B5, B8 (S1 … S5) | all 5 V tolerant. A15/B3/B4 are JTAG pins, freed in firmware |

Firmware: `stm32/src/line.c`. Live view: `stm32/tools/line.sh -w` (`##` = sees black / no reflection, `..` = white).

## What the product page says
Source: https://store.roboticsbd.com/sensors/1207-line-following-sensor-5-array-robotics-bangladesh.html (read 2026-12-15).

| Item | Value |
|---|---|
| Sensors | 5× **TCRT5000** (IR LED + phototransistor), **15 mm apart** |
| Logic chip | **74HC14D** (hex Schmitt-trigger inverter) → digital push-pull outputs |
| Supply | 5 V DC (current not stated) |
| Output | digital, one per sensor (the page also says "analogue" once; the measurements below show digital) |
| Detection distance | **0.5 – 1 cm** |
| Pins (in order) | VCC, GND, OUT1 … OUT5 |
| Indicators | a status LED on each sensor ("for the detection of black line") |
| Size / weight | 100 × 20 × 12 mm, 16 g, 3 mm mounting holes |
| Sensitivity knobs | **none**: confirmed on our board 2026-12-15. The threshold is fixed by the 74HC14 Schmitt trigger; **height and surface are the only adjustments** |
| Calibration | only a seller reply to a review: "calibrate the sensor using white and black paper" |
| Reviews | several say sensing distance is short or channels don't detect: matches what we saw |

## Measured (STM32 over the ST-LINK)

1. **Outputs are actively driven, not open-collector.** All 5 read the same (11111) with the STM32 input floating,
   with its 40 kΩ pull-**down** on, and with its pull-**up** on (40 samples each). The 74HC14's push-pull output wins
   both ways, so no pull resistors are needed and the levels are full 5 V / 0 V into the tolerant pins.
2. **Polarity:** pressed flat on white paper → all channels **0** (reflection). Lifted or no reflection → all
   **1**. So 1 = black / nothing, 0 = white. This matches `LINE_BLACK_IS_HIGH 1` in `line.c` (no change needed).
3. **All 5 channels are alive and on separate pins.** While the board was lifted and lowered, each pin changed
   independently (e.g. 10000 → 11100 → 11111).
4. **Range is very short.** On a coin stack (~5–8 mm) over white paper, every channel read **1**
   (no reflection) for 18 s. Held by hand close to the paper, S1–S3 sometimes saw white but S4/S5 never did. Only pressed
   nearly flat did all 5 see white. So in practice the threshold is near the low end of the 0.5–1 cm spec.
5. **Marker ink:** a black marker line was not seen as black (IR reflects off many inks). Use **black electrical
   tape** or a laser-printed line.
6. **Black-tape test: passed** (on ~2–3 mm coin shims, tape running front-to-back, paper slid sideways). Single-channel
   detections seen: `00100` (tape under S3 only) and `00110` (tape between S3 and S4); all white `00000` with the tape away.
   Earlier attempts failed because the sensor was too high, and because the tape lay along the sensor row.
   The run also showed a repeating all-black flash (~every 1.5 s): the board rocking or lifting as the paper slid. With a
   range this short, 1–2 mm of lift reads as black, so **the sensor needs a rigid mount**.
7. JTAG freed correctly: AFIO_MAPR = 0x02000000 (SWJ_CFG = 010: JTAG off, **SWD still on**; the ST-LINK keeps working).
   Pin config: GPIOA_CRH = 0x488424B4 (PA15 = 0x4 floating input), GPIOB_CRL = 0x44444444 (PB3/4/5 floating inputs),
   GPIOB_CRH = 0x22224444 (PB8 floating input; PB12–15 motor outputs).

## Setup for the car (from the above)
- **Mount the sensor about 3–6 mm above the floor**, level across all 5 sensors. That's lower than the 1 cm the build
  guide assumed. Check it over the real floor and track.
- Track: black electrical tape at least 15 mm wide (≥ the 15 mm sensor spacing, so the line is always under at least one sensor)
  on a white or light, matte surface. Glossy surfaces and sunlight reduce contrast.
- "Calibrating" this board = **choosing the height**: lower it until every channel reads white (0) over the floor,
  then check each one reads black (1) over the tape. If one channel still won't see white, that sensor sits higher
  (shim that end) or is weaker. Glossy black tape can look white to IR: matte tape works best.
- Software side: all five reading 1 = no floor seen (lifted, or off the track). Line mode should treat that as "line lost", not "all black".

## Still unknown (check on the board)
- Status LED behaviour: on over white or over black?
- Supply current (needs a multimeter).
