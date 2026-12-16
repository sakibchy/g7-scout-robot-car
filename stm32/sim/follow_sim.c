// Host simulation of stm32/src/follow.c: a car following a person with a band.
// Model: camera HFOV 66 deg, result 100 ms late, link frames every 50 ms; ultrasonic sees the person within +-15 deg;
// motors stall under |350|, first-order lag 80 ms, 0.5 m/s per wheel at 1000; wheel base 0.13 m.
// Slew like main.c (10 per ms). Prints a summary per scenario; any argument prints a trace of the dart scenario.
// Run from stm32/:  cc -O2 -Isrc sim/follow_sim.c src/follow.c -lm -o .pio/follow_sim && .pio/follow_sim
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "follow.h"

#define PI 3.14159265
static double D0 = 0.7;            // follow distance (size 64 here)

typedef struct { double px, py, cx, cy, th, vl, vr; } World;  // th: heading, 0 = +y, positive = clockwise (right)

static void observe(const World *w, int *seen, int *x, int *size, int *dist) {
  double dx = w->px - w->cx, dy = w->py - w->cy, d = hypot(dx, dy);
  double ang = atan2(dx, dy) - w->th;                  // + = person to the right
  while (ang > PI) ang -= 2 * PI;
  while (ang < -PI) ang += 2 * PI;
  double deg = ang * 180 / PI;
  double s = 64 * D0 / d;
  *seen = fabs(deg) < 33 && s >= 11;
  *x = (int)lround(fmax(-100, fmin(100, deg / 33 * 100)));
  *size = (int)fmin(255, s);
  *dist = (fabs(deg) < 15 && d < 2.5) ? (int)(d * 100) : 255;
}

static int32_t slew(int32_t cur, int32_t target, int32_t step) {
  int32_t ac = abs(cur), at = abs(target);
  if ((cur >= 0) == (target >= 0) && at <= ac) return target;
  if (target > cur + step) return cur + step;
  if (target < cur - step) return cur - step;
  return target;
}

static double wheel(double v, int32_t u, double dt) {
  double goal = abs(u) < 350 ? 0 : u / 1000.0 * 0.5;
  return v + (goal - v) * fmin(1, dt / 0.08);
}

typedef void (*Walker)(World *w, double t, double dt);
static void stand(World *w, double t, double dt) { (void)w; (void)t; (void)dt; }
static void walkAway(World *w, double t, double dt) { if (t < 6) w->py += 0.3 * dt; }
static void sideStep(World *w, double t, double dt) { if (t > 3 && t < 6) w->px += 0.5 * dt; }
static void dartRight(World *w, double t, double dt) { if (t > 3 && t < 3.3) w->px += 4.0 * dt; }
static int BOX;
static void comeClose(World *w, double t, double dt) { if (t > 3 && t < 3.8) w->py -= 0.5 * dt; }

