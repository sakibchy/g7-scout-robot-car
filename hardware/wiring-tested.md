# Tested wiring

Every connection that has been **tested on our hardware**: how it is wired, how we checked it, and what went wrong on the way.
Use this file when rewiring the car. The plan for every pin, including untested ones, is in [pinmap.md](pinmap.md).

**Pin names** are written as printed on the boards:
- Blue Pill: **A9**, **B12** and so on (the same as PA9, PB12), and **G** for ground.
- T-SIMCam 6-pin header: **IO45**, **IO46** and so on.


## Contents

| # | Connection | Tested |
|---|---|---|
| 1 | ST-LINK to Blue Pill | 2026-12-14 |
| 2 | Blue Pill and T-SIMCam (UART link) | 2026-12-15 |
| 3 | Blue Pill to L298N direction pins | 2026-12-14 |
| 4 | L298N power and jumpers | 2026-12-14 |
| 5 | Ultrasonic sensor (HC-SR04) | 2026-12-15, on the car 2026-12-17 |
| 6 | Line sensor (5 channels) | 2026-12-15 |
| 7 | Bench power, until the battery arrives | |
| 8 | Battery BMS (2S, RBD-1536) | soldered 2026-12-16, **not in use**: nothing powered up through it |
| 9 | Battery power, without the BMS | 2026-12-16 |

A checklist to run before rewiring is at the end.


## 1. ST-LINK to Blue Pill

Used for flashing and debugging. The Blue Pill's 4-pin SWD header is at its short end.

| ST-LINK pin | Blue Pill pin |
|---|---|
| SWDIO | DIO |
| SWCLK | DCLK (sometimes printed CLK) |
| GND | GND |
| 3.3V | 3.3 |

- **BOOT0 jumper:** on 0 (both yellow jumpers on 0) for normal running.
- **How it was checked:** `pio run -t upload` in `stm32/` flashes the board, and OpenOCD reads chip ID 0x412 (STM32F103C6).
- **On battery power, leave the 3.3V wire off.** Connect only SWDIO, SWCLK and GND, so the ST-LINK and the buck
  converter don't both try to power the board.
- **If it stops connecting: first unplug the ST-LINK from USB and plug it back in.** On 2026-12-17 it stopped answering
  (`init mode failed`, errors changing between DP_FAULT, DP_ERROR and IDCODE_ERROR on every try) and nothing else helped:
  not swapping wires, fresh jumpers, slow clock, BOOT0, holding RESET, or taking the Blue Pill off the car.
  Replugging the ST-LINK fixed it at once. While it was stuck, its 3.3V pin did not power the board either.
- Otherwise check the wires and the header's solder joints, or set BOOT0 to 1, press RESET, flash, then set BOOT0 back to 0.
- **Bench flashing with the Blue Pill on its own USB** works: USB for power, ST-LINK with SWDIO, SWCLK and GND only.
- **No ST-LINK needed any more** (2026-12-17): from `stm32/`, `pio run && python3 tools/stm32_flash.py` flashes over WiFi
  through the T-SIMCam. The car must be in Idle and the UART link working. Keep the ST-LINK as the backup.


## 2. Blue Pill and T-SIMCam (UART link)

| T-SIMCam (6-pin header) | Blue Pill | What it carries |
|---|---|---|
| **IO45** | **A10** | data from the T-SIMCam to the STM32 (STM32 USART1 RX) |
| **IO46** | **A9** | data from the STM32 to the T-SIMCam (STM32 USART1 TX) |
| **GND** | **G** | common ground |
| 3V3, IO21, IO3 | nothing | |

**The rule:** each board's transmit pin goes to the other's receive pin. IO45 is the T-SIMCam's transmit pin, so it goes to A10.

### Result

Both directions worked cleanly at 115200 baud, as long as the header pins made contact.
- T-SIMCam to STM32: 20 messages per second, with no errors of any kind.
- STM32 to T-SIMCam: 10 messages per second, over 1,300 good messages.
- The phone's joystick, E-STOP and mode buttons all reached the STM32 live.

### Problems we hit, in order

1. **The P1 header (GPIO43/44) is a small JST socket**, and jumpers don't fit.
   We switched the firmware to IO45/IO46, which are the Mini PCIe modem's serial pins. Our modem slot is empty, so they are free.
   The setting is in `tsimcam/src/config.h` (`LINK_TX_PIN 45`, `LINK_RX_PIN 46`).
   If a modem card is ever fitted, the link has to move.
