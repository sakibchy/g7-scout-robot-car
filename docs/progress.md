# G7 Scout progress

Last updated: 2026-12-17

Related files:
- Tested wiring and how each part was checked: [wiring-tested.md](../hardware/wiring-tested.md)
- Pin plan: [pinmap.md](../hardware/pinmap.md)
- Build steps: [build-guide.md](build-guide.md)
- How to build and flash the Blue Pill: [stm32/README.md](../stm32/README.md)

Status words used below: **Done**, **Partly done**, **Written, not tested**, **Not started**, **Dropped**.


## At a glance

| Status | Connections | Features |
|---|---|---|
| Done | 1, 2, 5, 9 | T-SIMCam firmware, Manual mode (drives on battery), safety stops, obstacle warnings, Idle mode, WiFi flashing of both boards, software speed control |
| Partly done | 3, 4, 8 | radar view, battery level |
| Written, tested lifted | | Obstacle mode |
| Written, simulated | | Follow-me mode |
| Not started | 6, 10 | OLED |
| Dropped | 7 (keypad) | |

**Next:** Follow mode with the red fob (wheels lifted, then the floor); Avoid mode on the floor; check the lowest speeds on the floor.


## Connections

| # | Connection | Status | Next step |
|---|---|---|---|
| 1 | ST-LINK to STM32 | Done | only a backup now: the Blue Pill flashes over WiFi |
| 2 | T-SIMCam and STM32 (UART) | Done | none. The A9/A10 wires are easy to swap or knock off when the Blue Pill is re-seated: check them first |
| 3 | STM32 to L298N to motors | Partly done | test the software speed control; later wire A0/A1 to ENA/ENB for 1 kHz PWM |
| 4 | Battery and power wiring | Partly done | works without the BMS; the BMS gave no output and is out of the circuit |
| 5 | 5 V to the T-SIMCam | Done | none |
| 6 | OLED screen | Not started | check the OLED size and driver |
| 7 | ~~4x4 keypad~~ | Dropped | too cumbersome (2026-12-16); modes come from the phone |
| 8 | Ultrasonic sensor and servo | Partly done | front HC-SR04 fitted 2026-12-17; next the servo |
| 9 | Line sensor | Done | mount it firmly, about 3 mm above the floor |
| 10 | Battery voltage reading | Not started | divider into A4 |

### Details

**1. ST-LINK to STM32** (done 2026-12-14)
- Flashing and live debugging over SWD: SWDIO, SWCLK, GND. Add the 3.3V wire only when nothing else powers the board.
- If it says "unable to connect", **unplug the ST-LINK's USB and plug it back in** first (2026-12-17).
- Since 2026-12-17 the Blue Pill also flashes over WiFi, so the ST-LINK is only the backup.

**2. T-SIMCam and STM32** (done 2026-12-15, header soldered 2026-12-16)
- Wires: T-SIMCam IO45 to A10, IO46 to A9, GND to G.
- 20 frames per second in, 10 out, 0 errors in 60 s. **The GND wire is required** (without it: about 2,000 errors per second).
- Zero bytes arriving at all = A9/A10 swapped or a wire off (happened twice on 2026-12-17).

**3. STM32 to L298N to motors** (partly done)
- Done: IN1 to IN4 on B12 to B15. Both motors forward and reverse on the battery (2026-12-16). Direction fixed in software (`LEFT_DIR`/`RIGHT_DIR` in `motor.c`).
- ENA/ENB are still bridged to 5 V. Speed now comes from pulsing IN1 to IN4 at 100 Hz (`SOFT_PWM` in `motor.c`).
  Measured on the pins 2026-12-17: 20% to 100% asked, duty within 2% of that every step. Lowest speed that turns the wheels: not found yet.
- Later: wire A0 to ENA and A1 to ENB (bridges off, never to the 5 V pin), set `SOFT_PWM 0`, and the 1 kHz hardware PWM takes over.

**4. Battery and power wiring** (partly done 2026-12-16)
- Battery + → switch → L298N +12V and buck IN+. Battery − → L298N GND and buck IN−. Buck OUT 5.00 V → breadboard rails.
- The BMS is soldered but gave no output, so it is out of the circuit. **No battery protection now:** switch off after use,
  charge the cells out of the holder, recharge at about 7.0 V total.

