# Tested wiring: what has actually worked

This is the record of connections that have been **tested on our hardware**. Use it when rewiring the car.
[`pinmap.md`](pinmap.md) is the plan for every pin; this file only holds what worked, how we checked it,
and what went wrong on the way.

Pin names as printed on the boards: the Blue Pill says **A9**, **B12** and so on (= PA9, PB12), and **G** for GND.
The T-SIMCam's 6-pin header says **IO45**, **IO46** and so on.

---

## 1. ST-LINK V2 → Blue Pill (programming and debugging): tested 2026-12-14

| ST-LINK pin | Blue Pill pin (4-pin SWD header at the short end) |
|---|---|
| SWDIO | DIO |
| SWCLK | DCLK (sometimes printed CLK) |
| GND | GND |
| 3.3V | 3.3 |

- **BOOT0 = 0** (both yellow jumpers on 0) for normal running.
- How it was tested: `pio run -t upload` in `stm32/` flashes the board, and OpenOCD reads chip ID 0x412 (STM32F103C6).
- **On the car (battery power): don't connect the ST-LINK's 3.3V pin.** Connect only SWDIO, SWCLK and GND,
  so the ST-LINK and the buck don't both try to power the board.
- If it stops connecting: check the SWD wires and the header soldering. Or set BOOT0 = 1, press RESET, flash,
  then set BOOT0 back to 0.

---

## 2. Blue Pill ↔ T-SIMCam UART link: tested 2026-12-15

| T-SIMCam (6-pin header) | Wire | Blue Pill | STM32 function |
|---|---|---|---|
| **IO45** | T-SIMCam TX → | **A10** | USART1 RX |
| **IO46** | ← STM32 TX | **A9** | USART1 TX |
| **GND** | — | **G** | ground |
| 3V3, IO21, IO3 | **nothing** | | |

The rule: **TX goes to RX.** IO45 is the T-SIMCam's transmit pin, so it goes to A10 (the STM32's receive pin).

**Result:** both directions clean at 115200 baud, as long as the header pins made contact.
- T-SIMCam → STM32: 20 frames per second, 0 CRC, framing or overrun errors.
- STM32 → T-SIMCam: 10 frames per second, 1,300+ good frames.
- Phone joystick, E-STOP and mode buttons all arrived live at the STM32.

**Gotchas we hit (in order):**
1. **The P1 header (GPIO43/44) is a small JST socket**, so jumpers don't fit. We switched the firmware to
   IO45/IO46, the Mini PCIe modem UART. Our Mini PCIe slot is empty, so those pins are free.
   Set in `tsimcam/src/config.h` (`LINK_TX_PIN 45`, `LINK_RX_PIN 46`).
   **If a modem card is ever fitted, this link has to move.**
2. **Missing GND** → nothing in either direction. Both boards need a GND wire between them, even when both are
   powered over USB.
3. **TX/RX crossed the wrong way** (IO45 on A9) → nothing in either direction. Diagnosed by sampling the pins over
   the ST-LINK: the data showed up on A9. Fixed by swapping the two wires at the Blue Pill end.
4. **The T-SIMCam header pins are not soldered** (as of 2026-12-15). Contact comes and goes: the STM32 then
   counts framing errors (A10 floats), and the T-SIMCam stops receiving. Pressing or tilting the header fixes it
   for a while. **Solder IO45, IO46 and GND before the car drives.**
5. **IO45 is an ESP32-S3 strapping pin** (it selects the flash voltage at boot). It may only connect to the
   STM32's **RX** pin, which is an input. Never connect it to anything that drives it high while the board
   powers up. For the same reason, the STM32 firmware leaves A10 as a floating input, with no pull-up.

**Check the link at any time** (needs the ST-LINK):
```
stm32/tools/link.sh        # one reading
stm32/tools/link.sh -w     # keep watching
```
Healthy looks like: frames going up, `crc errors 0`, and `last frame` under 200 ms.
On the T-SIMCam, `http://192.168.0.200/status` → `"stm":{"v":1,...,"ok":<rising>}`.

**Protocol:** [`../docs/protocol.md`](../docs/protocol.md).
**Code:** `stm32/src/link.c` (STM32) and `tsimcam/src/link.cpp` (ESP32).

---

## 3. Blue Pill → L298N direction pins: tested 2026-12-14

| Blue Pill | L298N | Motor |
|---|---|---|
| **B12** | IN1 | left (OUT1/OUT2) |
| **B13** | IN2 | left |
| **B14** | IN3 | right (OUT3/OUT4) |
| **B15** | IN4 | right |
| **G** | GND (the screw terminal shared with the battery −) | common ground |

