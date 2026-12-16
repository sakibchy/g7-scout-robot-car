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
| 0 | Buy the missing parts | Done (zip ties still to buy locally) |
| 1 | Assemble the chassis | Partly done |
| 2 | Power wiring | Done, without the BMS |
| 3 | Motor test without the STM32 | Done |
| 4 | STM32 bring-up | Done (flashes over WiFi since 2026-12-17) |
| 5 | Driving from the STM32 | Partly done: test the software speed control |
| 6 | Link to the T-SIMCam | Done |
| 7 | Sensors and modes | Partly done |
| 8 | Follow-me | Written and simulated, not tried with a band |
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
9. **The cells have no built-in protection, and right now there is no BMS either** (it gave no output, so it is out of the
   circuit). Switch off after every use, never leave the car on unattended, charge the cells out of the holder, and recharge
   at about 7.0 V total. A fuse (about 3 A) in the battery's + lead is a good stand-in until the BMS works.
10. **Switch off before changing any wiring.**


## Power wiring

Battery: 2 x Doublepow 18650 2500 mAh in a 2S holder. 7.4 V normally, 8.4 V when full.
Use the red/black power wire for every battery and motor run. Jumper wires are too thin.

**As wired now (2026-12-16), without the BMS:**

```
Holder + (red) ──► rocker switch ──► splitter 1 ──► L298N +12V
                                                └─► buck IN+
Holder − (black) ──────────────────► splitter 2 ──► L298N GND
                                                └─► buck IN−
```

The switch goes in the + line only: both its pins are on the + side. Chaining through the L298N's screw terminals
(battery into +12V/GND, a second wire from each to the buck) works as well as the splitters.

The planned BMS wiring is below, for when it works. At the BMS the output colours are swapped (P+ blue, P− red),
see [wiring-tested.md](../hardware/wiring-tested.md) section 8.

### Battery to BMS (planned)

| From | To |
|---|---|
| holder negative end (B-) | BMS B- |
| holder middle junction (between the two cells) | BMS BM |
| holder positive end (B+) | BMS B+ |

### BMS to the main power lines (planned)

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

The Blue Pill's 3.3 V pin feeds the OLED.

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

**Done.** The RoboticsBD power order (**1,734 BDT**, see [bom.md](../hardware/bom.md)) arrived 2026-12-16.

- [x] 2 x Doublepow 18650 2500 mAh cells and a 2S holder
- [x] 2S 20 A BMS (soldered, but gave no output: not in use)
- [x] USB-C power lead (red/black wires) for the T-SIMCam
- [x] 3 red/black power wire pairs, the pan-tilt bracket (servo and front ultrasonic), 1-inch foam tape
- [x] Soldering iron (T-SIMCam header, BMS)
- [x] 18650 charger (RBD-3073, received 2026-12-12)
- [ ] From a local shop: zip ties. No band needed: Follow mode tracks a red key fob (2026-12-17)
- [ ] Optional: 100 nF capacitors for the motors (out of stock at RoboticsBD), a 3 A fuse, and a multimeter if the group has none


## Phase 1: Assemble the chassis

- [ ] Fit the motors, wheels and caster.
- [ ] Solder wires to the motor tabs if they are bare. Optional: a 100 nF capacitor across each motor's tabs.
- [ ] Plan where everything goes: battery low and central, L298N near the motors, camera at the front facing forward.
- [ ] Line sensor underneath at the front, **3 to 6 mm** above the floor and level.
      Its range is very short (measured 2026-12-15, see the [line sensor report](../hardware/probes/line-sensor-2026-12-15.md)).


## Phase 2: Power (nothing else connected)

**Done** (2026-12-16), without the BMS.

- [x] Charge both cells. Each should read about 4.2 V when full (the pair read 8.36 V).
- [x] Wire the battery, switch, splitters, buck input and L298N as described above.
- [x] Switch on with **nothing** on the buck output. Use its display button to show the output voltage,
      then turn the brass screw until it reads **5.0 V**. It came set to 8.08 V; set to 5.00 V.
      If the display stays dark, check the buck's IN wires are gripped (they weren't, the first time).
- [ ] Switch off, add the 1000 µF capacitors (stripe = negative), switch on, and check it still reads 5.0 V.
- [x] Only now connect the 5 V rail to the breadboard.


## Phase 3: Motor test without the STM32

