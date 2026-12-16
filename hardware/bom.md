# Parts list

## Summary

- **Have:** the boards, motor driver, chassis, sensors, display, buck converter, wiring parts and a charger.
- **Power parts:** the battery and power order from RoboticsBD (**1,734 BDT** including shipping) arrived 2026-12-16.
- **Buy locally:** zip ties and a coloured band.
- **Spent so far:** **9,806 BDT** on the parts with known prices, about **12,542 BDT** with the estimates for the rest. See [Costs](#costs).


## Costs

All prices are in BDT (taka). Add a row here whenever something is bought.

| Item | Where | Date | Price (BDT) | Status |
|---|---|---|---|---|
| LilyGO T-SIMCam V1.3 (ESP32-S3 camera board) | | | 4,620 | have |
| ESP32-CAM, spare (RBD-1407); its GC2145 camera is now on the T-SIMCam | RoboticsBD | | 1,140 | have |
| Chassis, line sensor, buck converter and wiring parts (order PPYSGEQAS) | RoboticsBD | 2026-12-12 | 2,312 | have |
| Battery and power parts (1,679 + 55 shipping) | RoboticsBD | 2026-12-15 | 1,734 | have (arrived 2026-12-16) |
| **Total known** | | | **9,806** | |

### Estimated prices (looked up 2026-12-15)

We don't know what these cost when bought, so these are RoboticsBD's current list prices.
RoboticsBD's pages often show different prices for the same item. Replace an estimate with the real price if anyone remembers it.

| Item | RoboticsBD listing | Qty | Price (BDT) | Notes |
|---|---|---|---|---|
| STM32 Blue Pill, F103C6 | [RBD-3433](https://store.roboticsbd.com/development-boards/3433-stm32f103c6t6-type-c-imported-microcontroller-blue-pill-board-robotics-bangladesh.html) | 1 | 450 | C8 boards are 425 to 580 |
| ST-LINK V2 clone | [RBD-1102](https://store.roboticsbd.com/programmer/1102-st-link-v2-programmer-for-stm8-and-stm32-clone-local-chip-robotics-bangladesh.html) | 1 | 263 | another page for the same item says 685 |
| L298N module | [RBD-0376](https://store.roboticsbd.com/motor-driver/376-l298n-h-bridge-dual-motor-driver-stepper-motor-driver-robotics-bangladesh.html) | 1 | 195 | the "high quality" one, RBD-2389, is 420 |
| HC-SR04 ultrasonic | [RBD-0022](https://store.roboticsbd.com/sensors/22-ultrasonic-sonar-sensor-hc-sr04-robotics-bangladesh.html) | 3 | 375 | 125 each |
| 0.96 inch I2C OLED | [RBD-1328](https://store.roboticsbd.com/arduino-shield-module/1328-096-inch-i2c-oled-display-white-robotics-bangladesh.html) | 1 | 395 | the page also says 420 |
| 4x4 membrane keypad | [RBD-0986](https://store.roboticsbd.com/keypad-touch-human-interface/986-4x4-keypad-16-key-matrix-membrane-type-robotics-bangladesh.html) | 1 | 80 | |
| SG90 servo | [RBD-0020](https://store.roboticsbd.com/motor/20-mini-servo-sg90-robotics-bangladesh.html) | 1 | 149 | |
| HC-05 Bluetooth | [RBD-0905](https://store.roboticsbd.com/electronics-module/905-arduino-bluetooth-module-hc-05-robotics-bangladesh.html) | 1 | 349 | clone chip. The original CSR chip is 785 |
| OV2640 camera (the one that broke) | RBD-1976 | 1 | 480 | price checked 2026-12-14 |
| IR sensor | not found on RoboticsBD | 1 | | generic modules cost about 50 to 100 elsewhere |
| **Estimated subtotal** | | | **2,736** | |

**Whole project, including the estimates: about 12,542 BDT** (9,806 known + 2,736 estimated, not counting the IR sensor).

**Still to buy:** zip ties (about 30 to 50 BDT) and a coloured band.


## Parts we have

### Boards and modules

| Part | Model | Notes |
|---|---|---|
| Microcontroller | STM32 Blue Pill with an **STM32F103C6** | 32 KB flash, 10 KB RAM. Not the usual C8: no TIM4 or USART3. Details: [stm32-blue-pill.md](stm32-blue-pill.md) |
| Programmer | ST-LINK V2 | |
| Camera board | LilyGO T-SIMCam V1.3 (ESP32-S3), 4,620 BDT | firmware running. Power is **USB-C only**. Details: [tsimcam-board.md](tsimcam-board.md) |
| Camera | GC2145, fitted 2026-12-13 | the original OV2640 broke. Details: [tsimcam-gc2145.md](tsimcam-gc2145.md) |
| Spare board | ESP32-CAM (RoboticsBD RBD-1407, 1,140 BDT) | sold "with OV2640" but came with the GC2145 now on the T-SIMCam. No programmer included |
| Motor driver | L298N module | two motor channels. Loses about 2 V, so a 2S battery (7.4 V) gives the motors about 5 to 6 V. Works with 3.3 V logic |
| Bluetooth | HC-05 (probably) | optional backup control; see "Decisions still open" in the build guide |

### Sensors, display and input

| Part | Model | Notes |
|---|---|---|
| Ultrasonic sensor | HC-SR04, **3 of them** | one tested 2026-12-15. Needs 5 V. Layout still open: see the build guide |
| Line sensor | 5-channel array, RBD-1207 | tested 2026-12-15. Very short range: mount about 3 mm above the floor. Details: [probes/line-sensor-2026-12-15.md](probes/line-sensor-2026-12-15.md) |
| Display | OLED (size and driver not checked yet) | most are SSD1306 over I2C |
| Keypad | 4x4 matrix | not used: dropped 2026-12-16 (too cumbersome) |
| Servo | probably SG90 | |
| IR sensor | model not checked yet | |

### From the RoboticsBD order of 2026-12-12 (order PPYSGEQAS, 2,312 BDT)

| Code | Part | Qty | Use |
|---|---|---|---|
| RBD-0259 | 2WD robot chassis | 1 | 2 TT gear motors, wheels and a caster. If it came with a 4xAA box, don't use it: AA cells drop too low for the 5 V converter |
| RBD-1207 | Line following sensor, 5 channels | 1 | Line mode |
| RBD-1524 | LM2596 buck converter with voltage display | 1 | makes the 5 V rail. Its display replaces a multimeter when setting 5.0 V |
| RBD-4225 | 1000 µF 25 V capacitor | 3 | one across the L298N supply, one near the servo and T-SIMCam, one at the buck output |
| RBD-0243 | 10 kΩ resistors, pack of 10 | 1 | battery voltage divider (20k and 10k from 3 resistors) |
| RBD-1714 | KCD11 mini rocker switch | 1 | main power switch |
| RBD-4074 | F12 lever wire connector, 1 in, 2 out | 2 | splitting battery positive and negative |
| RBD-0133 | Breadboard, 830 points | 1 | prototyping, with 5 V, 3.3 V and ground rails |
| RBD-1116 | Male pin headers | 2 | |
| RBD-2640, 2641, 2105 | Jumper wires: male-female (40), female-female (20), male-male (40) | | |
| RBD-1153 | Breadboard jumper wire set | 1 | |
| RBD-3073 | Universal 18650 charger | 1 | charges the battery cells |


## Parts to buy

### Power order from RoboticsBD (arrived 2026-12-16)

Cart total: 1,679 BDT plus 55 shipping = **1,734 BDT** (checked 2026-12-14).

| Part | Item | Qty | Price (BDT) |
|---|---|---|---|
| Battery cells | [RBD-2254 Doublepow 18650 2500 mAh](https://store.roboticsbd.com/battery-charger/2254-18650-doublepow-37v-2500mah-li-ion-battery-button-top-robotics-bangladesh.html) | 2 | 580 each |
| Battery holder | [RBD-1605 2S 18650 holder](https://store.roboticsbd.com/battery-charger/1605-battery-holder-2s-for-18650-battery-robotics-bangladesh.html) | 1 | 50 |
| Battery protection | [RBD-1536 2S 20A BMS](https://store.roboticsbd.com/battery-charger/1536-2s-20a-74v-84v-18650-lithium-battery-protection-boardbms-board-standard-robotics-bangladesh.html) | 1 | 125 |
| T-SIMCam power lead | [RBD-4284 USB-C plug with red/black wires](https://store.roboticsbd.com/power-module-adapter/4284-usb-type-c-male-power-connector-cable-with-open-wire-leads-2-pin-usb-c-pd-trigger-free-power-cable-robotics-bangladesh.html) | 1 | 95 |
| Power wire | [RBD-0904 red/black cable pair](https://store.roboticsbd.com/cables-wire/904-solderable-cable-red-and-black-pair-robotics-bangladesh.html) | 3 | 15 each |
| Servo bracket | [RBD-0921 pan-tilt bracket for SG90](https://store.roboticsbd.com/robotics-parts/921-2-axis-pan-tilt-brackets-for-camerasensors-for-servo-sg90s-mg90s-robotics-bangladesh.html) | 1 | 119 (on sale, normally 480) |
| Mounting tape | [RBD-3080 double-sided foam tape, 1 inch](https://store.roboticsbd.com/tools-accessories/3080-foam-tape-double-sided-1-inches-robotics-bangladesh.html) | 1 | 85 |

**Notes on each part:**
- **Battery cells:** the 9 V battery used for testing can't turn both motors, so this blocks driving.
  Only 2 were in stock. Other cells were out of stock that day (Sunford 3000 mAh RBD-3246, 2200 mAh RBD-2635).
  RBD-1776 is now a 1000 mAh cell: skip it. Avoid generic or recycled cells, and the Wasing "2000 mAh" (its own page says 960 to 1500 mAh).
- **Battery holder:** the rocker switch goes in its positive lead. If the group already has a 3-cell holder,
  that works too, with 3 cells and the motor speed limited to about 55% in `motor.c`.
- **Battery protection (BMS):** the cells have no protection of their own. The BMS cuts off at about 2.5 V per cell
  (if the car is left on) and on a short circuit. It needs a wire to the holder's middle junction. **Needs soldering.**
- **T-SIMCam power lead:** red to the 5 V rail, black to ground. Needed because the T-SIMCam has no 5 V pin.
- **Power wire:** for the battery, switch, splitter, L298N and buck runs. Jumper wires are too thin for motor current.
- **Servo bracket:** holds the front ultrasonic sensor on the servo, for the radar sweep (only the pan axis is used).
- **Mounting tape:** nearly permanent, so place things carefully before pressing. Under the T-SIMCam it also soaks up motor vibration.

### Buy locally

| Part | Qty | Price | Why |
|---|---|---|---|
| Zip ties | 1 pack | about 30 to 50 BDT | hold jumper wires so they don't shake loose. RoboticsBD has none |
| Coloured band, bright neon green or orange | 1 or 2 | any shop | the follow-me target. The tracker is set to green by default |

### Nice to have

| Part | Why |
|---|---|
| Female DC jack to screw terminal | test the motors from a 12 V wall adapter (a router's, for example) without cutting its cable |
| 100 nF capacitors, 4 | across each motor's terminals, to cut electrical noise that can reset boards. RBD-1878 and RBD-2024 were out of stock 2026-12-14 |
| Perfboard, about 7 x 9 cm | a permanent version once the breadboard layout works. Breadboards come loose on a moving car |
| Multimeter: [UNI-T UT33B+ (RBD-0910)](https://store.roboticsbd.com/110-digital-multimeters-roboticsbd), 1,249 BDT | cheapest in stock on 2026-12-14 (Victor VC830L sold out). Skip it if the group has one |
| M3 x 30 standoffs (RBD-1231, 45 BDT each) | only if a second deck is needed |
| OV2640 camera, 24-pin, 67 degree (RBD-1976, 480 BDT) | optional: the GC2145 works. It would add hardware JPEG and HD video. Or ask RoboticsBD to swap the GC2145 they shipped in RBD-1407 |
