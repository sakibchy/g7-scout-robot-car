# G7 Scout: progress tracker

The car's major connections and features, and where each one stands. Update this whenever something moves.
Wiring that has been tested (and how): [`../hardware/wiring-tested.md`](../hardware/wiring-tested.md).
Pin plan: [`../hardware/pinmap.md`](../hardware/pinmap.md).

✅ done · 🟡 partly done · ⏳ waiting on parts · ⬜ not started

## Major connections

| # | Connection | What it does | Status | Next step |
|---|---|---|---|---|
| 1 | ST-LINK → STM32 (SWD) | flashing and live debugging | ✅ 2026-12-14 | — |
| 2 | T-SIMCam ↔ STM32 (UART: IO45→A10, IO46→A9, GND) | phone/camera ↔ car brain, both directions | ✅ 2026-12-15 | **solder the T-SIMCam header** (IO45, IO46, GND): contact drops without it |
| 3 | STM32 → L298N → motors | driving | 🟡 IN1–IN4 (B12–B15) tested | find the ENA/ENB input pins, wire A0/A1 (PWM), confirm wheel directions on the battery |
| 4 | Battery (2S 18650) → BMS → switch → L298N + buck 5 V | powers the car | ⏳ in the RoboticsBD cart (1,734 BDT), **not ordered** | check out the order; charge cells to 4.2 V; set buck to 5.0 V |
| 5 | Buck 5 V → T-SIMCam (USB-C lead) | T-SIMCam on battery | ⏳ lead in the cart | — |
| 6 | STM32 ↔ OLED (I2C, B6/B7) | screen on the car | ⬜ | test: needs the OLED size/pins |
| 7 | STM32 ↔ 4×4 keypad | mode select on the car | ⬜ | after the OLED |
| 8 | STM32 ↔ HC-SR04 + servo (A11/A8, A6) | obstacle avoidance, radar sweep | 🟡 HC-SR04 ✅ 2026-12-15 (TIM1 input capture, ±1 cm) | servo next (needs 5 V) for the radar sweep |
| 9 | STM32 ↔ 5-channel line sensor (A15, B3, B4, B5, B8) | Line mode | ✅ 2026-12-15: all 5 channels, polarity right, single-channel tape detection | rigid mount ~3 mm above the floor (it rocks otherwise); then Line mode code |
| 10 | Battery → A4 (20k/10k divider) | battery level on the phone | ⬜ | needs the battery |

**Critical path:** 3 + 4 + 5 (power and motors), all waiting on the RoboticsBD order.

## Modes and features

| Feature | Status | Notes |
|---|---|---|
| T-SIMCam firmware (camera, WiFi, phone page, colour tracker, OTA) | ✅ | flash over WiFi: `pio run -e ota -t upload --upload-port 192.168.0.200` |
| Manual mode (phone joystick drives) | ✅ firmware 2026-12-15 | tested to the motor outputs; real driving needs #2 soldered + #3/#4 |
| Safety stops: E-STOP, phone closed, link lost (200 ms) | ✅ all three tested 2026-12-15 | |
| Obstacle rule in Manual (front ultrasonic) | ✅ 2026-12-15 | under 20 cm forward blocked, 20–50 cm slowed; reverse/turning allowed; telemetry flag bit0 |
| Idle mode + laptop motor pulses (`stm32/tools/motor.sh`) | ✅ | |
| Mode menu (keypad + OLED) | ⬜ | needs #6, #7 |
| Obstacle mode | ⬜ | needs #8 |
| Line mode | ⬜ | needs #9 |
| Follow-me mode (green band) | ⬜ | tracker on the T-SIMCam already works; STM32 control loop not written |
| Radar view on the phone | 🟡 | phone page ready; needs #8 |
| Battery level on the phone | 🟡 | phone page ready; needs #10 |

## Open items
- Solder the T-SIMCam header (IO45, IO46, GND).
- Check out the RoboticsBD order. Soldering iron: does the group have one? The BMS needs soldering too.
- Buy locally: zip ties, a neon green band.
- Multi-phone control fix (the last phone to send wins, so one phone's heartbeat clears another's E-STOP): deferred.

## Log
- **2026-12-14:** STM32 identified (F103C6), blink and clock verified. L298N bench test; STM32 drives IN1–IN4. 9 V battery too weak → power parts put in the cart.
- **2026-12-15:** UART link working on IO45/IO46. Manual mode written; all three safety stops tested. `wiring-tested.md` written. Link probe: 20.0 / 10.0 frames/s with 0 errors while contact held (`hardware/probes/uart-link-2026-12-15.md`). HC-SR04 working on A11/A8 (needs 5 V: on 3.3 V Echo sticks high). Obstacle rule in Manual tested. Line sensor wired and probed: outputs push-pull 5 V, white = 0, very short range (`hardware/probes/line-sensor-2026-12-15.md`).