**Done** (2026-12-14 on a 9 V battery, 2026-12-16 on the 2S battery).

- [x] Motors on the L298N: left on OUT1/OUT2, right on OUT3/OUT4.
      Battery positive on **+12V**, negative on GND, 5V-EN jumper **on** (the red LED lights).
- [x] ENA and ENB bridged to 5 V with female-female jumpers. We have only one jumper cap, and it stays on 5V-EN.
- [x] The right motor spins through the L298N.
- [x] Both motors spin on the 18650 battery, forward and reverse (2026-12-16). The left one first failed: loose wires.
- [ ] Later, for 1 kHz hardware PWM: find which pin of each ENA/ENB header is the input (the other pin is 5 V).
      Take the bridge off, set that side's IN pin high, then touch a jumper from the L298N's +5V terminal to each pin in turn.
      The pin that makes the motor spin is the input. Details: [wiring-tested.md](../hardware/wiring-tested.md), section 3.


## Phase 4: STM32 bring-up

**Done** (2026-12-14).

- [x] ST-LINK connected (SWDIO, SWCLK, GND, 3.3V). The chip is an **STM32F103C6**: 32 KB flash, no TIM4 or USART3.
- [x] Tools set up: PlatformIO and STM32Cube HAL, in `stm32/`.
- [x] LED blink at 72 MHz from the crystal, flashed with `pio run -t upload`.
- [x] **Flashing over WiFi** through the T-SIMCam (2026-12-17): `pio run && python3 tools/stm32_flash.py` in `stm32/`.
      The car must be in Idle. See [stm32/README.md](../stm32/README.md).


## Phase 5: Driving from the STM32

**Partly done.**

- [x] IN1 to IN4 on PB12 to PB15, with a common ground (2026-12-14). Pin levels checked over the ST-LINK.
- [x] Motor code: speed by PWM at 1 kHz on PA0/PA1, direction on PB12 to PB15 (`stm32/src/motor.c`).
- [x] Test pulses from the laptop over the ST-LINK: `stm32/tools/motor.sh LEFT RIGHT [MS]`
      (speeds from -1000 to 1000, at most 3 seconds).
- [x] Speed control without PA0/PA1: `SOFT_PWM` in `motor.c` pulses IN1 to IN4 at 100 Hz (10% steps) while ENA/ENB
      stay bridged (2026-12-17, flashed, **not tested on the wheels yet**). The page's Speed slider (20 to 100%) uses it.
- [ ] Later: wire the ENA/ENB input pins to PA0/PA1, with the bridges removed, and set `SOFT_PWM 0`.
      Never connect PA0 or PA1 to the 5 V pin.
- [x] On the battery: each wheel spins forward for a positive speed. Both were reversed; fixed with `LEFT_DIR`/`RIGHT_DIR` in `motor.c`.
- [ ] Speed sweep, wheels lifted: find the lowest speed at which the wheels still turn (TT motors: often 30 to 40%).
- [x] Forward, reverse, spin both ways and stop, over WiFi (2026-12-16, full speed).


## Phase 6: Link to the T-SIMCam

**Done** (2026-12-15, header soldered 2026-12-16).

