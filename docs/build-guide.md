# Build guide

Step-by-step order for building the car, written 2026-12-13 after the RoboticsBD order arrived.
Parts: [`../hardware/bom.md`](../hardware/bom.md). Pins: [`../hardware/pinmap.md`](../hardware/pinmap.md).

**Rule:** add one thing at a time and test it before adding the next. When something breaks,
you then know it was the last thing you added.

## Safety rules (read first)

1. **Set the buck converter to 5.0 V before connecting anything to its output.** Out of the box it
   can output close to the battery voltage (8 V), which kills the STM32, T-SIMCam, servo and sensors.
2. **Never short a Li-ion cell or reverse it.** It can get hot enough to burn. Check + and − twice before switching on.
3. **All grounds connect together:** battery −, L298N GND, buck GND, STM32 GND, T-SIMCam GND, sensors.
   A UART link with no shared ground doesn't work.
4. **Don't connect the ST-LINK's 3.3 V pin while the car runs on battery.** Connect only SWDIO, SWCLK and GND.
   Otherwise two 3.3 V supplies fight.
5. **Don't plug the T-SIMCam into the PC while it's powered from the car's 5 V rail**, unless the cable's 5 V wire is cut.
   Two 5 V sources back-feed each other.
6. **No 5 V signal into a non-tolerant STM32 pin** (PA0–PA7, PB0, PB1). The pin map already respects this.
7. Switch off before changing any wiring.

## Power wiring

```
 2S 18650 (7.4 V nominal, 8.4 V full)
   + ──► rocker switch ──► F12 splitter ─┬─► L298N +12V (VS)      [1000 µF across VS–GND]
                                          └─► LM2596 IN+
   − ─────────────────────► F12 splitter ─┬─► L298N GND
                                          └─► LM2596 IN−

 LM2596 OUT (set to 5.0 V) ──► breadboard 5 V rail   [1000 µF across 5 V–GND]
   5 V rail ─► Blue Pill "5V" pin
            ─► T-SIMCam USB-C (via cut USB cable or USB-C breakout)
            ─► servo +, ultrasonic VCC, line sensor VCC, IR sensor VCC
   Blue Pill 3.3 V pin ─► OLED VCC, keypad (no power needed)
   GND rail ── LM2596 OUT− ── Blue Pill GND ── T-SIMCam GND ── L298N GND ── all sensors
```

The L298N's 5V-EN jumper stays on, and its 5 V terminal stays **unconnected**.

## Phases

### Phase 0: Fill the gaps (shop)
- [ ] 2× genuine 18650 cells + a 2S 18650 holder (unless the group already has them)
- [ ] USB-A-to-C cable to cut, or a USB-C male breakout, to power the T-SIMCam
- [ ] Bright green fabric band (the tracker is already set to green)
- [ ] Optional: 100 nF ceramic caps for the motors, 22 AWG wire

### Phase 1: Mechanical
- [ ] Assemble the chassis: motors, wheels, caster
- [ ] Solder wires to the motor tabs if they're bare. Optional: a 100 nF cap across each motor's tabs
- [ ] Plan where everything goes: battery low and central, L298N near the motors, camera at the front, facing forward
- [ ] Line sensor at the front underneath, about 1 cm above the floor

### Phase 2: Power (nothing else connected)
- [ ] Charge both cells. Each should read about 4.2 V when full
- [ ] Wire battery → switch → splitters → buck input and L298N VS, as in the diagram
- [ ] Switch on with **nothing** on the buck output. Use the display's button to show the output voltage, then turn the brass screw until it reads **5.0 V**
- [ ] Switch off, add the 1000 µF capacitors (stripe = −), switch on, check it's still 5.0 V
- [ ] Only now connect the 5 V rail to the breadboard

### Phase 3: Motor test without the STM32
- [ ] Motors to L298N OUT1/OUT2 (left) and OUT3/OUT4 (right). ENA/ENB jumpers **on** for this test
- [ ] Jumper IN1 to the L298N's 5 V terminal and IN2 to GND: the left wheel should spin forward. If it spins backwards, swap the motor wires
- [ ] Same for IN3/IN4 and the right wheel
- [ ] Remove the ENA/ENB jumpers afterwards (the STM32 controls speed through them)

### Phase 4: STM32 bring-up ✅ (2026-12-14)
- [x] ST-LINK (SWDIO, SWCLK, GND, 3.3 V) to the Blue Pill: it's an **STM32F103C6** (32 KB flash, no TIM4/USART3)
- [x] Toolchain: PlatformIO + STM32Cube HAL in `stm32/`
- [x] Blink PC13 at 72 MHz from the crystal; flashed with `pio run -t upload`

### Phase 5: Driving from the STM32
- [ ] L298N ENA/ENB → PA0/PA1 (TIM2 PWM), IN1–IN4 → PB12–PB15, plus common GND. ENA/ENB jumpers off
- [ ] Forward, reverse, turn, spin, stop. Find the lowest PWM duty at which the wheels still turn (TT motors: often 30–40 %)

