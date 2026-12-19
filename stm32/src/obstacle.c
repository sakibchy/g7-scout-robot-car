#include "obstacle.h"

#include "obstacle_tune.h"

ObstacleState g_obst __attribute__((used));
static uint32_t clearSince, lastAvoidEnd, nearSince, noEchoSince;
static uint8_t backsLeft;                // extra back-offs allowed while turning, per obstacle
static uint8_t nearJump, noEchoNear;                 // the close reading came out of nowhere (maybe a false echo)
static uint8_t retriesLeft;              // full search turns left before giving up, per obstacle
static uint32_t wedgeSince; static int16_t wedgeLo, wedgeHi;   // distance window for the wedge check

static void enter(uint32_t st, uint32_t now) { g_obst.state = st; g_obst.stateMs = now; }

void obstacleReset(uint32_t now) {
  g_obst.turnDir = -1;
  g_obst.avoids = 0;
  g_obst.wedges = 0;
  g_obst.reason = OBS_WHY_NONE;
  clearSince = 0;
  nearSince = 0;
  noEchoSince = 0;
  wedgeSince = 0;
  lastAvoidEnd = now - SAME_DIR_MS - 1;
  enter(OBS_CRUISE, now);
}

void obstacleStep(uint32_t now, uint8_t d, int32_t *l, int32_t *r) {
  uint32_t inState = now - g_obst.stateMs;
  // A missing echo right after a close reading is usually a dropout, not open space: keep the last real reading
  // for HOLD_NEAR_MS, so the car does not speed up for a moment while closing in.
  static uint8_t lastReal = 255, prevReal = 255; static uint32_t lastRealMs;
  if (d < 255) { if (d != lastReal) prevReal = lastReal; lastReal = d; lastRealMs = now; }
  else if (HOLD_NEAR_MS && lastReal < SLOW_CM && now - lastRealMs < HOLD_NEAR_MS) d = lastReal;
  *l = *r = 0;
  switch (g_obst.state) {
  case OBS_CRUISE:
    // Too close, for NEAR_CONFIRM_MS: one false short echo (motor noise) does not start a turn.
    // A reading that continues a steady approach is acted on at once; only a sudden jump closer waits for a second one.
    if (d < TURN_CM) {
      if (!nearSince) { nearSince = now ? now : 1; nearJump = JUMP_CM == 0 || prevReal == 255 || prevReal > d + JUMP_CM; }
    } else nearSince = 0;
    if (nearSince && (!nearJump || (int32_t)(now - nearSince) >= NEAR_CONFIRM_MS)) {
      // Corners: if obstacles keep coming, keep turning the same way instead of wiggling back and forth.
      if (now - lastAvoidEnd > SAME_DIR_MS) g_obst.turnDir = -g_obst.turnDir;
      nearSince = 0; wedgeSince = 0;
      backsLeft = 2; retriesLeft = GIVEUP_RETRIES;
      g_obst.reason = OBS_WHY_CLOSE;
      enter(OBS_BRAKE, now);
      return;
    }
    // Wedged: the side of the car caught on something the beam cannot see (a box corner, a chair leg), so the car
    // pushes while the distance ahead stays the same. No wheel sensors, so this is the only sign. "Nothing in
    // range" (255) can't tell, so it doesn't count.
    if (WEDGE_MS && inState > 500 && d < 255) {
      if (!wedgeSince || d < wedgeLo || d > wedgeHi) { wedgeSince = now ? now : 1; wedgeLo = d - WEDGE_CM; wedgeHi = d + WEDGE_CM; }
      else if (now - wedgeSince >= WEDGE_MS) {
        g_obst.wedges++;
        g_obst.reason = OBS_WHY_WEDGED;
        wedgeSince = 0;
        if (now - lastAvoidEnd > SAME_DIR_MS) g_obst.turnDir = -g_obst.turnDir;
        backsLeft = 2; retriesLeft = GIVEUP_RETRIES;
        enter(OBS_BACK, now);                  // back off first: it is touching something
        return;
      }
    } else if (d == 255) wedgeSince = 0;
    // Quicker after a close reading: on open floor, hearing nothing for a while is normal (nothing within 2.5 m).
    if (d == 255) { if (!noEchoSince) { noEchoSince = now ? now : 1; noEchoNear = lastReal < NOECHO_NEAR_CM; } }
    else noEchoSince = 0;
    if (NOECHO_MS && noEchoSince && now - noEchoSince >= (noEchoNear ? NOECHO_MS : NOECHO_FAR_MS)) {
      g_obst.wedges++;
      g_obst.reason = OBS_WHY_NOECHO;
      noEchoSince = 0;
      if (now - lastAvoidEnd > SAME_DIR_MS) g_obst.turnDir = -g_obst.turnDir;
      backsLeft = 2; retriesLeft = GIVEUP_RETRIES;
      enter(OBS_BACK, now);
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
      else { clearSince = 0; nearSince = 0; wedgeSince = 0; enter(OBS_TURN, now); }
    }
    return;

  case OBS_BACK:
    *l = *r = -BACK_SPEED;
    if (inState >= BACK_MS) { clearSince = 0; nearSince = 0; wedgeSince = 0; enter(OBS_TURN, now); }
    return;

  case OBS_TURN:
    *l = TURN_SPEED * g_obst.turnDir;        // turnDir +1: left wheel forward, right back = spin right
    *r = -TURN_SPEED * g_obst.turnDir;
    if (d >= CLEAR_CM) {
      if (!clearSince) clearSince = now;
      if (now - clearSince >= CLEAR_HOLD_MS + TURN_EXTRA_MS) {
        g_obst.avoids++;
        lastAvoidEnd = now;
        wedgeSince = 0; noEchoSince = 0; nearSince = 0;
        enter(OBS_CRUISE, now);
      }
    } else {
      clearSince = 0;
    }
    // Spin blocked (the car's side against something): the distance stops changing, as it never does while turning.
    if (SPIN_WEDGE && WEDGE_MS && d < 255) {
      if (!wedgeSince || d < wedgeLo || d > wedgeHi) { wedgeSince = now ? now : 1; wedgeLo = d - WEDGE_CM; wedgeHi = d + WEDGE_CM; }
      else if (now - wedgeSince >= WEDGE_MS && backsLeft) {
        backsLeft--; wedgeSince = 0; g_obst.wedges++;
        g_obst.turnDir = -g_obst.turnDir;      // that way is blocked: try the other one
        enter(OBS_BACK, now);
        return;
      }
    } else if (d == 255) wedgeSince = 0;
    if (inState >= TURN_MAX_MS) {
      // No gap after a full spin or more: back off and look again (the car may be stuck in a corner), then give up.
      if (retriesLeft) { retriesLeft--; backsLeft = 2; g_obst.turnDir = -g_obst.turnDir; enter(OBS_BACK, now); }
      else enter(OBS_STUCK, now);
    }
    return;

  default:                                   // OBS_STUCK: stay stopped until the mode is chosen again
    return;
  }
}
