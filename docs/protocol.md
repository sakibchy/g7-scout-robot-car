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
| 5 | target_x | where the coloured target ("band"; now a red key fob) is: -100 (far left) to +100 (far right), 0 if none |
| 6 | target_size | how big the band looks, **scaled so that 64 = the follow distance** set on the page (*Set follow distance*). 0 if none. Bigger = closer. Raw size (in `/status`) is sqrt(blob pixels / 19200) x 255 |
| 7 | throttle | phone joystick, -100 (full reverse) to +100 (full forward). 0 when the phone is gone |
| 8 | steer | phone joystick, -100 (left) to +100 (right) |
| 9 | det_class | detected sign: 0 none, 1 STOP, 2 left, 3 right, 4 U-turn. **Always 0 for now** (no model yet, see [ideas.md](ideas.md)). **0xF0 = settings frame**, see below |
| 10 | det_x | where the sign is, -100 to +100, 0 if none |
| 11 | det_size | how big the sign looks, 0 to 255, 0 if none |
| 12 | crc | CRC-8 of bytes 2 to 11 |

### Flags (byte 3)

| Bit | Meaning when set |
|---|---|
| 0 | the coloured target is visible |
| 1 | the phone is connected (it sent a command in the last 500 ms) |
| 2 | E-STOP pressed on the phone |
| 3 | guard mode is on: keep the servo still, so the microphone can listen |
| 4 | brake assist off: in Manual mode, ignore the ultrasonic (the driver is in charge; the page warns instead). The page sets it unless *Brake assist* is ticked; the T-SIMCam sends it only while the driving page is connected. Obstacle mode always uses the sensor |
| 5 | sonar off: in Manual and Line mode the STM32 does not trigger the ultrasonic and ignores it (page: *Sonar on* unticked). Avoid and Follow always use it. Sent only while the driving page is connected |
| 6 | line assist on: in Manual mode, while driving forward without steering and the line is under the sensor, the line steers (page: *Line assist*). Sent only while the driving page is connected |

### Settings frames (det_class 0xF0)

Every 10th message (seq divisible by 10, so twice a second) carries a setting in bytes 9 to 11 instead of the detection:
byte 9 = `0xF0`, byte 10 = which setting, byte 11 = its value. The STM32 applies it and treats that message as "no sign".
Settings are saved on the T-SIMCam, so the STM32 gets them again within half a second of every restart. An STM32 with
older firmware just ignores them.

| Setting (byte 10) | Value (byte 11) |
|---|---|
| 1 straight trim | int8, -25 to 25 %. Positive slows the right wheel (for a car that pulls left), negative the left. Page: *Straight trim* slider. STM32: `motorSetTrim` in `motor.c`, applied in every mode |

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
the ROM loader takes the first edge it sees as the baud probe. Tested 2026-12-17: 7 to 8 KB flashed and verified in
4 to 8 s. About one byte per 4 to 6 KB the STM32 sends gets damaged on the wires, so the script retries a block, gets
the loader back in step, or starts over from the erase; 12 of 12 good since. The T-SIMCam's UART receive buffer is 4 KB.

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
| 8 | line | line sensor. Bit 0 is S1 (leftmost) up to bit 4 for S5. 1 means that sensor sees the line. Bit 5: the sensor is not connected (its pins float when the STM32 tries its pull-up and pull-down; Line mode stays stopped) |
| 9 | crc | CRC-8 of bytes 2 to 8 |

### Flags (byte 4)

The phone page shows these as alerts.

| Bit | Meaning when set |
|---|---|
| 0 | obstacle rule active (forward driving limited) |
| 1 | line lost (Line mode: turning to find it, or stopped) |
| 2 | battery low |
| 3 | Follow mode: band lost, turning to find it |
| 4 | Follow mode: band lost, stopped and waiting for it |
| 5 | Line mode: line lost, stopped, waiting to be put back on the line |
| 6 | Line mode: all five sensors black for over 0.4 s (car lifted, or sensor mounted too high): stopped |
| 7 | Manual mode: line assist is steering right now |
| 5, 6 in Avoid mode | why the last avoid started: 1 too close, 2 wedged (distance not changing), 3 no echo for too long |
| 7 in Avoid mode | backing off or turning right now |

Bits 5 to 7 mean different things in each mode (above). `stm32/tools/avoid_log.py` records the Avoid ones.

The phone page draws its radar view from the distance and servo angle together.


## Safety rules on the STM32

| Situation | What the STM32 does | Status |
|---|---|---|
| No valid message for 200 ms | stop the motors (camera board or wire disconnected) | Done |
| Manual mode, phone not connected | stop | Done |
| Manual mode, E-STOP pressed | stop | Done |
| Follow mode, band not seen | keep the last command 0.3 s, then turn toward where it was last seen for up to 3 s, then stop and wait. No turning if it vanished in the middle or very close | Done (simulated) |
| Follow and Obstacle modes, ultrasonic silent | stop | Done |
| Follow mode, anything under 35 cm ahead | no forward driving (turning still allowed) | Done (simulated) |
| Guard flag set, in Idle | hold the servo at 90 degrees instead of sweeping | Planned |


## Follow mode (STM32 side, `stm32/src/follow.c`)

Written 2026-12-17, simulated on the laptop (`stm32/sim/`), not yet tried with a real band.

- **Distance:** drive forward while the band looks smaller than 64 (the follow distance): speed 22 per size unit
  missing, between 380 and 700 (of 1000). Within 5 of 64, or bigger: stand still. **Never reverses.**
- **Steering while driving:** the outer wheel goes 3 x target_x faster (up to 450). The inner wheel keeps the forward
  speed, so it never drops into the range where a TT motor stalls (that made the car pivot and weave in the simulation).
  Over |x| 50 the forward speed fades out: turn first, then drive.
- **Steering while standing:** offsets under 18 are ignored, 18 to 45 are corrected in pulses (70 ms on every 200 ms,
  because the camera image is about 100 ms behind), over 45 it spins continuously.
- **Ultrasonic:** no forward driving with anything under 35 cm in front.
- **Band lost:** see the safety table above.
