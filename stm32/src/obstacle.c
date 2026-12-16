#include "obstacle.h"

// ---- tuning ----
// Speeds are -1000..1000. Until ENA/ENB are wired to PA0/PA1, any non-zero speed is full speed.
#define CRUISE_SPEED   700
#define SLOW_SPEED     450    // forward speed right at TURN_CM; scales up to CRUISE_SPEED at SLOW_CM
#define TURN_SPEED     600    // spin in place
#define BACK_SPEED     500
#define SLOW_CM        60     // start slowing down
#define TURN_CM        30     // closer than this: stop cruising and avoid
#define BACK_CM        15     // closer than this: back up before turning (no room to spin)
#define CLEAR_CM       60     // the way ahead counts as clear beyond this
#define BRAKE_MS       150    // stand still before reversing (kinder to the gearbox, lets the sonar settle)
#define BACK_MS        400
#define CLEAR_HOLD_MS  180    // clear must last this long while turning (one sonar reading is 60 ms)
#define TURN_EXTRA_MS  150    // keep turning a little after clear, so the car body also gets past
#define TURN_MAX_MS    4000   // spun this long without finding a gap: give up (OBS_STUCK)
#define SAME_DIR_MS    2000   // a new obstacle this soon after the last: keep the same turn direction

ObstacleState g_obst __attribute__((used));
static uint32_t clearSince, lastAvoidEnd;

static void enter(uint32_t st, uint32_t now) { g_obst.state = st; g_obst.stateMs = now; }

void obstacleReset(uint32_t now) {
  g_obst.turnDir = -1;
  g_obst.avoids = 0;
  clearSince = 0;
  lastAvoidEnd = now - SAME_DIR_MS - 1;
  enter(OBS_CRUISE, now);
}

void obstacleStep(uint32_t now, uint8_t d, int32_t *l, int32_t *r) {
  uint32_t inState = now - g_obst.stateMs;
  *l = *r = 0;
  switch (g_obst.state) {
  case OBS_CRUISE:
    if (d < TURN_CM) {
      // Corners: if obstacles keep coming, keep turning the same way instead of wiggling back and forth.
      if (now - lastAvoidEnd > SAME_DIR_MS) g_obst.turnDir = -g_obst.turnDir;
      enter(OBS_BRAKE, now);
      return;
    }
    {
      int32_t v = CRUISE_SPEED;
      if (d < SLOW_CM) v = SLOW_SPEED + (CRUISE_SPEED - SLOW_SPEED) * (d - TURN_CM) / (SLOW_CM - TURN_CM);
      *l = *r = v;
    }
    return;

  case OBS_BRAKE:
    if (inState >= BRAKE_MS) {
      if (d < BACK_CM) enter(OBS_BACK, now);
      else { clearSince = 0; enter(OBS_TURN, now); }
    }
    return;

  case OBS_BACK:
    *l = *r = -BACK_SPEED;
    if (inState >= BACK_MS) { clearSince = 0; enter(OBS_TURN, now); }
    return;

  case OBS_TURN:
    *l = TURN_SPEED * g_obst.turnDir;        // turnDir +1: left wheel forward, right back = spin right
    *r = -TURN_SPEED * g_obst.turnDir;
    if (d >= CLEAR_CM) {
      if (!clearSince) clearSince = now;
      if (now - clearSince >= CLEAR_HOLD_MS + TURN_EXTRA_MS) {
        g_obst.avoids++;
        lastAvoidEnd = now;
        enter(OBS_CRUISE, now);
      }
    } else {
      clearSince = 0;
    }
    if (inState >= TURN_MAX_MS) enter(OBS_STUCK, now);
    return;

  default:                                   // OBS_STUCK: stay stopped until the mode is chosen again
    return;
  }
}