static int TRACE;
static void run(const char *name, World w, Walker walk, double secs, double dropRate, int coverAt) {
  int32_t l = 0, r = 0, cl = 0, cr = 0;
  int seen = 0, x = 0, size = 0, dist = 255;
  int qSeen[8] = {0}, qX[8] = {0}, qS[8] = {0}, qi = 0;  // 100 ms of camera delay = 2 frames
  int turnFlips = 0, lastTurnSign = 0, searchMs = 0, blockedMs = 0, waitMs = 0;
  double minD = 99, dt = 0.001, cy3 = 0;
  followReset(0);
  srand(1);
  for (uint32_t ms = 0; ms < secs * 1000; ms++) {
    double t = ms / 1000.0;
    walk(&w, t, dt);
    if (ms == 3000) cy3 = w.cy;
    if (ms % 50 == 0) {                                  // new link frame, camera result from 100 ms ago
      int s, xx, sz, d;
      observe(&w, &s, &xx, &sz, &d);
      if (coverAt && t > coverAt && t < coverAt + 5) s = 0;  // band covered
      if ((double)rand() / RAND_MAX < dropRate) s = 0;
      qSeen[qi] = s; qX[qi] = xx; qS[qi] = sz; qi = (qi + 1) % 3;
      seen = qSeen[qi]; x = qX[qi]; size = qS[qi]; dist = d;
      if (BOX && t > 2) { double boxDist = 1.2 - w.cy; dist = boxDist < 2.5 ? (int)(boxDist * 100) : 255; }   // oldest of 3 = 100 ms late (sonar is fresh)
    }
    int blocked;
    followStep(ms, seen, seen ? x : 0, seen ? size : 0, dist, &l, &r, &blocked);
    cl = slew(cl, l, 10); cr = slew(cr, r, 10);
    w.vl = wheel(w.vl, cl, dt); w.vr = wheel(w.vr, cr, dt);
    double v = (w.vl + w.vr) / 2, om = (w.vl - w.vr) / 0.13;
    w.th += om * dt; w.cx += v * sin(w.th) * dt; w.cy += v * cos(w.th) * dt;
    double d = hypot(w.px - w.cx, w.py - w.cy); if (d < minD) minD = d;
    if (t > secs - 3) {                                   // last 3 s: settled?
      int ts = (l - r) > 0 ? 1 : (l - r) < 0 ? -1 : 0;
      if (ts && lastTurnSign && ts != lastTurnSign) turnFlips++;
      if (ts) lastTurnSign = ts;
    }
    if (TRACE && ms % 100 == 0) { int s2, x2, z2, d2; observe(&w, &s2, &x2, &z2, &d2);
      printf("t %5.1f true x %+4d sz %3d | seen %d x %+4d | st %u cmd L %5d R %5d | wheels %.2f %.2f\n", t, x2, z2, seen, x, (unsigned)g_follow.state, l, r, w.vl, w.vr); }
    if (g_follow.state == FOL_SEARCH) searchMs++;
    if (g_follow.state == FOL_WAIT) waitMs++;
    if (blocked) blockedMs++;
  }
  int s, xx, sz, d; observe(&w, &s, &xx, &sz, &d);
  printf("car moved %+.2f m after 3 s | ", w.cy - cy3); printf("%-34s end: dist %.2f m, x %+4d, seen %d | closest %.2f m | turn flips last 3 s %d | search %4d ms  wait %5d ms  blocked %4d ms\n",
         name, hypot(w.px - w.cx, w.py - w.cy), xx, s, minD, turnFlips, searchMs, waitMs, blockedMs);
}

int main(int argc, char **argv) {
  (void)argv;
  if (argc > 1) { TRACE = 1; World w = {0}; w.py = 1.0; run("darts", w, dartRight, 5, 0, 0); return 0; }
  World base = {0};
  World w;
  w = base; w.px = 0.35; w.py = 2.0; run("standing 2 m ahead, 10 deg right", w, stand, 12, 0, 0);
  w = base; w.px = -0.9; w.py = 1.2; run("standing 1.5 m, 37 deg left (unseen)", w, stand, 12, 0, 0);
  w = base; w.px = -0.55; w.py = 1.2; run("standing 1.3 m, 25 deg left", w, stand, 12, 0, 0);
  w = base; w.py = 1.0; run("walks away 0.3 m/s for 6 s", w, walkAway, 16, 0, 0);
  w = base; w.py = 1.0; run("walks away, 15% frames dropped", w, walkAway, 16, 0.15, 0);
  w = base; w.py = 1.0; run("side-steps right 1.5 m", w, sideStep, 14, 0, 0);
  w = base; w.py = 1.0; run("comes close (to 0.3 m)", w, comeClose, 10, 0, 0);
  w = base; w.py = 1.5; run("band covered at 4 s (5 s)", w, walkAway, 14, 0, 4);
  w = base; w.py = 1.0; run("darts right out of view", w, dartRight, 12, 0, 0);
  BOX = 1; w = base; w.py = 2.5; run("box 1.2 m ahead, person at 2.5 m", w, stand, 10, 0, 0); BOX = 0;
  return 0;
}
