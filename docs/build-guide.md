# Build guide

The order to build the car in. First written 2026-12-13; last updated 2026-12-15.

Related files:
- Overall status: [progress.md](progress.md)
- Parts: [bom.md](../hardware/bom.md)
- Pins: [pinmap.md](../hardware/pinmap.md)
- What has been tested, and how: [wiring-tested.md](../hardware/wiring-tested.md)

**The main rule:** add one thing at a time, and test it before adding the next.
When something breaks, you then know it was the last thing you added.


## Phases at a glance

| Phase | What | Status |
|---|---|---|
| 0 | Buy the missing parts | Waiting: in the cart, not ordered |
| 1 | Assemble the chassis | Not started |
| 2 | Power wiring | Waiting for parts |
| 3 | Motor test without the STM32 | Partly done |
| 4 | STM32 bring-up | Done |
| 5 | Driving from the STM32 | Partly done |
| 6 | Link to the T-SIMCam | Mostly done: solder the header |
| 7 | Sensors and modes | Partly done |
| 8 | Follow-me | Not started |
| 9 | Finish and demo | Not started |


## Safety rules (read first)

1. **Set the buck converter to 5.0 V before connecting anything to its output.**
   Out of the box it can output close to the battery voltage (8 V), which destroys the STM32, T-SIMCam, servo and sensors.
2. **Never short or reverse a lithium cell.** It can get hot enough to burn. Check positive and negative twice before switching on.
3. **Join all the grounds:** battery negative, L298N, buck converter, STM32, T-SIMCam and every sensor.
   The UART link does not work without a shared ground (we hit this on 2026-12-15).
4. **On battery, don't connect the ST-LINK's 3.3V wire.** Connect only SWDIO, SWCLK and GND, or two 3.3 V supplies fight.
5. **Don't plug the T-SIMCam into the computer while it runs from the car's 5 V rail.**
   Two 5 V sources feed into each other. Flash it over WiFi instead.
6. **No 5 V signals into PA0 to PA7, PB0 or PB1.** Those pins are not 5 V tolerant. The pin map already avoids this.
7. **Never put a battery on the L298N's +5V terminal.** The battery goes on +12V, and the 5V-EN jumper stays on.
8. **T-SIMCam IO45 only goes to the STM32's PA10.** IO45 is a boot strapping pin.
   Anything that drives it high at power-up can stop the T-SIMCam from booting.
9. **The cells have no built-in protection.** Always run them through the BMS, and don't leave the car switched on.
   The BMS cuts off at about 2.5 V per cell, but that is the last line of defence.
10. **Switch off before changing any wiring.**


## Power wiring

Battery: 2 x Doublepow 18650 2500 mAh in a 2S holder. 7.4 V normally, 8.4 V when full.
Use the red/black power wire for every battery and motor run. Jumper wires are too thin.

### Battery to BMS

| From | To |
|---|---|
| holder negative end (B-) | BMS B- |
| holder middle junction (between the two cells) | BMS BM |
| holder positive end (B+) | BMS B+ |

### BMS to the main power lines

| From | To |
|---|---|
| BMS P+ | rocker switch, then an F12 splitter. Its two outputs go to the L298N +12V and the buck converter IN+ |
| BMS P- | the second F12 splitter. Its two outputs go to the L298N GND and the buck converter IN- |

Put a 1000 µF capacitor across the L298N's +12V and GND (stripe = negative).

### 5 V rail (buck converter output, set to 5.0 V)

The buck output goes to the breadboard's 5 V rail, with a 1000 µF capacitor across 5 V and ground.

| The 5 V rail feeds | How |
|---|---|
| Blue Pill | its "5V" pin |
| T-SIMCam | the USB-C power lead (red = 5 V, black = ground) |
| Servo, ultrasonic, line sensor, IR sensor | their VCC pins |

The Blue Pill's 3.3 V pin feeds the OLED. The keypad needs no power.

**Ground rail:** buck output negative, Blue Pill G, T-SIMCam GND, L298N GND and every sensor, all joined.

### Signals between the boards (tested 2026-12-15)

| T-SIMCam | Blue Pill |
|---|---|
| IO45 | A10 |
| IO46 | A9 |
| GND | G |

### L298N jumpers

The 5V-EN jumper stays on. The +5V terminal stays empty.


## Phase 0: Buy the missing parts

Everything below is in the RoboticsBD cart (**1,734 BDT**, see [bom.md](../hardware/bom.md)), **not ordered yet**.

- [ ] 2 x Doublepow 18650 2500 mAh cells and a 2S holder
- [ ] 2S 20 A BMS. It needs soldering, including the BM wire to the holder's middle junction
- [ ] USB-C power lead (red/black wires) for the T-SIMCam
- [ ] 3 red/black power wire pairs, the pan-tilt bracket (servo and front ultrasonic), 1-inch foam tape
- [ ] From a local shop: zip ties and a bright green fabric band (the tracker is set to green)
- [ ] Access to a soldering iron (for the BMS and the T-SIMCam header)
- [ ] Optional: 100 nF capacitors for the motors (out of stock at RoboticsBD), and a multimeter if the group has none
- [x] 18650 charger (RBD-3073, received 2026-12-12)