- How it was tested: the pins were driven from `stm32/tools/motor.sh`, then the pin levels were read back over the
  ST-LINK. Input and output matched every time, so there were no shorts or swapped wires.
- With the **9 V PP3**, the right motor spun under STM32 control. The left motor only hummed: the 9 V battery
  is too weak, not a wiring fault. **Retest both motors on 2S 18650.**
- **Not done yet:** A0 → ENA and A1 → ENB (PWM speed). For now ENA/ENB are bridged to 5 V with jumper wires, so the
  motors run at full speed. Before wiring A0/A1, find which of each header's 2 pins is the **input** and
  which is **5 V**:
  1. Take the bridge off.
  2. Set that motor's IN pin high (`motor.sh 0 1000` for the right motor).
  3. Touch a jumper from the L298N's +5V terminal to each ENB pin in turn.
  4. The pin that makes the motor spin is the input.
  
  **Never connect A0/A1 to the 5 V pin:** PA0/PA1 are not 5 V tolerant.
- **Motor direction not confirmed.** One wheel ran backwards once. Fix it by swapping that motor's two wires
  at OUT1/OUT2 or OUT3/OUT4.

## 4. L298N power and jumpers: tested 2026-12-14

| Connection | Setting |
|---|---|
| Battery + | **+12V** screw terminal (the motor supply input; any voltage from 7 to 12 V is fine) |
| Battery − | **GND** screw terminal |
| **5V-EN** jumper (2 pins next to the power terminals) | **ON, always.** It powers the L298N's own logic (the red LED lights) |
| +5V screw terminal | **nothing.** Never connect a battery here (9 V was touched to it once; the chip survived) |
| ENA, ENB | bridged with female-female jumpers for full speed (until A0/A1 PWM is wired) |
| Left motor | OUT1 + OUT2 |
| Right motor | OUT3 + OUT4 |

- The jumper cap belongs on **5V-EN**, not ENA. With the cap moved to ENA, the LED stays off and nothing works.
- ENA controls OUT1/OUT2 (IN1/IN2); ENB controls OUT3/OUT4 (IN3/IN4). A motor only spins if **its own** enable is high.

---

## 5. HC-SR04 ultrasonic (front): tested 2026-12-15

| HC-SR04 (front, left to right: VCC, Trig, Echo, GND) | Connect to |
|---|---|
| **VCC** | **5 V**: the ST-LINK's 5V pin on the bench, the buck's 5 V rail on the car |
| **Trig** | **A11** (3.3 V is enough to trigger it) |
| **Echo** | **A8** (5 V pulse: A8 is 5 V tolerant. **Never** use A0–A7, B0 or B1) |
| **GND** | **G** |

- Result: 205 cm read steady to ±1 cm, about 16 readings/s, 0 timeouts. Read it with `stm32/tools/sonar.sh` (`-w` to watch).
  It also goes to the phone in the telemetry (distance byte).
- **Gotcha:** on 3.3 V (or a loose VCC wire) the sensor locks up with **Echo stuck high**: one 52 ms "reading", then only
  timeouts. Fix: VCC on 5 V, then power-cycle the sensor.
- Replugging the 5 V wire on the bench can dip the ST-LINK supply and reset the STM32 (counters start from 0). Harmless.

## 6. Bench power (until the battery arrives)

| Board | Powered from |
|---|---|
| Blue Pill | the ST-LINK's 3.3V pin (laptop USB) |
| T-SIMCam | USB-C from the laptop or the power bank (use the **USB-C to USB-C** cable; the USB-B one is charge-only) |
| L298N + motors | 9 V PP3 for wiring checks only: too weak to drive both motors |

Planned battery wiring (2S 18650 → BMS → switch → splitters → L298N and buck 5.0 V):
[`../docs/build-guide.md`](../docs/build-guide.md). Add each part to this file once it has been tested.

---

## Before rewiring: checklist
- [ ] IO45 → A10, IO46 → A9, GND → G (TX to RX), and the T-SIMCam header **soldered**
- [ ] B12–B15 → IN1–IN4, and the Blue Pill G → the L298N GND
- [ ] 5V-EN jumper on; nothing on the L298N +5V terminal
- [ ] All grounds common: battery −, L298N, buck, Blue Pill, T-SIMCam
- [ ] On battery: ST-LINK 3.3V **unplugged**
- [ ] `stm32/tools/link.sh` shows frames rising with 0 errors
- [ ] HC-SR04 VCC on **5 V**, Echo → A8, Trig → A11; `stm32/tools/sonar.sh` shows a steady distance