2. **No ground wire:** nothing worked in either direction. Both boards need a GND wire between them,
   even when both are powered over USB. Hit again 2026-12-16 (T-SIMCam on a separate charger): it looks like a wiring fault,
   with a few messages getting through, about 2,000 errors per second and A10 low half the time. Check GND first.
3. **Data wires crossed the wrong way** (IO45 on A9): nothing worked in either direction.
   Found by sampling the pins over the ST-LINK: the data showed up on A9. Fixed by swapping the two wires at the Blue Pill end.
4. **Fixed 2026-12-16: header soldered**, 0 errors in 60 s. Before that (2026-12-15) contact came and went.
   When it goes, the STM32 counts framing errors and the T-SIMCam stops receiving.
   Pressing or tilting the header fixes it for a while. **Solder IO45, IO46 and GND before the car drives.**
5. **2026-12-17: IO45 → A10 wire half pulled out** while the ultrasonic was wired next to it (A8 and A11 sit either side
   of A9/A10). Frames stopped for 5 to 80 s at a time, 629 framing errors, and mode changes never arrived. Reseated: 0 errors.
   **After touching any wire near A8 to A11, check the link** (`stm32/tools/link.sh`).
6. **About one damaged byte per 4 to 6 KB** the Blue Pill sends in a long burst (measured 2026-12-17 through the ROM
   loader during WiFi flashing). Normal driving is not affected: the Blue Pill only sends 10-byte telemetry bursts, and
   it received exactly 13 bytes per frame. Probably noise from the A9 wire into A10, or a weak GND jumper. If it ever
   gets worse: shorter wires, the GND wire twisted with the two data wires, GND straight from the T-SIMCam to the Blue Pill's G.
7. **IO45 is a boot strapping pin** on the ESP32-S3: at power-up it selects the flash voltage.
   It may only connect to the STM32's receive pin (an input), never to anything that drives it high during power-up.
   For the same reason, the STM32 firmware leaves A10 as a floating input with no pull-up.

### Checking the link

Needs the ST-LINK:
```
stm32/tools/link.sh        one reading
stm32/tools/link.sh -w     keep watching
```
Healthy: the message count keeps going up, `crc errors 0`, and `last frame` under 200 ms.

On the T-SIMCam, open `http://192.168.0.200/status`. Healthy: `"stm":{"v":1, ...}` with `ok` going up.

Protocol: [docs/protocol.md](../docs/protocol.md). Code: `stm32/src/link.c` and `tsimcam/src/link.cpp`.


## 3. Blue Pill to L298N direction pins

| Blue Pill | L298N | Motor |
|---|---|---|
| **B12** | IN1 | left (OUT1/OUT2) |
| **B13** | IN2 | left |
| **B14** | IN3 | right (OUT3/OUT4) |
| **B15** | IN4 | right |
| **G** | GND screw terminal (shared with battery negative) | common ground |

### How it was checked

The pins were driven with `stm32/tools/motor.sh`, and their levels were read back over the ST-LINK.
They matched every time, so there are no shorts or swapped wires.

### Result

- On the 9 V PP3 battery, the right motor spun under STM32 control.
- The left motor only hummed. The 9 V battery is too weak; this is not a wiring fault.
- **2026-12-16, on the 2S 18650 battery (uncharged, no BMS yet):** both motors spin under STM32 control,
  forward and reverse, alone and together, in runs of 20 to 30 s. The left motor first did nothing: its wires were loose.
- Both wheels ran backwards for a positive speed. Fixed in software (`LEFT_DIR` / `RIGHT_DIR` = -1 in `stm32/src/motor.c`),
  not by swapping wires. Now positive = forward (towards the caster) for both. **If a motor is rewired, change its setting back.**

### Not done yet

**Speed pins (A0 to ENA, A1 to ENB).** For now ENA and ENB are bridged to 5 V with jumper wires, so the motors run at full speed.
Each ENA/ENB header has 2 pins: one is the input, the other is 5 V. Before wiring A0/A1, find the input:
1. Take the bridge off.
2. Set that motor's IN pin high (`motor.sh 0 1000` for the right motor).
3. Touch a jumper from the L298N's +5V terminal to each pin in turn.
4. The pin that makes the motor spin is the input.

**Never connect A0 or A1 to the 5 V pin.** PA0 and PA1 are not 5 V tolerant.



## 4. L298N power and jumpers

