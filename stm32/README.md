# STM32 Blue Pill firmware

The car's main controller: motors, sensors, modes and every safety decision. The T-SIMCam only reports what the phone
asked for and where the coloured target is (over the UART link, [docs/protocol.md](../docs/protocol.md)).

Chip: **STM32F103C6** (32 KB flash, 10 KB RAM, no TIM4 or USART3), see [hardware/stm32-blue-pill.md](../hardware/stm32-blue-pill.md).
Framework: PlatformIO with ST's STM32Cube HAL. Pins: [hardware/pinmap.md](../hardware/pinmap.md).


## Build and flash

Build: `pio run` in this folder.

### Over WiFi (the normal way, since 2026-12-17)

```
pio run && python3 tools/stm32_flash.py                    # car on the home WiFi (192.168.0.200)
pio run && python3 tools/stm32_flash.py --host 192.168.4.1 # laptop on the car's own WiFi (G7-Scout)
```

- The car must be **in Idle** and the UART link to the T-SIMCam working. In any other mode the request is ignored,
  so it can never happen while driving.
- Takes 4 to 8 s for 7 KB: sync, chip ID check (must be 0x412), erase, write, read back and compare, start.
- About one byte per 4 to 6 KB gets damaged on the wires (2026-12-17), so the script retries a failed block, gets the
  loader back in step, and starts over from the erase if that is not enough (up to 3 times). Every byte is read back
  and compared, so a run that says `done` has flashed exactly the new firmware.
- How it works: the script connects to the T-SIMCam's TCP port 2323. The T-SIMCam sends 3 frames with `mode_req 0xB0`.
  The STM32 stops the motors, waits for the line to go quiet, writes 0xB007 to backup register BKP_DR1 and resets.
  First thing after the reset (`bootloaderCheck()` in `main.c`) it sees the note, clears it and jumps into the chip's
  built-in ROM serial loader on USART1. The T-SIMCam switches to 8E1 and passes bytes straight through, and the script
  speaks ST's loader protocol (AN3155). The loader's Go command starts the new firmware.
- Jumping straight into the loader from the running program did **not** work: the ROM then mis-timed the 0x7F probe
  and locked to about 2,800 baud. That is why it goes through a reset.

**If a WiFi flash fails**, the Blue Pill stays in its ROM loader (LED off, page shows "no STM32"). **Just run the same
command again:** it finds the loader still waiting and carries on (tested 3 times 2026-12-17). Don't power-cycle first:
that starts the old (or half-written) program instead. Last resort: the ST-LINK.
If it fails before the erase (for example "no answer from the STM32 ROM loader"), the old program is still there:
power-cycle the car and it runs again.

### With the ST-LINK (backup)