## Phase 1: Assemble the chassis

- [ ] Fit the motors, wheels and caster.
- [ ] Solder wires to the motor tabs if they are bare. Optional: a 100 nF capacitor across each motor's tabs.
- [ ] Plan where everything goes: battery low and central, L298N near the motors, camera at the front facing forward.
- [ ] Line sensor underneath at the front, **3 to 6 mm** above the floor and level.
      Its range is very short (measured 2026-12-15, see the [line sensor report](../hardware/probes/line-sensor-2026-12-15.md)).


## Phase 2: Power (nothing else connected)

- [ ] Charge both cells. Each should read about 4.2 V when full.
- [ ] Wire the battery, BMS, switch, splitters, buck input and L298N as described above.
- [ ] Switch on with **nothing** on the buck output. Use its display button to show the output voltage,
      then turn the brass screw until it reads **5.0 V**.
- [ ] Switch off, add the 1000 µF capacitors (stripe = negative), switch on, and check it still reads 5.0 V.
- [ ] Only now connect the 5 V rail to the breadboard.


## Phase 3: Motor test without the STM32

**Partly done** (2026-12-14, on a 9 V battery).

- [x] Motors on the L298N: left on OUT1/OUT2, right on OUT3/OUT4.
      Battery positive on **+12V**, negative on GND, 5V-EN jumper **on** (the red LED lights).
- [x] ENA and ENB bridged to 5 V with female-female jumpers. We have only one jumper cap, and it stays on 5V-EN.
- [x] The right motor spins through the L298N.
- [ ] The left motor only hummed: the 9 V battery is too weak. Retest both motors on the 18650 battery.
- [ ] Find which pin of each ENA/ENB header is the input (the other pin is 5 V).
      Take the bridge off, set that side's IN pin high, then touch a jumper from the L298N's +5V terminal to each pin in turn.
      The pin that makes the motor spin is the input. Details: [wiring-tested.md](../hardware/wiring-tested.md), section 3.


## Phase 4: STM32 bring-up

**Done** (2026-12-14).

- [x] ST-LINK connected (SWDIO, SWCLK, GND, 3.3V). The chip is an **STM32F103C6**: 32 KB flash, no TIM4 or USART3.
- [x] Tools set up: PlatformIO and STM32Cube HAL, in `stm32/`.
- [x] LED blink at 72 MHz from the crystal, flashed with `pio run -t upload`.


## Phase 5: Driving from the STM32

**Partly done.**

- [x] IN1 to IN4 on PB12 to PB15, with a common ground (2026-12-14). Pin levels checked over the ST-LINK.
- [x] Motor code: speed by PWM at 1 kHz on PA0/PA1, direction on PB12 to PB15 (`stm32/src/motor.c`).
- [x] Test pulses from the laptop over the ST-LINK: `stm32/tools/motor.sh LEFT RIGHT [MS]`
      (speeds from -1000 to 1000, at most 3 seconds).
- [ ] Wire the ENA/ENB input pins to PA0/PA1, with the bridges removed. Never connect PA0 or PA1 to the 5 V pin.
- [ ] On the battery: check each wheel spins forward for a positive speed. If not, swap that motor's wires.
- [ ] Try forward, reverse, turn, spin and stop. Find the lowest speed at which the wheels still turn (TT motors: often 30 to 40%).


## Phase 6: Link to the T-SIMCam

**Mostly done** (2026-12-15).

