#include "linefollow.h"

// ---- tuning (speeds -1000..1000). Starting values: the wheels start turning at about 300 ----
#define LF_BASE        520   // Line mode speed on a straight line
#define LF_SLOW         60   // % of speed taken off when the line is under an edge sensor (pos +-100)
#define LF_SEARCH_SPEED 450  // line lost: spin toward the side it was last seen
#define LF_SEARCH_MS  1500   //   for up to this long, then stop and wait
#define LF_GAP_MS      300   // lost while centred (a gap in the line): keep going straight this long
#define LF_BLACK_MS    400   // all black longer than this: not a crossing line, stop (lifted / sensor too high)
#define LF_STOP_CM      20   // ultrasonic: stop with anything this close in front

LineFollowState g_lf __attribute__((used));
static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }
static int32_t lim(int32_t v, int32_t m) { return v > m ? m : v < -m ? -m : v; }

int lineposition(uint8_t bits, int32_t *pos) {
  static const int8_t W[5] = {-100, -50, 0, 50, 100};
  bits &= 0x1F;
  if (bits == 0) return -1;
  if (bits == 0x1F) return -2;
  int32_t sum = 0, n = 0;
  for (int i = 0; i < 5; i++) if (bits & (1u << i)) { sum += W[i]; n++; }
  *pos = sum / n;
  return 0;
}

void lineMix(int32_t pos, int32_t base, int32_t *left, int32_t *right) {
  int32_t fwd = base * (100 - LF_SLOW * iabs(pos) / 100) / 100;
  int32_t turn = base * pos / 100;           // + = line to the right: turn right (left wheel faster)
  *left = lim(fwd + turn, 1000);
  *right = lim(fwd - turn, 1000);
}

void lineFollowReset(uint32_t now) {
  g_lf.state = LF_WAIT;                      // until the line is under the sensor
  g_lf.pos = 0;
  g_lf.seenMs = now - LF_SEARCH_MS - 1;
  g_lf.blackMs = 0;
}

void lineFollowStep(uint32_t now, uint8_t bits, uint8_t distCm, int32_t *left, int32_t *right, int *blocked) {
  int32_t pos = 0;
  int r = lineposition(bits, &pos);
  *left = *right = 0;
  *blocked = 0;

  if (r == -2) {                             // all black: a line across the track, or lifted / mounted too high
    if (!g_lf.blackMs) g_lf.blackMs = now ? now : 1;
    if (now - g_lf.blackMs > LF_BLACK_MS) { g_lf.state = LF_BLACK; return; }
    if (g_lf.state == LF_BLACK || g_lf.state == LF_WAIT) return;
    pos = 0;                                 // short: drive straight across it
  } else {
    g_lf.blackMs = 0;
  }

  if (r == 0 || r == -2) {
    if (r == 0) { g_lf.pos = pos; g_lf.seenMs = now; }
    g_lf.state = LF_FOLLOW;
    if (distCm < LF_STOP_CM) { *blocked = 1; return; }   // something on the track: wait for it to go
    lineMix(pos, LF_BASE, left, right);
    return;
  }

  // r == -1: no sensor sees the line
  uint32_t gone = now - g_lf.seenMs;
  if (g_lf.state == LF_WAIT || g_lf.state == LF_BLACK || gone > LF_SEARCH_MS) { g_lf.state = LF_WAIT; return; }
  if (iabs(g_lf.pos) < 50) {                 // lost while centred: a gap, or the line ended
    if (gone > LF_GAP_MS) { g_lf.state = LF_WAIT; return; }
    g_lf.state = LF_SEARCH;
    if (distCm < LF_STOP_CM) { *blocked = 1; return; }
    lineMix(0, LF_BASE, left, right);
    return;
  }
  g_lf.state = LF_SEARCH;                    // ran off a curve: spin back toward that side
  int32_t s = g_lf.pos > 0 ? LF_SEARCH_SPEED : -LF_SEARCH_SPEED;
  *left = s; *right = -s;
}
