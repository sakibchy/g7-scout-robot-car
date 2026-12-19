// Avoid (Obstacle) mode tuning, speeds -1000..1000 (the wheels start turning at about 300).
// Each value can be overridden on the compiler line (-DNAME=value) for the laptop simulation, sim/obstacle_sim.c.
#pragma once
#ifndef CRUISE_SPEED
#define CRUISE_SPEED   700    // open floor
#endif
#ifndef SLOW_SPEED
#define SLOW_SPEED     450    // forward speed right at TURN_CM; scales up to CRUISE_SPEED at SLOW_CM
#endif
#ifndef TURN_SPEED
#define TURN_SPEED     450    // spin in place (was 600: at ~265 deg/s it swung past gaps between two sonar readings)
#endif
#ifndef BACK_SPEED
#define BACK_SPEED     500
#endif
#ifndef SLOW_CM
#define SLOW_CM        75     // start slowing down (was 60)
#endif
#ifndef TURN_CM
#define TURN_CM        38     // closer than this: stop cruising and avoid (was 30: too late for a fast car)
#endif
#ifndef BACK_CM
#define BACK_CM        15     // closer than this: back up before turning (no room to spin)
#endif
#ifndef CLEAR_CM
#define CLEAR_CM       60     // the way ahead counts as clear beyond this
#endif
#ifndef NEAR_CONFIRM_MS
#define NEAR_CONFIRM_MS 0     // "too close" must last this long (0 = act on one reading; 70 = two readings)
#endif
#ifndef JUMP_CM
#define JUMP_CM        0      // ... but only when the reading jumped closer by more than this (0 = always wait)
#endif
#ifndef BRAKE_MS
#define BRAKE_MS       150    // stand still before reversing (kinder to the gearbox, lets the sonar settle)
#endif
#ifndef BACK_MS
#define BACK_MS        400
#endif
#ifndef CLEAR_HOLD_MS
#define CLEAR_HOLD_MS  180    // clear must last this long while turning (one sonar reading is 60 ms)
#endif
#ifndef TURN_EXTRA_MS
#define TURN_EXTRA_MS  100    // keep turning a little after clear, so the car body also gets past (was 150)
#endif
#ifndef TURN_MAX_MS
#define TURN_MAX_MS    4000   // spun this long without finding a gap: give up (OBS_STUCK)
#endif
#ifndef SAME_DIR_MS
#define SAME_DIR_MS    2000   // a new obstacle this soon after the last: keep the same turn direction
#endif
#ifndef WEDGE_MS
#define WEDGE_MS       700    // cruising (or spinning) this long with the distance not changing: wedged (0 = off)
#endif
#ifndef NOECHO_MS
#define NOECHO_MS      1500   // cruising this long with no echo at all: probably scraping along a wall met at a shallow
#endif                        //   angle (the sound bounces away). Back off and turn (0 = off)
#ifndef NOECHO_NEAR_CM
#define NOECHO_NEAR_CM 75     //   ... if the last real reading before the silence was under this; otherwise:
#endif
#ifndef NOECHO_FAR_MS
#define NOECHO_FAR_MS  4000   //   silence after open floor: wait this long (a real room is bigger than 2.5 m)
#endif
#ifndef SPIN_WEDGE
#define SPIN_WEDGE     1      // 1: distance not changing for WEDGE_MS while spinning (blocked) -> back off, other way
#endif
#ifndef HOLD_NEAR_MS
#define HOLD_NEAR_MS   200    // a dropout this soon after a reading under SLOW_CM keeps that reading (0 = off)
#endif
#ifndef GIVEUP_RETRIES
#define GIVEUP_RETRIES 2      // TURN_MAX_MS without a gap: back off and search again this many times before giving up
#endif
#ifndef WEDGE_CM
#define WEDGE_CM       4      //   "not changing" = staying within this many cm
#endif
