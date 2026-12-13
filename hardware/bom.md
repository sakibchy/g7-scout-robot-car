# Bill of materials

## Have

| Part | Model | Notes |
|---|---|---|
| Microcontroller | STM32 Blue Pill board with an **STM32F103C6** (ARM Cortex-M3, 32 KB flash, 10 KB RAM) | identified with the ST-LINK 2026-12-14 (chip ID 0x412). Not the usual C8: no TIM4/USART3. Full probe: `stm32-blue-pill.md` |
| Programmer | ST-LINK V2 | |
| Camera board | LilyGO T-SIMCam V1.3 (ESP32-S3) | firmware running. OV2640 broke 2026-12-10; now fitted with a **GC2145** (2026-12-13), working: see `tsimcam-gc2145.md`. Power input is **USB-C only** (no 5 V pin). Full probe: `tsimcam-board.md` |
| Bluetooth | HC-05 (assumed) | optional backup control; see build guide "Decisions still open" |
| Spare board | ESP32-CAM (RoboticsBD RBD-1407, 1,140) | sold "with OV2640" but shipped a GC2145 (now on the T-SIMCam). No programmer included |
| Motor driver | L298N module | dual H-bridge. Drops ~2 V, so 2S Li-ion (7.4 V) gives the motors ~5–6 V. Logic inputs accept 3.3 V |
| Display | OLED (size/driver?) | most are SSD1306 I2C |
| Keypad | 4x4 matrix | |
| Distance sensor | Ultrasonic HC-SR04 **×3** | 5 V echo → needs a 5 V-tolerant STM32 pin. Layout still open: see build guide |
| Servo | (SG90?) | |
| IR sensor | (model?) | |

### Received 2026-12-12 (RoboticsBD order PPYSGEQAS, 2,312 BDT)

| Ref | Part | Qty | Use |
|---|---|---|---|
| RBD-0259 | 2WD robot platform chassis | 1 | 2 TT gear motors + wheels + caster. If it comes with a 4×AA box, don't use it: AA cells sag too low for the 5 V buck |
| RBD-1207 | Line following sensor, 5-channel array | 1 | line-follow mode |
| RBD-1524 | LM2596 buck converter with digital voltage display | 1 | 5 V rail. Its display stands in for a multimeter when setting 5.0 V |
| RBD-4225 | 1000 µF 25 V electrolytic capacitor | 3 | across the L298N supply, the 5 V rail near the servo/T-SIMCam, and the buck output |
| RBD-0243 | 10 kΩ resistor, pack of 10 | 1 | battery-voltage divider (20k/10k from 3 of them) |
| RBD-1714 | KCD11 mini rocker switch | 1 | main power switch |
| RBD-4074 | F12 lever wire connector, 1-in 2-out | 2 | splitting battery + and − |
| RBD-0133 | Breadboard, 830 points | 1 | prototyping; 5 V/3.3 V/GND rails |
| RBD-1116 | Male pin headers | 2 | |
| RBD-2640 / 2641 / 2105 | Jumper wires M-F (40), F-F (20), M-M (40) | | |
| RBD-1153 | Breadboard jumper wire set | 1 | |
| RBD-3073 | Universal 18650 charger | 1 | |

## Still to buy

### Must have
| Part | Pick | Qty | Price (BDT) | Notes |
|---|---|---|---|---|
| Batteries | 2× 18650 Li-ion, genuine (Samsung/LG/Sony/Panasonic) | 2 | | skip if the group already has two matched cells. Avoid "9900 mAh" fakes |
| Battery holder | 2S (2-cell series) 18650 holder | 1 | | the rocker switch goes in its + lead |
| T-SIMCam power lead | USB-A-to-USB-C cable to cut open, **or** a USB-C male breakout board | 1 | | feeds 5 V from the buck into the T-SIMCam's USB-C (it has no 5 V pin) |
| Coloured band | bright neon green/orange fabric band | 1–2 | any shop | the follow-me target. The tracker is set to green by default |

### Nice to have
| Part | Why |
|---|---|
| 100 nF ceramic capacitors (×4) | across each motor's terminals, to cut electrical noise that can reset boards |
| 22 AWG wire | battery and motor power runs (jumper wires are thin for motor current) |
| Perfboard ~7×9 cm | permanent version once the breadboard layout works (breadboards come loose on a moving car) |
| SG90 ultrasonic mount bracket | holds the sensor on the servo for the radar sweep |
| Standoffs/screws, zip ties, double-sided tape | mounting |
| Multimeter (if the group has none) | debugging power. The buck's display covers setting 5 V |
| Camera: OV2640 24-pin FPC, 67° (RBD-1976, 480) | optional now (GC2145 works). Hardware JPEG, HD video. Or ask RoboticsBD to swap the GC2145 shipped in RBD-1407 |
