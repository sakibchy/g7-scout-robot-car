# UART protocol between the T-SIMCam and the STM32

| Setting | Value |
|---|---|
| Speed | 115200 baud, 8 data bits, no parity, 1 stop bit |
| Wires | T-SIMCam IO45 to STM32 PA10, IO46 to PA9, GND to GND |
| T-SIMCam code | `tsimcam/src/link.cpp` |
| STM32 code | `stm32/src/link.c` |
| Live view | `stm32/tools/link.sh -w` |

Every message starts with two sync bytes and ends with a CRC-8 check byte.
A message with a wrong CRC is thrown away.

**CRC-8:** polynomial 0x07, starting value 0x00, computed over every byte after the two sync bytes and before the CRC.

If you change this protocol, change this file and both firmwares in the same commit.


## T-SIMCam to STM32

13 bytes, every 50 ms (20 times a second).

| Byte | Name | Meaning |
|---|---|---|
| 0, 1 | sync | always `AA 55` |
| 2 | seq | counts up by one each message |
| 3 | flags | see the next table |
| 4 | mode_req | mode the phone asked for: 0 none, 1 Idle, 2 Manual, 3 Line, 4 Obstacle, 5 Follow |
| 5 | target_x | where the coloured band is: -100 (far left) to +100 (far right), 0 if none |
| 6 | target_size | how big the band looks, 0 to 255. It grows as the person comes closer |
| 7 | throttle | phone joystick, -100 (full reverse) to +100 (full forward). 0 when the phone is gone |
| 8 | steer | phone joystick, -100 (left) to +100 (right) |
| 9 | det_class | detected sign: 0 none, 1 STOP, 2 left, 3 right, 4 U-turn. **Always 0 for now** (no model yet, see [ideas.md](ideas.md)) |
| 10 | det_x | where the sign is, -100 to +100, 0 if none |
| 11 | det_size | how big the sign looks, 0 to 255, 0 if none |
| 12 | crc | CRC-8 of bytes 2 to 11 |

### Flags (byte 3)

| Bit | Meaning when set |
|---|---|
| 0 | the coloured band is visible |
| 1 | the phone is connected (it sent a command in the last 500 ms) |
| 2 | E-STOP pressed on the phone |
| 3 | guard mode is on: keep the servo still, so the microphone can listen |
| 4 | brake assist off: in Manual mode, ignore the ultrasonic (the driver is in charge; the page warns instead). The page sets it unless *Brake assist* is ticked; the T-SIMCam sends it only while the driving page is connected. Obstacle mode always uses the sensor |

### Mode requests

The T-SIMCam repeats a mode request for up to 1 second, or until the STM32 reports that mode.
After that it sends 0. This way a mode the STM32 changes by itself (a safety stop, for example) is not overridden.



### WiFi flashing of the STM32 (mode_req 0xB0)

`mode_req = 0xB0` is not a mode. Three frames in a row with it, while the STM32 is in **Idle**, make the STM32 stop the
motors, wait for the line to go quiet, write 0xB007 to backup register BKP_DR1 and reset itself. First thing after the
reset it sees the note, clears it and jumps into its built-in ROM serial loader (USART1 at 8E1). Jumping straight from the
running program did not work: the ROM mis-timed the 0x7F probe and locked to ~2,800 baud. The T-SIMCam sends it when the laptop connects to
TCP port **2323** with `B`, then passes bytes straight through. Laptop side: `stm32/tools/stm32_flash.py` (AN3155:
sync, get ID, erase, write, verify, Go). With `R` instead of `B` the T-SIMCam skips the request (recovery: BOOT0 = 1).
The T-SIMCam sends exactly 3 requests, then stays silent 300 ms and switches parity in place (no UART restart), because
the ROM loader takes the first edge it sees as the baud probe. Tested 2026-12-17: 7 KB flashed and verified in 3.2 to 3.8 s.

## STM32 to T-SIMCam

10 bytes, about every 100 ms (10 times a second). The phone page shows these values.

| Byte | Name | Meaning |
|---|---|---|
| 0, 1 | sync | always `AA 56` |
| 2 | seq | counts up by one each message |
| 3 | mode | current mode (same numbers as mode_req) |
| 4 | flags | see the next table |
| 5 | distance | ultrasonic distance in cm. 255 means nothing in range (more than 254 cm) |
| 6 | battery | battery voltage in steps of 0.1 V. Example: 74 means 7.4 V |
| 7 | servo angle | direction of that distance reading: 0 right, 90 straight ahead, 180 left. 255 means not sweeping |
| 8 | line | line sensor. Bit 0 is S1 (leftmost) up to bit 4 for S5. 1 means that sensor sees the line |
| 9 | crc | CRC-8 of bytes 2 to 8 |

### Flags (byte 4)

The phone page shows these as alerts.

| Bit | Meaning when set |
|---|---|
| 0 | obstacle rule active (forward driving limited) |
| 1 | line lost |
| 2 | battery low |

The phone page draws its radar view from the distance and servo angle together.


## Safety rules on the STM32

| Situation | What the STM32 does | Status |
|---|---|---|
| No valid message for 200 ms | stop the motors (camera board or wire disconnected) | Done |
| Manual mode, phone not connected | stop | Done |
| Manual mode, E-STOP pressed | stop | Done |
| Follow mode, band not seen for about 0.5 s | stop and wait | Planned |
| Guard flag set, in Idle | hold the servo at 90 degrees instead of sweeping | Planned |


## Follow-me idea (STM32 side)

Steering turns toward the band. Speed depends on how big the band looks: drive closer until it looks the right size.

```
steer    = Kp_s * target_x                        turn toward the band
throttle = Kp_d * (SIZE_SETPOINT - target_size)   come closer until it looks this big
throttle = limit(throttle, 0, MAX)                 never reverse toward the person
                                                   and stop if the ultrasonic reads under 30 cm
```