| Connection | Setting |
|---|---|
| Battery positive | **+12V** screw terminal (the motor supply; anything from 7 to 12 V is fine) |
| Battery negative | **GND** screw terminal |
| 5V-EN jumper (2 pins next to the power terminals) | **always on**. It powers the L298N's own logic, and the red LED lights |
| +5V screw terminal | **nothing**. Never connect a battery here |
| ENA, ENB | bridged with female-female jumpers for full speed, until A0/A1 are wired |
| Left motor | OUT1 and OUT2 (**final build: swapped**, see below) |
| Right motor | OUT3 and OUT4 (**final build: swapped**) |

- **Final build (2026-12-19):** the car turned the wrong way (right arrow turned it left), forward and back were right,
  so the motors are on each other's outputs. Fixed in software with `SWAP_SIDES 1` in `stm32/src/motor.c`: "left" now
  drives IN3/IN4 and "right" drives IN1/IN2. If the motor wires are ever swapped back, set it to 0.
  `motortest.py` still names the pins by the old layout (its "left" is now the physical right wheel).

- **Tested on the car 2026-12-17** (`stm32/tools/motortest.py`, wheels lifted): left forward = IN2, left back = IN1,
  right forward = IN4, right back = IN3, as the firmware expects. Both wheels start turning at 30 % speed (seen by eye).
- **The jumper cap belongs on 5V-EN, not ENA.** With the cap on ENA, the LED stays off and nothing works.
- **Each enable controls one motor:** ENA controls OUT1/OUT2 (through IN1/IN2), ENB controls OUT3/OUT4 (through IN3/IN4).
  A motor only spins if its own enable is high.
- A 9 V battery was once touched to the +5V terminal by mistake. The chip survived.


## 5. Ultrasonic sensor (HC-SR04)

Pins on the sensor's front, left to right: VCC, Trig, Echo, GND.

| HC-SR04 | Connect to | Notes |
|---|---|---|
| **VCC** | **5 V** | ST-LINK 5V pin on the bench; the buck converter's 5 V rail on the car |
| **Trig** | **A11** | 3.3 V is enough to trigger it |
| **Echo** | **A8** | sends a 5 V pulse. A8 is 5 V tolerant. **Never** use A0 to A7, B0 or B1 |
| **GND** | **G** | |

### Result

- Read a steady 205 cm, within about 1 cm, at about 16 readings per second with no timeouts.
- Followed a hand from 4 cm out to 2 m, and the readings reached the phone through the T-SIMCam.
- Read it with `stm32/tools/sonar.sh` (add `-w` to keep watching).

### Problems we hit

- **On 3.3 V, or with a loose VCC wire, the sensor locks up with Echo stuck high.**
  You see one 52 ms "reading" and then only timeouts. Fix: put VCC on 5 V, then unplug and replug the sensor's power.
- **Replugging the 5 V wire on the bench can reset the STM32**, because the ST-LINK's supply dips. The counters start again from 0. Harmless.
- **Fitted on the car 2026-12-17** (buck 5 V rail): 16.7 readings per second, 0 timeouts. Wiring it pulled the IO45 → A10
  link wire half out (A8 and A11 sit either side of A9/A10): check the link after touching those pins.
- **The IO45 → A10 wire came loose again** (2026-12-17, when the ST-LINK was unplugged). Symptom: the page shows the
  STM32 connected and its readings update, but mode buttons do nothing, because the Blue Pill still sends but no longer
  hears the T-SIMCam. Fix: reseat the wire. Hold the link wires down (zip tie or a dab of hot glue).
- **"0 cm" readings while the motors ran:** electrical noise on the echo wire. The firmware now ignores echoes under 2 cm.
- **It sees anything about 15 cm ahead** (wall, laptop, stand on the desk). In Manual that used to block forward driving;
  now Manual only warns.


## 6. Line sensor (5 channels)

| Sensor | Connect to |
|---|---|
| VCC | 5 V (shared with the ultrasonic sensor) |
| GND | G |
| OUT1 (leftmost) | A15 |
| OUT2 | B3 |
| OUT3 (middle) | B4 |
| OUT4 | B5 |
| OUT5 (rightmost) | B8 |

### Result

- All 5 channels work, and each detects black tape on its own.
- White reads 0, black reads 1.
- Read it with `stm32/tools/line.sh` (add `-w` to keep watching).

### Problems we hit

- **Too high, so everything reads black.** The range is very short: mount it about 3 mm above the floor.
- **Marker ink reads as white** to infrared. Use matte black electrical tape.
- **The tape must run across the sensor row**, front to back like a track, not along the row.
- **The board rocking** gives short all-black flashes. It needs a rigid mount.
- There are no adjustment knobs. Height is the only adjustment.