### Phase 6: Link to the T-SIMCam
- [ ] PA9 → GPIO44, PA10 ← GPIO43, GND, and T-SIMCam powered from the 5 V rail
- [ ] STM32 parses target and app frames ([`protocol.md`](protocol.md)) and sends telemetry back
- [ ] Phone page shows "STM32 ok"
- [ ] **Milestone: drive the car from the phone** (manual mode)

### Phase 7: Sensors and modes, one at a time
Pins are in [`../hardware/pinmap.md`](../hardware/pinmap.md); that table wins if this list disagrees.
- [ ] Front ultrasonic (TRIG PA11, ECHO PA8): distance on the OLED → **safety stop** when an obstacle is close
- [ ] Servo (PA6) + front ultrasonic sweep → **radar view** on the OLED (I2C PB6/PB7), shown in **Idle**
- [ ] Extra ultrasonics (see "Decisions still open")
- [ ] Line sensor (PA15, PB3, PB4, PB5, PB8) → **line following**
- [ ] IR sensor (PB9) as a close-range backup stop
- [ ] **Obstacle avoidance** mode
- [ ] Keypad (rows PA2, PA3, PA12, PB10; cols PA5, PA7, PB0, PB1) → **mode select**
- [ ] Battery voltage (PA4, 20k/10k divider) on the OLED: warn at 7.0 V, stop the motors at 6.6 V
- [ ] Guard flag (protocol bit3): keep the servo at 90° while the T-SIMCam's guard mode is armed

### Phase 8: Follow-me
- [ ] Tune the colour on the phone page with the real band ("Show mask", then Save)
- [ ] Steering from the target's x position, speed from its size (P or PI control first, add D only if needed)
- [ ] Stops when the target is lost, an obstacle is close, or the app sends E-stop

### Phase 9: Finish
- [ ] Move from breadboard to perfboard, or secure everything with ties and tape
- [ ] Rehearse the demo: every mode, the safety stop, mode switching from keypad and phone
- [ ] Report: photos, wiring diagram, pin map, how each course topic is used (GPIO, timers/PWM, interrupts, I2C, UART)

## Layout on the chassis

- **Caster at the front, drive wheels at the back.** The line sensor then sits well ahead of the wheels (smoother line following).
- **Lower deck:** battery holder low over the rear wheels, L298N near the motors, buck (display up), power switch at the edge,
  line sensor underneath at the front, 5–15 mm above the floor.
- **Upper deck** on 30–40 mm M3 standoffs: breadboard with the Blue Pill (ST-LINK reachable), OLED and keypad where you can
  reach them, servo + ultrasonic at the front edge, IR sensor at the front, T-SIMCam on a 10–15 cm mast tilted slightly up.
- Mount the T-SIMCam on foam tape (less motor noise in the mic). Twist motor wire pairs and keep them away from it.
- Jumpers shake loose: bundle with zip ties and dab hot glue, or move to perfboard once it works.

## Power budget (estimates, not measured yet)

| Load | Typical | Peak |
|---|---|---|
| T-SIMCam (camera + WiFi + video) | ~350 mA at 5 V | ~600 mA (WiFi bursts) |
| SG90 servo | ~100 mA | 500–700 mA |
| Line sensor, Blue Pill, OLED, ultrasonics, IR | ~200 mA | |
| **5 V rail total** | **~0.6 A** | **~1.5 A** (LM2596 is fine) |
| 2 TT motors through the L298N, on the floor | 0.4–0.8 A from the battery | more at stall |

With 2 genuine 2500 mAh 18650s (~16 Wh usable): about **1.5–2 h** of continuous driving, ~2.5 h in a demo with pauses,
~4 h parked. Fake "9900 mAh" cells may give 30–60 min. Motors slow as the battery drops (the L298N loses ~2 V), so tune line
following at mid charge.

## Decisions still open
- **Ultrasonics (we have 3 HC-SR04).** Recommended: front one on the servo (held straight ahead, sweeps for the radar)
  plus two fixed at the front corners, angled 45°. Pins: corners share TRIG on PB1, ECHO on PB11 and PB10; keypad becomes
  3x3 (keys 1–9). Alternative: front on servo + one fixed at the rear, sharing TRIG PA11, rear ECHO on PB11 (keypad stays 4x4).
- **HC-05 Bluetooth (optional):** backup control / debug console on USART2 (PA2/PA3). Needs the keypad rows moved,
  so it conflicts with the corner-ultrasonic layout above.
- **T-SIMCam multi-user control:** today the last page to send wins, so a second open page can cancel another's E-STOP.
  Planned fix: latched E-STOP, one driver at a time. Until then keep **one** control page open while the car can move.
- **Batteries:** buy, or reuse cells the group already has.