- [x] Wiring on the T-SIMCam's 6-pin header: **IO45 to A10, IO46 to A9, GND to G.**
  - The first plan used the P1 header (GPIO43/44), but it is a small JST socket.
    The firmware moved to IO45/IO46 (the modem's serial pins; our modem slot is empty).
  - Crossing the data wires the wrong way, or leaving out GND, gives silence in both directions.
- [x] The STM32 reads the T-SIMCam's messages and sends its status back (`stm32/src/link.c`). The phone page shows the STM32's mode.
- [x] Measured: 20 messages per second in, 10 out, no errors ([report](../hardware/probes/uart-link-2026-12-15.md)).
      Check it any time with `stm32/tools/link.sh`.
- [x] **Manual mode:** the phone's joystick sets the wheel speeds, with a 200 ms speed-up ramp and a small dead zone.
- [x] Safety stops tested: E-STOP, phone page closed, and link lost (no valid message for 200 ms).
- [ ] **Solder the T-SIMCam header** (IO45, IO46, GND). Unsoldered, the contact drops and the car stops with "link lost".
- [ ] Power the T-SIMCam from the 5 V rail through the USB-C lead (needs Phase 2).
- [ ] **Milestone: drive the car from the phone** (needs the battery and Phase 5).


## Phase 7: Sensors and modes, one at a time

**Partly done.** Pins are in [pinmap.md](../hardware/pinmap.md); if this list disagrees, the pin map wins.

- [x] Front ultrasonic (Trig PA11, Echo PA8): distance measured and sent to the phone (2026-12-15).
- [x] Obstacle rule in Manual mode: no forward driving under 20 cm, slower from 50 cm, reverse still allowed (2026-12-15).
- [x] Line sensor (PA15, PB3, PB4, PB5, PB8) wired and tested (2026-12-15).
- [ ] Line following mode.
- [ ] Servo (PA6) sweeping the front ultrasonic, for the **radar view**. Show it on the OLED (I2C on PB6/PB7) in Idle.
- [ ] Extra ultrasonic sensors (see "Decisions still open").
- [ ] IR sensor (PB9) as a close-range backup stop.
- [ ] Obstacle avoidance mode.
- [ ] Keypad (rows PA2, PA3, PA12, PB10; columns PA5, PA7, PB0, PB1) for choosing the mode.
- [ ] Battery voltage (PA4, through a 20k/10k divider) on the OLED. Warn at 7.0 V, stop the motors at 6.6 V.
- [ ] Guard mode: hold the servo at 90 degrees while the T-SIMCam's guard mode is on.


## Phase 8: Follow-me

- [ ] Tune the colour with the real band on the phone page ("Show mask", then Save).
- [ ] Steer from the band's position and set speed from its size. Start with simple proportional control.
- [ ] Stop when the band is lost, an obstacle is close, or the phone sends E-STOP.


## Phase 9: Finish

- [ ] Move from the breadboard to perfboard, or secure everything with zip ties and tape.
- [ ] Rehearse the demo: every mode, the safety stop, and switching modes from the keypad and the phone.
- [ ] Report: photos, wiring diagram, pin map, and how each course topic is used (GPIO, timers and PWM, interrupts, I2C, UART).


## Layout on the chassis

- **Caster at the front, drive wheels at the back.** The line sensor then sits well ahead of the wheels, which gives smoother line following.
- **Lower deck:** battery holder low over the rear wheels; L298N near the motors; buck converter with its display facing up;
  power switch at the edge; line sensor underneath at the front, 3 to 6 mm above the floor.
- **Upper deck,** on 30 to 40 mm M3 standoffs: the breadboard with the Blue Pill (keep the ST-LINK reachable);
  the OLED and keypad where you can reach them; servo and ultrasonic at the front edge; IR sensor at the front;
  the T-SIMCam on a 10 to 15 cm mast, tilted slightly up.
- Mount the T-SIMCam on foam tape: it picks up less motor noise in the microphone.
- Twist each motor's wire pair, and keep them away from the T-SIMCam.
- Jumper wires shake loose: bundle them with zip ties and a dab of hot glue, or move to perfboard once it works.


## Power budget

These are estimates, not measured yet.

| Load | Typical | Peak |
|---|---|---|
| T-SIMCam (camera, WiFi, video) | about 350 mA at 5 V | about 600 mA (WiFi bursts) |
| SG90 servo | about 100 mA | 500 to 700 mA |
| Line sensor, Blue Pill, OLED, ultrasonics, IR | about 200 mA | |
| **5 V rail in total** | **about 0.6 A** | **about 1.5 A** (fine for the LM2596) |
| 2 TT motors through the L298N, on the floor | 0.4 to 0.8 A from the battery | more if stalled |

**Run time** with the 2 Doublepow 2500 mAh cells (about 16 Wh usable):
- about 1.5 to 2 hours of continuous driving
- about 2.5 hours in a demo with pauses
- about 4 hours parked

Fake "9900 mAh" cells may last only 30 to 60 minutes.
The motors slow down as the battery drains (the L298N loses about 2 V), so tune line following at mid charge.


## Decisions still open

**Ultrasonic layout** (we have 3 HC-SR04 sensors).
- **Recommended:** the front one on the servo (straight ahead when driving, sweeping for the radar),
  plus two fixed at the front corners, angled 45 degrees.
  The corners share Trig on PB1, with Echo on PB11 and PB10. The keypad becomes 3x3 (keys 1 to 9).
- **Alternative:** the front one on the servo, plus one fixed at the rear.
  They share Trig on PA11, with the rear Echo on PB11. The keypad stays 4x4.

**HC-05 Bluetooth (optional):** backup control or a debug console on USART2 (PA2/PA3).
It needs the keypad rows moved, so it conflicts with the corner-ultrasonic layout.

**Multi-phone control:** right now the last page to send wins, so a second open page can cancel another's E-STOP.
Planned fix: an E-STOP that stays latched, and one driver at a time.
Until then, keep **only one** control page open while the car can move.

**Batteries:** decided 2026-12-14. 2 x Doublepow 2500 mAh with a 2S holder and a BMS (in the cart).
