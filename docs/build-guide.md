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

### Phase 4: STM32 bring-up
- [ ] ST-LINK (SWDIO, SWCLK, GND, 3.3 V) to the Blue Pill, then run `st-info --probe` and note the chip (genuine F103C8 or a clone)
- [ ] Choose the firmware toolchain and create `stm32/` (see "Decisions" below)
- [ ] Blink PC13: proves the toolchain, flashing and clock setup

### Phase 5: Driving from the STM32
- [ ] L298N ENA/ENB/IN1–IN4 to PB8/PB9/PB12–PB15, plus common GND
- [ ] PWM on TIM4: forward, reverse, turn, stop. Find the lowest PWM duty at which the wheels still turn

### Phase 6: Link to the T-SIMCam
- [ ] PA9 → GPIO44, PA10 ← GPIO43, GND, and T-SIMCam powered from the 5 V rail
- [ ] STM32 parses target and app frames ([`protocol.md`](protocol.md)) and sends telemetry back
- [ ] Phone page shows "STM32 ok"
- [ ] **Milestone: drive the car from the phone** (manual mode)

### Phase 7: Sensors and modes, one at a time
- [ ] Ultrasonic (TRIG PA11, ECHO PA8): distance on serial or OLED → **safety stop** when an obstacle is close
- [ ] Servo (PA6) + ultrasonic sweep → **radar view** on the OLED (I2C PB6/PB7)
- [ ] Line sensor (PA15, PB3, PB4, PB5, PB10) → **line following**
- [ ] **Obstacle avoidance** mode
- [ ] Keypad (rows PA0–PA3, cols PA4/PA5/PA7/PB1) → **mode select**
- [ ] Battery voltage (PB0) on the OLED, with a low-battery warning

### Phase 8: Follow-me
- [ ] Tune the colour on the phone page with the real band ("Show mask", then Save)
- [ ] Steering from the target's x position, speed from its size (P or PI control first, add D only if needed)
- [ ] Stops when the target is lost, an obstacle is close, or the app sends E-stop

### Phase 9: Finish
- [ ] Move from breadboard to perfboard, or secure everything with ties and tape
- [ ] Rehearse the demo: every mode, the safety stop, mode switching from keypad and phone
- [ ] Report: photos, wiring diagram, pin map, how each course topic is used (GPIO, timers/PWM, interrupts, I2C, UART)

## Decisions still open
- **STM32 toolchain:** PlatformIO + STM32Cube HAL (same tool as the T-SIMCam firmware), STM32CubeIDE, Arduino, or bare registers.
  Pick what the lab expects. HAL or registers show the course topics most clearly.
- **Batteries:** buy, or reuse cells the group already has.