Full report: [probes/line-sensor-2026-12-15.md](probes/line-sensor-2026-12-15.md).


## 7. Bench power, until the battery arrives

| Board | Powered from |
|---|---|
| Blue Pill | the ST-LINK's 3.3V pin (from the laptop's USB) |
| T-SIMCam | USB-C from the laptop or the power bank. Use the USB-C to USB-C cable: the USB-B one is charge-only |
| Sensors | the ST-LINK's 5V pin |
| L298N and motors | 9 V PP3 for wiring checks only. It is too weak to drive both motors |

The planned battery wiring is in the [build guide](../docs/build-guide.md). Add each part to this file once it has been tested.


## 8. Battery BMS (2S, RBD-1536)

Soldered 2026-12-16. The pads are labelled by voltage, not B-/BM/B+.

| BMS pad | Wire colour | Goes to |
|---|---|---|
| **0V** (B-) | green | holder negative end |
| **4.2V** (BM) | orange | holder middle junction, between the two cells |
| **8.4V** (B+) | yellow | holder positive end |
| **P+** (big pad marked ⊕) | **blue** | rocker switch, then the + splitter |
| **P-** (other big pad) | **red** | the - splitter (ground) |

**Warning: the output colours are swapped. At the BMS, blue is + and red is −.** They can't be re-soldered, so:
- tape-label both wires **+** and **−**, at the BMS and at their far ends;
- after the F12 splitters use normal colours: red power wire for +, black for −;
- before connecting the L298N or the buck converter, measure P- to P+: it must read a **positive** 7.4 to 8.4 V.
  Neither board survives reversed polarity.

Still to check, with the cells in:

| Between | Expected | Measured |
|---|---|---|
| 0V and 4.2V | 3.7 to 4.2 V | |
| 4.2V and 8.4V | 3.7 to 4.2 V | |
| 0V and 8.4V | 7.4 to 8.4 V | |
| P- (red) and P+ (blue) | 7.4 to 8.4 V, positive | |

If 0V to 4.2V reads about 7 to 8 V or 0 V, BM is on the wrong point: take the cells out.
If P- to P+ reads 0 V, the BMS is asleep: touch 0V to P- briefly.


## 9. Battery power, without the BMS (2026-12-16)

The BMS gave no output (nothing powered up through it, even after switching), so it was taken out of the circuit for now.
The cells feed the switch directly:

```
Holder + (red) ──► rocker switch ──► splitter 1 ──► L298N +12V
                                                └─► buck IN+
Holder − (black) ──────────────────► splitter 2 ──► L298N GND
                                                └─► buck IN−
```

| Check | Result |
|---|---|
| Switch on | L298N LED on, buck display on |
| Buck IN | 8.36 V (cells charged) |
| Buck OUT | 5.00 V, set with the trimmer (it came set to 8.08 V) |

- **The switch goes only in the + line.** Both its pins are on the + side. Wiring one pin to each splitter shorts the battery.
- The buck display stayed dark the first time: its IN wires were not gripping in the splitter. Re-seated, it works.
  Its push button switches the display between IN and OUT.
- **No battery protection now.** Switch off after use, keep bare ends apart, charge the cells out of the holder.
- The wire from the switch to splitter 1 is black but carries +: labelled.


## Checklist before rewiring

- [ ] IO45 to A10, IO46 to A9, GND to G, and the T-SIMCam header **soldered**
- [ ] B12 to B15 to IN1 to IN4, and the Blue Pill's G to the L298N's GND
- [ ] 5V-EN jumper on; nothing on the L298N's +5V terminal
- [ ] All grounds joined: battery negative, L298N, buck converter, Blue Pill, T-SIMCam, sensors
- [ ] On battery: the ST-LINK's 3.3V wire **unplugged**
- [ ] Ultrasonic VCC on **5 V**, Echo to A8, Trig to A11
- [ ] Line sensor on 5 V, OUT1 to OUT5 on A15, B3, B4, B5, B8, mounted about 3 mm above the floor
- [ ] `stm32/tools/link.sh` shows messages going up with no errors
- [ ] `stm32/tools/sonar.sh` shows a steady distance
- [ ] `stm32/tools/line.sh` shows all white over the floor, and says "connected"
- [ ] Tape under the car's **left** side lights the **first** cell in `line.sh` (if the last one lights: `LINE_MIRROR 1` in `stm32/src/line.c`)
