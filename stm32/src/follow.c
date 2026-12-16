#include "follow.h"

// ---- tuning (speeds -1000..1000) ----
#define SIZE_SET       64    // band size at the follow distance (the T-SIMCam scales target_size so)
#define SIZE_BAND       5    // within this under SIZE_SET: close enough, stand still. Bigger than SIZE_SET: stand still too
#define KD             22    // forward speed per size unit missing: 32 under (twice as far away) -> 700
#define FWD_MAX       700
#define FWD_MIN       380    // TT motors may not turn below this (confirm with the speed sweep)
#define KT              3    // steering while driving: x 50 -> outer wheel 150 faster (camera lag: higher swings)
#define TURN_MAX      450
#define X_DEAD_MOVING   6    // driving: ignore offsets smaller than this
#define X_DEAD_STILL   18    // standing: only correct bigger offsets ...
#define X_PULSE_MAX    45    // ... in pulses up to this offset, continuous spin beyond
#define SPIN_SPEED    420    // turning on the spot
#define PULSE_ON_MS    70    // pulse: on 70 ms of every 200 ms. The camera image is about 100 ms behind, so a
#define PULSE_PERIOD  200    //   continuous slow spin would swing past the band and back (oscillation)
#define STOP_CM        35    // ultrasonic: no forward driving with anything closer (the person, or anything else)
#define HOLD_MS       300    // band missing this long: keep the last command (the tracker drops the odd frame)
#define SEARCH_MS    3000    // then spin toward where it was last seen for up to this long
#define SEARCH_SPEED  420
#define NEAR_SIZE      96    // lost while this big (very close, probably walked past the camera): don't search
#define CENTRE_X       15    // lost while this central (covered or turned away): don't search either

FollowState g_follow __attribute__((used));
static int32_t holdL, holdR;

static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }
static int32_t sgn(int32_t v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static int32_t lim(int32_t v, int32_t m) { return v > m ? m : v < -m ? -m : v; }

void followReset(uint32_t now) {
  g_follow.state = FOL_WAIT;     // until the band is seen
  g_follow.lastX = 0;
  g_follow.lastSize = 0;
  g_follow.seenMs = now - HOLD_MS - SEARCH_MS - 1;
  g_follow.fwd = g_follow.turn = 0;
  holdL = holdR = 0;
}

void followStep(uint32_t now, int seen, int8_t x, uint8_t size, uint8_t distCm,
                int32_t *left, int32_t *right, int *blocked) {
  int32_t fwd = 0, turn = 0;
  *blocked = 0;

  if (seen) {
    g_follow.state = FOL_FOLLOW;
    g_follow.lastX = x;
    g_follow.lastSize = size;
    g_follow.seenMs = now;

    // Distance: drive closer while the band looks too small. Never backwards.
    int32_t missing = SIZE_SET - (int32_t)size;
    if (missing > SIZE_BAND) {
      fwd = missing * KD;
      if (fwd > FWD_MAX) fwd = FWD_MAX;
      if (fwd < FWD_MIN) fwd = FWD_MIN;
    }
    // Far off to the side: turn first, then drive (forward fades out from |x| 50 to 100).
    int32_t ax = iabs(x);
    if (fwd && ax > 50) {
      fwd = fwd * (100 - ax) / 50;
      if (fwd < FWD_MIN) fwd = 0;
    }
    if (fwd && distCm < STOP_CM) { fwd = 0; *blocked = 1; }

    int32_t l = 0, r = 0;
    if (fwd) {                                   // driving: steer smoothly
      int32_t t = ax > X_DEAD_MOVING ? lim(KT * x, TURN_MAX) : 0;   // + = turn right
      // Steer by speeding up the outer wheel. Slowing the inner one would push it into the range where a TT
      // motor stalls: it stops dead, the car pivots far too sharply and weaves (seen in the simulation).
      int32_t outer = fwd + iabs(t), inner = fwd;
      if (outer > 1000) { inner -= outer - 1000; outer = 1000; if (inner < FWD_MIN) inner = FWD_MIN; }
      l = t > 0 ? outer : inner;
      r = t > 0 ? inner : outer;
      turn = (l - r) / 2;
    } else if (ax > X_PULSE_MAX) {               // standing, band far off-centre: spin
      turn = sgn(x) * SPIN_SPEED;
    } else if (ax > X_DEAD_STILL) {              // standing, a bit off-centre: short pulses
      turn = (now % PULSE_PERIOD) < PULSE_ON_MS ? sgn(x) * SPIN_SPEED : 0;
    }
    if (!fwd) { l = turn; r = -turn; }           // standing: spin on the spot
    holdL = l; holdR = r;
    *left = l; *right = r;
  } else {
    uint32_t gone = now - g_follow.seenMs;
    if (gone < HOLD_MS && g_follow.state == FOL_FOLLOW) {    // brief dropout: carry on
      if (holdL + holdR > 0 && distCm < STOP_CM) {            //   but not forward into something
        holdL = holdR = 0; *blocked = 1;
      }
      *left = holdL; *right = holdR;
      fwd = (holdL + holdR) / 2; turn = (holdL - holdR) / 2;
    } else if (gone < HOLD_MS + SEARCH_MS && g_follow.state != FOL_WAIT &&
               g_follow.lastSize < NEAR_SIZE && iabs(g_follow.lastX) >= CENTRE_X) {
      g_follow.state = FOL_SEARCH;                            // look where it went
      turn = sgn(g_follow.lastX) * SEARCH_SPEED;
      *left = turn; *right = -turn;
    } else {
      g_follow.state = FOL_WAIT;                              // stop and wait for the band
      *left = *right = 0;
    }
    if (g_follow.state != FOL_FOLLOW) holdL = holdR = 0;
  }
  g_follow.fwd = fwd;
  g_follow.turn = turn;
}