**5. 5 V to the T-SIMCam** (done 2026-12-16)
USB-C power lead on the 5 V rail. Don't plug it into the laptop at the same time.

**6. OLED screen** (not started)
I2C on B6 and B7.

**7. 4x4 keypad** (dropped 2026-12-16)
Too cumbersome. Modes are chosen from the phone page; its 8 pins are spare now.

**8. Ultrasonic sensor and servo** (partly done)
- Done: HC-SR04 on A11 (Trig) and A8 (Echo), tested 2026-12-15, accurate to about 1 cm. It must run on 5 V.
  Fitted on the car 2026-12-17: 16.7 readings per second, 0 timeouts. Echoes under 2 cm are ignored (motor noise read as "0 cm").
- Since 2026-12-17 the firmware tells "nothing in range" from "sensor not answering", so Obstacle mode never drives blind.
- To do: servo on A6 to sweep the sensor for the radar view.

**9. Line sensor** (done 2026-12-15)
- Pins A15, B3, B4, B5, B8. All 5 channels work and see black tape one channel at a time.
- Its range is very short: mount it firmly about 3 mm above the floor or it reads everything as black.

**10. Battery voltage reading** (not started)
A divider made from 10 kΩ resistors into A4.


## Modes and features

| Feature | Status | Notes |
|---|---|---|
| T-SIMCam firmware | Done | camera, WiFi, phone page, colour tracker, updates over WiFi |
| Manual mode (drive from the phone or PC) | Done | drove on its own battery 2026-12-16 (wheels lifted). PC: WASD on the control page |
| Safety stops | Done | E-STOP, phone page closed, link lost for 200 ms: all three tested |
| Several phones at once | Done | one driver at a time, takeover after 1 s idle, E-STOP latched until released (2026-12-15) |
| Obstacle warnings | Done | Manual never blocks (driver in charge): amber from 50 cm, flashing red under 20 cm, BRAKE + two-tone alarm when closing in under 1 s. Beeps in Manual (while driving forward or closing in), Avoid (always in a zone) and Follow (under 20 cm). Voice: "Obstacle, 40 centimetres", "Too close", "Brake!", Follow "Lost the target" / "Target found". One *Sounds* switch, *Voice* separately. Optional *Brake assist* brings back the old stop. Tested with `tsimcam/tools/test_warnings.js` (2026-12-17) |
| Idle mode and laptop motor test | Done | `stm32/tools/motor.sh` (ST-LINK), `tsimcam/tools/drive.py` (WiFi) |
| WiFi flashing of the Blue Pill | Done | `stm32/tools/stm32_flash.py`, 4 to 8 s. Retries the odd lost byte and starts over if needed: 10 of 10 good after that fix (2026-12-17) |
| Software speed control | Done | the page Speed slider (20 to 100%) scales WASD and the joystick. Duty measured within 2% (2026-12-17). Wheels lifted: both start turning at 30 % (seen, and the microphone jumps 10 dB there), `stm32/tools/motortest.py` |
| Obstacle mode | Written, tested lifted, tuned in simulation | 2026-12-17, wheels lifted: works as designed. 2026-12-19: tuned in `stm32/sim/obstacle_sim.c` (see the log). Next: on the floor |
| Camera orientation | Done | Flip + Mirror (the library's flip is broken on the GC2145; fixed in our firmware) |
| Colour tracking | Done | tracks a red key fob (hue 172 to 18, sat 150+, bright 90+, saved 2026-12-17). The yellowish floor is far from red |
| Radar view on the phone | Partly done | phone page ready; needs the servo (connection 8) |
| Battery level on the phone | Partly done | phone page ready; needs connection 10 |
| Line mode | Written, laptop-tested | `stm32/src/linefollow.c` (2026-12-19). Not yet on a real line. Manual mode has *Sonar on* and *Line assist* switches |
| Follow-me mode | Written, simulated | `stm32/src/follow.c` (2026-12-17). Simulated: settles at the follow distance, no weaving, handles 15% lost frames, stops 31 cm short of a box. Page: *Set follow distance*, lost-band alerts. Next: real band, wheels lifted, then the floor |


## To do

1. On the floor: check the lowest speeds still move the car (lifted, the wheels start at 30 %; Follow uses 38 % forward and 42 % to spin).
2. Obstacle mode on the floor (the lifted test passed). Mount the ultrasonic so nothing of the car is in its view.
3. Set the follow distance with the fob (page: *Set follow distance*).
4. Servo for the radar sweep; OLED; battery voltage on A4.
5. Follow-me with the red fob (wheels lifted, then the floor), then Line mode.
6. Get the BMS working (find why it gave no output), or add a fuse in the battery's + lead.
7. Buy locally: zip ties. (The green band is no longer needed: the car follows a red key fob.)


## Log

### 2026-12-14
- STM32 identified as an F103C6. Blink and the 72 MHz clock verified.
- L298N tested on the bench. The STM32 drives IN1 to IN4.
- The 9 V battery was too weak for the motors, so the power parts went into the cart.

### 2026-12-15
- UART link to the T-SIMCam working on IO45 and IO46. Measured with no errors ([report](../hardware/probes/uart-link-2026-12-15.md)).
- Manual mode written. All three safety stops tested.
- Ultrasonic sensor working. It needs 5 V: on 3.3 V it gets stuck.
- Obstacle rule added to Manual mode and tested.
- Line sensor wired and tested. Short range; needs a firm, low mount ([report](../hardware/probes/line-sensor-2026-12-15.md)).
- Wrote `wiring-tested.md`.
- Multi-phone fix on the T-SIMCam: one driver at a time, latched E-STOP. Tested with two simulated pages.
- T-SIMCam can join a phone hotspot (second known network); with no known network it runs its own WiFi only.

### 2026-12-16
- RoboticsBD power order arrived (cells, 2S holder, BMS, USB-C lead, power wire, servo bracket, foam tape).
- Motor test on the 2S battery: both wheels spin forward and reverse (left motor's loose wires fixed). Both were reversed; flipped in `motor.c`.
- Keypad dropped (too cumbersome). Modes come from the phone only; its 8 pins are spare now.
- T-SIMCam header soldered. UART link clean in both directions (0 errors in 60 s) once the GND wire was connected.
- BMS soldered (pads 0V/4.2V/8.4V = green/orange/yellow; P+ = **blue**, P- = **red**, colours swapped and labelled). Voltages not measured yet.
- Power wired without the BMS (it gave no output): battery, switch, splitters, L298N and buck all power up. Buck IN 8.36 V, OUT set to 5.00 V.
- **First drive on battery:** Blue Pill and T-SIMCam on the 5 V rail, link 10/s with 0 errors, Manual mode over WiFi: forward, back, spins and E-STOP all work (wheels lifted).

### 2026-12-17
- Camera flip fixed (library bug), set to Flip + Mirror. Camera tilt adjusted; tracker hue min raised 35 -> 45 (the floor read as green).
- Obstacle mode written and simulated (not tried on the car yet: no ultrasonic fitted).
- Software speed control on IN1-IN4 (100 Hz) flashed; not tested on the wheels yet.
- ST-LINK got stuck; replugging it fixed it.
- **WiFi flashing for the Blue Pill** through the T-SIMCam: `python3 tools/stm32_flash.py` in `stm32/`, about 3.5 s.
- Whole-car live test (`stm32/tools/systest.py`, wheels lifted): link 0 errors both ways, speed duty within 2% at every step,
  joystick mixing correct, E-STOP stops in 19 ms, closed page in 0.4 s ([results](../hardware/probes/system-2026-12-17.json)).
- Front ultrasonic fitted: 16.7 readings per second. While wiring it the IO45 → A10 wire got half pulled out
  (frames stopping for seconds, 629 framing errors); reseated, 0 errors.
- Obstacle mode tried with the wheels lifted: brake, spin, give up after 4 s, as designed.
- Forward "not working" in Manual was the obstacle rule (something 15 cm in front of the sensor). Changed: **Manual now
  only warns** (banner on the video, beeps, buzz) and *Brake assist* is an opt-in checkbox. Echoes under 2 cm ignored
  (motor noise read as 0 cm). W A S D light up the pad buttons.
- WiFi flashing hardened: the Blue Pill → T-SIMCam direction loses about one byte per 4 to 6 KB the Blue Pill sends
  (measured: failures grow with read size, not with the number of commands). The script now retries single blocks,
  gets the loader back in step, and starts over from the erase if needed; 10 of 10 good after that. A failed run leaves
  the Blue Pill in its loader, and simply running the script again recovers it (no ST-LINK, no BOOT0).
- **Follow-me mode written** (`stm32/src/follow.c`) and simulated on the laptop (`stm32/sim/`): steering by speeding
  up the outer wheel (slowing the inner one made the simulated car weave), pulsed corrections while standing, lost-band
  search, 35 cm ultrasonic stop, never reverses. The T-SIMCam scales the band size so 64 = the follow distance, set with
  the page's *Set follow distance* button. Tried on the car only without a band (it waits, as it should).
- **Follow target is now a red key fob** (instead of a green band): measured from a camera photo, it reads red-orange
  (hue 1 to 15) and the fingers holding it are a similar hue but darker. Tracker set to hue 172 to 18, saturation 150+,
  brightness 90+, min size 40 px (saved). Mask: one solid blob, fingers excluded.
- Motor test, wheels lifted (`stm32/tools/motortest.py`): each wheel forward and back drives exactly the right L298N
  input, and both motors run (microphone 30 dB above quiet). Speed sweep: pin duty matches the command; the wheels start
  turning between 20 and 30 % (sound -59 dB at 20 %, -49 dB at 30 %).
- Full hardware probe on the car (`stm32/tools/hwprobe.py`): everything as designed. Notes: the Blue Pill's ADC
  readings scatter about 20 % (matters later for the battery input), the T-SIMCam runs at 62 °C, and an orange
  object at the left edge of the camera view reads 37 to 44 px against the tracker's minimum of 40, so it could pull
  Follow mode sideways. Keep orange or red things out of view, or raise the minimum to 60 (range drops from about
  1.8 m to 1.5 m).
- Warning sounds on the page in every driving mode, spoken warnings, a two-tone "brake" alarm, one Sounds switch.
  Car-side buzzer ideas saved in [ideas.md](ideas.md) for later.

### 2026-12-18
- **The car curves instead of driving straight.** Cause: there is no wheel-speed sensor, so the car only goes straight if
  both TT motors run at the same speed for the same duty, and they never quite do. Two software problems made it worse:
  the 100 Hz soft PWM only had 10 % steps (any difference under 10 % could not be corrected), and the joystick's
  steering dead zone was only 8 %, so a thumb pushing "up" slightly to one side steered.
- Fixes (built, **not yet flashed or tried on the floor**): the soft PWM now dithers its on-time, so the average duty is
  exact to 0.1 %; a **Straight trim** slider on the page (-25 to 25 %, slows one wheel, saved on the T-SIMCam, sent to
  the STM32 twice a second in a settings frame, see [protocol.md](protocol.md)); the joystick steer has a 15 % dead zone and a
  square curve. The pad buttons and W/A/S/D already sent exactly zero steer.

### 2026-12-19
- **Final build done.** Left and right turned the wrong way (forward and back fine): the motors are on each other's
  L298N outputs. Fixed in software (`SWAP_SIDES 1` in `motor.c`), so Manual, Avoid and Follow all turn the right way.
- Both boards flashed over WiFi: the Blue Pill (5.5 s, 0 retries) with the swap and the 12-18 straight-driving changes, and the
  T-SIMCam with the Straight trim slider and the new joystick steering. Link back with 0 errors, trim 0. Turning not yet
  checked on the car.
- **Line mode written** (`stm32/src/linefollow.c`): steers by where the line is under the 5 sensors, slows in curves,
  pivots at the edge sensors. Line lost: turns toward the side it was last seen for 1.5 s (or straight on 0.3 s
  through a gap), then stops; put back on the line, it carries on. All black for 0.4 s (lifted, or sensor too high):
  stops. Stops for anything under 20 cm if the sonar is on. Laptop test `stm32/sim/line_unit.c`: all checks pass.
  Page: Line alerts and voice ("Lost the line, searching", "Line found").
- **Manual mode switches** on the page (kept in the browser): *Sonar on* (off = not triggered, no warnings, no brake
  assist; also applies in Line mode; Avoid and Follow always use it) and *Line assist* (driving forward without
  steering, the line steers; steering on the phone always wins).
- Both boards flashed. Checked live without driving: Line mode with all five sensors black stays stopped and warns;
  Sonar off makes the distance go to "none", on again brings it back. **The line sensor read black on all five the
  whole time**: if the car was on the floor, the sensor is mounted too high (needs about 3 mm).
- **Avoid mode tuned** in a new laptop simulation (`stm32/sim/obstacle_sim.c`: 3 x 2.5 m room, boxes, a thin post,
  an ultrasonic that misses walls met at shallow angles and gives 3 % false echoes, motors that stall under 30 %).
  The old code spent about 27 % of the time pushing against something, and 50 of 60 runs got stuck for 3 s or more:
  the side of the car caught box corners the beam cannot see, or it scraped along walls that gave no echo.
  Changes: gets out when the distance stops changing for 0.7 s (driving or spinning), or after 1.5 s with no echo
  while driving; holds the last close reading through a dropout; spins slower (450, was 600) so it doesn't swing past
  gaps; turns earlier (38 cm, slowing from 75); searches again twice before giving up. Result over 3 seeds: pushing
  about 5 % of the time, 0 to 1 runs stuck, almost no give-ups, twice the distance covered. Light touches are about
  the same: one forward beam can't see corners beside the car (the servo sweep would help). Faster motors
  (0.7 m/s) bump more. Blue Pill flashed; not yet tried on the floor.
- **Avoid on the floor (the user):** it bumps into walls and spins too much. After that run the Blue Pill stopped
  sending telemetry (T-SIMCam still sending to it, received count stuck at 9,986): a loose A9 wire after a bump, or
  the chip froze. A frozen chip would keep the motors running, so: **watchdog** (0.5 s, IWDG; paused while the ST-LINK
  halts the CPU; off after reset, so WiFi flashing is not affected) and a crash handler that turns the motor pins off
  and restarts. Avoid changes: the no-echo escape waits 4 s unless the car was close to something just before (it
  made the car spin every 1.5 s on open floor); the car reports why it turned (telemetry bits 5 to 7 in Avoid mode);
  `stm32/tools/avoid_log.py` records a run and lists each turn with its reason. Built, **not flashed yet** (link down).
- **Line mode fixes** (the user: "fix the line following"). The car was not on the home WiFi, so tested in a new laptop
  simulation (`stm32/sim/line_sim.c`: 4 taped tracks, the obstacle sim's car and motors, sensor 0.10 m ahead of the
  axle). With a good sensor the old logic laps every track, but it broke down when the sensor was imperfect:
  - one spot flicking for 1 ms made it "find" the line mid-search or "lose" it at corners: with random flicker it covered
    44 m in 4 minutes instead of 58 m, and on sharp corners it U-turned and drove the track backwards. Now each spot must
    hold a new reading for 3 ms (`lineDebounce`), and it covers 58 m with the same noise;
  - the search spin (450) stalled once the floor dead zone passes 45 %: raised to 550 (works up to 50 %). If the car does
    not move at all in Line mode, the floor dead zone is above 52 %: raise `LF_BASE`;
  - a short all-black (bar rocking) now keeps the last steering instead of driving straight;
  - fitted the wrong way round, it only wiggles on the spot (sim: 0.1 m in 60 s): `LINE_MIRROR` in `line.c`, check
    with tape under the car's left side;
  - **connection check**: every 0.5 s the STM32 reads the sensor pins with its pull-down and then its pull-up. A pin that
    follows the pull is not driven (no 5 V, loose wire). Line mode then stays stopped and the page says "Line sensor
    not connected"; otherwise all black means the bar is too high (needs about 3 mm). `line.sh` shows it too.
  Both boards flashed by the user over the car's own WiFi (G7-Scout, from the university): T-SIMCam OK, Blue Pill
  11.2 s, 0 retries, verified. Not yet tried on a line. The all-black reading from 12-19 is still the first thing to fix on the car.
