# ESP32 ↔ STM32 UART protocol

115200 8N1. Implemented on the ESP32 side in `tsimcam/src/link.cpp`; the STM32 side is `stm32/src/link.c` (watch it live with `stm32/tools/link.sh -w`).

CRC-8: polynomial 0x07, init 0x00, computed over the bytes **between** the two sync bytes and the CRC.

## ESP32 → STM32, 13 bytes, every 50 ms

| Byte | Field | Meaning |
|---|---|---|
| 0–1 | `AA 55` | sync |
| 2 | seq | increments every frame |
| 3 | flags | bit0 target valid · bit1 app alive (a /cmd arrived in the last 500 ms) · bit2 app E-STOP · bit3 guard armed: keep the servo still (no radar sweep) so the mic hears the room |
| 4 | mode_req | 0 none, 1 Idle, 2 Manual, 3 Line, 4 Obstacle, 5 Follow |
| 5 | target_x | int8, −100 (left) … +100 (right); 0 if no target |
| 6 | target_size | uint8, 0…255; grows as the person gets closer |
| 7 | throttle | int8, −100…100 (app drive pad, 0 when app not alive) |
| 8 | steer | int8, −100…100 |
| 9 | det_class | ML detection: 0 none, 1 STOP, 2 left, 3 right, 4 U-turn. **Reserved: always 0 until a model exists** (docs/ideas.md) |
| 10 | det_x | int8, −100 … +100, where the detected sign is; 0 if none |
| 11 | det_size | uint8, 0…255, grows as the sign gets closer; 0 if none |
| 12 | crc8 | over bytes 2–11 |

The ESP keeps sending `mode_req` for up to 1 s, or until the STM32 telemetry reports that mode. After that it sends 0, so keypad mode changes on the STM32 aren't overridden.

**STM32 safety rules (suggested):**
- No valid frame for 200 ms → stop the motors. This is the "app/camera disconnected" stop.
- In Manual, `app alive = 0` or `E-STOP = 1` → stop.
- In Follow, `target valid = 0` for more than about 0.5 s → stop and wait.
- Guard (bit3) only matters in Idle: park the servo at 90° instead of sweeping.

## STM32 → ESP32, 10 bytes, ~10 Hz (optional but shown in the app)

| Byte | Field |
|---|---|
| 0–1 | `AA 56` |
| 2 | seq |
| 3 | current mode (same numbers) |
| 4 | flags: bit0 obstacle stop active · bit1 line lost · bit2 battery low (the phone page shows these as alerts) |
| 5 | ultrasonic distance cm (255 = none) |
| 6 | battery, 0.1 V units (e.g. 74 = 7.4 V) |
| 7 | servo angle of that ultrasonic reading, degrees: 0 right · 90 straight ahead · 180 left; 255 = not sweeping (the page's sonar view plots distance at this angle) |
| 8 | line sensor: bit0 = S1 (leftmost) … bit4 = S5; 1 = that sensor sees the line |
| 9 | crc8 over bytes 2–8 |

## Follow-me control idea (on the STM32)

```
steer    = Kp_s * target_x                       // turn toward the band
throttle = Kp_d * (SIZE_SETPOINT - target_size)  // move closer until it looks "this big"
throttle = clamp(throttle, 0, MAX)               // never reverse toward the person; also stop if ultrasonic < 30 cm
```
