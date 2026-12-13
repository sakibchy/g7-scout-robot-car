# Bill of materials

## Have

| Part | Model | Notes |
|---|---|---|
| Microcontroller | STM32 Blue Pill (STM32F103C8T6?) | check chip with `st-info --probe` |
| Programmer | ST-LINK V2 | |
| Camera board | LilyGO T-SIMCam V1.3 (ESP32-S3) | firmware running. OV2640 broke 2026-12-10; now fitted with a **GC2145** (2026-12-13), working: see `tsimcam-gc2145.md` |
| Spare board | ESP32-CAM (RoboticsBD RBD-1407, 1,140) | sold "with OV2640" but shipped a GC2145 (now on the T-SIMCam). No programmer included |
| Display | OLED (size/driver?) | |
| Keypad | 4x4 matrix | |
| Distance sensor | Ultrasonic (HC-SR04?) | 5 V echo → needs a 5 V-tolerant STM32 pin |
| Servo | (SG90?) | |
| IR sensor | (model?) | |
| Chassis | motors + wheels (2WD/4WD?) | decides the motor driver |

## Buy

### Must have
| Part | Pick | Qty | Where seen | Price (BDT) | Notes |
|---|---|---|---|---|---|
| Camera | OV2640 24-pin FPC, 67° (RBD-1976) | 2 | RoboticsBD | 480 ea | Optional now (GC2145 works). Better video (16 fps + HD) and colour. Ask RoboticsBD to swap the GC2145 from RBD-1407. Check ribbon length vs the old one (short ~21 mm vs ~75 mm) |
| Motor driver | TB6612FNG module | 1 | | | 2WD TT motors. For 4WD (2 motors per channel), get 2× TB6612 or an L298N |
| Line sensor | 5-channel IR array (TCRT5000) | 1 | | | digital outputs are simplest |
| Batteries | 2× 18650 Li-ion, genuine (Samsung/LG/Sony) | 2 | | | avoid "9900 mAh" fakes |
| Battery holder | 2S 18650 holder **with switch** | 1 | | | |
| Charger | 18650 charger (or 2S BMS + charging board) | 1 | | | needed to recharge the cells |
| 5 V regulator | buck converter, ≥3 A (LM2596 or XL4015) | 1 | | | set to 5.0 V with a multimeter **before** connecting boards |
| Capacitors | 470–1000 µF/16 V electrolytic + 100 nF ceramic | 3–5 each | | | near T-SIMCam, motor driver, STM32 |
| Resistors | assorted kit (1k, 2k, 10k, 20k) | 1 kit | | | battery-voltage divider for ADC; echo divider if needed |
| Perfboard | ~7×9 cm | 2 | | | |
| Headers | male + female pin headers | 2 strips each | | | so boards plug in and out |
| Wires | jumper wires (M-M, M-F, F-F) + 22 AWG silicone wire for power | 1 pack each | | | |
| Screw terminals | 2-pin | 4–6 | | | battery and motor connections |
| Coloured band | bright neon green/orange fabric band | 1–2 | any shop | | the follow-me target |

### Nice to have
| Part | Why |
|---|---|
| SG90 ultrasonic mount bracket | holds the sensor on the servo for the radar sweep |
| Standoffs/screws, zip ties, double-sided tape | mounting |
| Multimeter (if the group has none) | setting the buck converter, debugging power |
| OV5640 fixed-focus ~120° (Daraz ~975–1,617, or RoboticsBD ESP32-CAM bundle 2,790) | better colour and low light for follow-me |