`pio run -t upload`. Wires: SWDIO to DIO, SWCLK to CLK, GND to GND. Add 3.3V only if nothing else powers the board
(never together with the car's battery).

- **"unable to connect": unplug the ST-LINK's USB and plug it back in first.** On 2026-12-17 nothing else helped
  (swapped wires, new jumpers, slower clock, BOOT0, holding RESET), and replugging fixed it at once.
- Still nothing: set BOOT0 to 1, power-cycle, flash, then BOOT0 back to 0.


## Modes

The phone page (or W A S D and keys 1 to 5 on a PC) picks the mode. Numbers match `docs/protocol.md`.

| Mode | What it does | Status |
|---|---|---|
| 1 Idle | motors stopped. The laptop can pulse the motors over the ST-LINK (`tools/motor.sh`) | done |
| 2 Manual | phone throttle and steer, 200 ms speed-up ramp, small dead zone. The driver is in charge: obstacles only warn on the page, unless *Brake assist* is ticked (then no forward under 20 cm, slower from 50 cm) | done, driven on battery |
| 3 Line | follows a black line: steers harder and slows down the further the line is off-centre, pivots at the edge sensors. Lost: turns toward the side it was last seen for 1.5 s (straight on for 0.3 s if it was centred), then stops and waits; put back on the line, it carries on. All black: drives across a crossing line, stops after 0.4 s (lifted / sensor too high). Stops for anything under 20 cm if the sonar is on (`linefollow.c`) | written and tested on the laptop (`sim/line_unit.c`); on the car: refuses to drive with all sensors black. Not yet on a real line |
| 4 Obstacle (Avoid on the page) | cruise, slow from 75 cm, brake under 38 cm, back up if under 15 cm, spin until clear. Gets itself out when wedged (distance not changing for 0.7 s, driving or spinning) or scraping a wall it cannot hear (no echo for 1.5 s while driving). No gap after 4 s of spinning: back off and search again, twice, then give up. Tuning in `obstacle_tune.h` (`obstacle.c`) | tested with the wheels lifted 2026-12-17; tuned in the simulation `sim/obstacle_sim.c` 2026-12-19; next the floor |
| 5 Follow | drives after the coloured object (now a red key fob): steers toward it, comes closer until it looks as big as at the follow distance (page: *Set follow distance*), never reverses, nothing forward under 35 cm. Band lost: 0.3 s hold, 3 s search toward its side, then wait (`follow.c`) | written and simulated (`sim/`), not tried with a real band |

**Safety stops** in Manual, Obstacle and Follow: no valid link frame for 200 ms, phone page closed, E-STOP pressed.
Obstacle and Follow modes also stop if the ultrasonic stops answering, so they never drive blind.
The LED is solid while driving, blinks fast when a safety rule stopped the car, and blinks slowly in Idle.

**Why it stopped** is in `g_drive.stopReason` (shown by `tools/link.sh`):
0 driving or idle, 1 link lost, 2 phone page closed, 3 E-STOP, 4 forward blocked by an obstacle,
5 Obstacle mode gave up (no gap found), 6 ultrasonic not answering, 7 Follow mode waiting for the band.


## Motors and speed

- Direction pins IN1 to IN4 on PB12 to PB15. Both wheels ran backwards for a positive speed as wired, so
  `LEFT_DIR` and `RIGHT_DIR` in `motor.c` are -1. If a motor is ever rewired, change its setting back.
- ENA and ENB are still bridged to 5 V. Until PA0/PA1 drive them, `SOFT_PWM 1` in `motor.c` makes the speed by
  pulsing the IN pins: every 1 ms tick (SysTick, `motorTick()`) each motor is driven or braked, a 100 Hz PWM with 10%
  steps. The motors may whine at low speed. **Flashed 2026-12-17, not yet tested on the wheels.**
- Once ENA/ENB are wired to PA0/PA1 (bridges off, never to the 5 V pin), set `SOFT_PWM 0` and the 1 kHz hardware
  PWM on TIM2 takes over.


## Files

| File | What it does |
|---|---|
| `src/main.c` | clock, main loop, modes, safety stops, telemetry, WiFi-flash entry |
| `src/motor.c` | L298N: direction, hardware and software PWM, brake |
| `src/link.c` | UART link to the T-SIMCam (USART1, 115200 8N1, interrupt-driven parser) |
| `src/sonar.c` | HC-SR04 on TIM1 input capture; tells "nothing in range" from "sensor silent" |
| `src/line.c` | 5-channel line sensor |
| `src/obstacle.c` | Obstacle mode state machine and its tuning |
| `src/follow.c` | Follow mode: steering, distance keeping, lost-band search, and its tuning |
| `sim/obstacle_sim.c` | laptop simulation of Avoid mode: a room with boxes and a thin post, a noisy ultrasonic that misses shallow walls, motors that stall under 30 %. `SEED`, `VMAX`, `WHY` settings at the top |
| `sim/line_unit.c` | laptop test of Line mode and line assist logic (positions, steering, lost line, gaps, all black, obstacle). Run command at the top |
| `sim/follow_sim.c`, `sim/follow_unit.c` | laptop simulation of Follow mode (car, camera lag, stalling motors) and its edge cases. Run commands at the top of each file |

## Tools

| Tool | Needs | What it does |
|---|---|---|
| `tools/stm32_flash.py` | WiFi | flash the Blue Pill through the T-SIMCam |
| `tools/link.sh [-w]` | ST-LINK | what the STM32 receives from the T-SIMCam, the mode, motor outputs and stop reason |
| `tools/motor.sh LEFT RIGHT [MS]` | ST-LINK | pulse the motors from the laptop (Idle only, at most 3 s) |
| `tools/sonar.sh [-w]` | ST-LINK | ultrasonic distance |
| `tools/line.sh [-w]` | ST-LINK | line sensor channels |
| `tools/probe.sh` | ST-LINK | full chip identification sweep, saved to `hardware/probes/` |
| `tools/probe_link.py` | ST-LINK + WiFi | UART link error and rate measurement |
| `../tsimcam/tools/drive.py` | WiFi | test drive: forward, back, spins, E-STOP |