- [x] Wiring on the T-SIMCam's 6-pin header: **IO45 to A10, IO46 to A9, GND to G.**
  - The first plan used the P1 header (GPIO43/44), but it is a small JST socket.
    The firmware moved to IO45/IO46 (the modem's serial pins; our modem slot is empty).
  - Crossing the data wires the wrong way, or leaving out GND, gives silence in both directions.
- [x] The STM32 reads the T-SIMCam's messages and sends its status back (`stm32/src/link.c`). The phone page shows the STM32's mode.
- [x] Measured: 20 messages per second in, 10 out, no errors ([report](../hardware/probes/uart-link-2026-12-15.md)).
      Check it any time with `stm32/tools/link.sh`.
- [x] **Manual mode:** the phone's joystick sets the wheel speeds, with a 200 ms speed-up ramp and a small dead zone.
- [x] Safety stops tested: E-STOP, phone page closed, and link lost (no valid message for 200 ms).
- [x] **T-SIMCam header soldered** (2026-12-16): 0 errors in 60 s.
- [x] T-SIMCam powered from the 5 V rail through the USB-C lead (2026-12-16).
- [x] **Milestone: drive the car over WiFi** (2026-12-16, on its own battery, wheels lifted, full speed only).
      Forward, back, spin both ways and E-STOP all worked, driven from the laptop with `tsimcam/tools/drive.py`.


## Phase 7: Sensors and modes, one at a time

**Partly done.** Pins are in [pinmap.md](../hardware/pinmap.md); if this list disagrees, the pin map wins.

- [x] Front ultrasonic (Trig PA11, Echo PA8): distance measured and sent to the phone (2026-12-15).
- [x] Obstacle rule in Manual mode: no forward driving under 20 cm, slower from 50 cm, reverse still allowed (2026-12-15).
      Since 2026-12-17 it is opt-in (*Brake assist* on the page); by default Manual only warns: on-video banner, beeps, buzz.
- [x] Line sensor (PA15, PB3, PB4, PB5, PB8) wired and tested (2026-12-15).
- [ ] Line following mode.
- [ ] Servo (PA6) sweeping the front ultrasonic, for the **radar view**. Show it on the OLED (I2C on PB6/PB7) in Idle.
- [ ] Extra ultrasonic sensors (see "Decisions still open").
- [ ] IR sensor (PB9) as a close-range backup stop.
- [ ] **Obstacle mode** (mode 4): written and simulated 2026-12-17 (`stm32/src/obstacle.c`), not tried on the car.
      Cruise at 70%, slow from 60 cm; under 30 cm brake, back up if under 15 cm, spin until clear (over 60 cm), turn a
      little extra, cruise again. Alternates turn direction, keeps it in corners. Gives up and stops after 4 s of spinning.
      Stops if the ultrasonic stops answering. Needs the front HC-SR04 refitted.
- [ ] Battery voltage (PA4, through a 20k/10k divider) on the OLED. Warn at 7.0 V, stop the motors at 6.6 V.
- [ ] Guard mode: hold the servo at 90 degrees while the T-SIMCam's guard mode is on.


## Phase 8: Follow-me

- [x] Tune the colour: set to a red key fob from a camera photo (hue 172 to 18, sat 150+, bright 90+), 2026-12-17.
- [x] Steer from the band's position and set speed from its size (`stm32/src/follow.c`, simulated in `stm32/sim/`, 2026-12-17).
- [x] Stop when the band is lost (after a short search), an obstacle is under 35 cm, or the phone sends E-STOP.
- [ ] Set the follow distance: stand where the car should stop, band in view, press *Set follow distance* (Tracking card).
- [ ] Try it with the wheels lifted (wheels follow the fob's moves), then on the floor at low speed.
- [ ] Find the lowest speed the wheels still turn; `FWD_MIN` and `SPIN_SPEED` in `follow.c` (380, 420) assume about 35%.


## Phase 9: Finish

- [ ] Move from the breadboard to perfboard, or secure everything with zip ties and tape.
- [ ] Rehearse the demo: every mode, the safety stop, and switching modes from the phone.
- [ ] Report: photos, wiring diagram, pin map, and how each course topic is used (GPIO, timers and PWM, interrupts, I2C, UART).


## Layout on the chassis

- **Caster at the front, drive wheels at the back.** The line sensor then sits well ahead of the wheels, which gives smoother line following.
- **Lower deck:** battery holder low over the rear wheels; L298N near the motors; buck converter with its display facing up;
  power switch at the edge; line sensor underneath at the front, 3 to 6 mm above the floor.
- **Upper deck,** on 30 to 40 mm M3 standoffs: the breadboard with the Blue Pill (keep the ST-LINK reachable);
  the OLED where you can see it; servo and ultrasonic at the front edge; IR sensor at the front;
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
  The corners share Trig on PB1, with Echo on PB11 and PB10.
- **Alternative:** the front one on the servo, plus one fixed at the rear.
  They share Trig on PA11, with the rear Echo on PB11.

**HC-05 Bluetooth (optional):** backup control or a debug console on USART2 (PA2/PA3).
USART2 is free now that the keypad is dropped, so it no longer conflicts with the corner-ultrasonic layout.

**Keypad:** dropped 2026-12-16 (too cumbersome). Modes are chosen from the phone page only.

**Multi-phone control:** fixed 2026-12-15. One driver at a time, and E-STOP stays latched until someone presses Release.

**Batteries:** decided 2026-12-14. 2 x Doublepow 2500 mAh with a 2S holder. The BMS is soldered but gave no output
(2026-12-16), so the car runs without it for now. Open: find why, or fit a fuse instead.
