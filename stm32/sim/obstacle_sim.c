// Host simulation of stm32/src/obstacle.c (Avoid mode): the car roams a room with boxes.
// Room 3.0 x 2.5 m, three boxes, one chair-leg-like thin post. Car: circle r 0.11 m around a point 0.05 m ahead of
// the wheel axle, wheel base 0.13 m, ultrasonic 0.14 m ahead of the axle.
// Motors (as the 2026-12-17 sweep found): no motion under |300|, 0.5 m/s per wheel at 1000, 80 ms lag.
// Ultrasonic: one reading per 60 ms, cone +-12 deg, 2.5 m range; a surface only echoes if the beam meets it within
// 40 deg of square-on (shallow walls reflect the sound away: "nothing in range"); +-1 cm noise; 3 % of readings are
// a random false short echo (motor noise; seen on the car), 3 % no echo.
// Prints a summary for many random starts. Run from stm32/:
//   cc -O2 -Isrc sim/obstacle_sim.c src/obstacle.c -lm -o .pio/obstacle_sim && .pio/obstacle_sim
// Tuning can be overridden for experiments: add e.g. -DTURN_CM=35 -DCLEAR_CM=80 to the cc line.
// Env: SEED=n (other random starts), VMAX=m/s (wheel speed at full, default 0.5), WHY=1 (say where it got stuck).
// Any argument: print a trace of the first run.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "obstacle.h"

#define PI 3.14159265
#define ROOM_W 3.0
#define ROOM_H 2.5
#define CAR_R 0.11
#define CAR_OFF 0.05
#define SONAR_OFF 0.14

typedef struct { double x0, y0, x1, y1; } Box;
static const Box BOXES[] = {
  {0.9, 0.7, 1.3, 1.0},     // box
  {2.0, 1.5, 2.4, 2.1},     // box
  {0.3, 1.8, 0.7, 2.0},     // low cabinet
  {1.9, 0.5, 1.93, 0.53},   // thin post (chair leg): small target, easy to miss
};
#define NBOX (int)(sizeof BOXES / sizeof BOXES[0])

static double frand(void) { return rand() / (double)RAND_MAX; }

// Ray from (x,y) along heading th (0 = +y, clockwise +). Returns hit distance and the angle between the ray and the
// surface normal (0 = square-on), or 99 for no hit.
static double rayHit(double x, double y, double th, double *inc) {
  double dx = sin(th), dy = cos(th), best = 99;
  *inc = 0;
  // walls + boxes as axis-aligned segments
  double segs[64][5]; int n = 0;   // x0 y0 x1 y1 vertical?
  #define SEG(a, b, c, d) do { segs[n][0] = a; segs[n][1] = b; segs[n][2] = c; segs[n][3] = d; segs[n][4] = (a == c); n++; } while (0)
  SEG(0, 0, ROOM_W, 0); SEG(0, ROOM_H, ROOM_W, ROOM_H); SEG(0, 0, 0, ROOM_H); SEG(ROOM_W, 0, ROOM_W, ROOM_H);
  for (int i = 0; i < NBOX; i++) {
    const Box *b = &BOXES[i];
    SEG(b->x0, b->y0, b->x1, b->y0); SEG(b->x0, b->y1, b->x1, b->y1);
    SEG(b->x0, b->y0, b->x0, b->y1); SEG(b->x1, b->y0, b->x1, b->y1);
  }
  for (int i = 0; i < n; i++) {
    double t, other;
    if (segs[i][4]) {                // vertical x = c
      if (fabs(dx) < 1e-9) continue;
      t = (segs[i][0] - x) / dx; other = y + t * dy;
      if (t <= 0 || other < fmin(segs[i][1], segs[i][3]) || other > fmax(segs[i][1], segs[i][3])) continue;
      if (t < best) { best = t; *inc = acos(fabs(dx)); }
    } else {                         // horizontal y = c
      if (fabs(dy) < 1e-9) continue;
      t = (segs[i][1] - y) / dy; other = x + t * dx;
      if (t <= 0 || other < fmin(segs[i][0], segs[i][2]) || other > fmax(segs[i][0], segs[i][2])) continue;
      if (t < best) { best = t; *inc = acos(fabs(dy)); }
    }
  }
  return best;
}

static int sonar(double x, double y, double th) {
  double sx = x + SONAR_OFF * sin(th), sy = y + SONAR_OFF * cos(th);
  double r = frand();
  if (r < 0.03) return 5 + rand() % 25;          // false short echo
  if (r < 0.06) return 255;                      // no echo
  double best = 99;
  for (double a = -12; a <= 12; a += 1.5) {
    double inc, d = rayHit(sx, sy, th + a * PI / 180, &inc);
    if (d < 99 && inc * 180 / PI < 40 && d < best) best = d;
  }
  if (best > 2.5) return 255;
  int cm = (int)lround(best * 100 + (frand() * 2 - 1));
  return cm < 2 ? 2 : cm > 254 ? 255 : cm;
}

static int collides(double x, double y, double th) {
  double cx = x + CAR_OFF * sin(th), cy = y + CAR_OFF * cos(th);
  if (cx < CAR_R || cy < CAR_R || cx > ROOM_W - CAR_R || cy > ROOM_H - CAR_R) return 1;
  for (int i = 0; i < NBOX; i++) {
    const Box *b = &BOXES[i];
    double nx = fmax(b->x0, fmin(cx, b->x1)), ny = fmax(b->y0, fmin(cy, b->y1));
    if (hypot(cx - nx, cy - ny) < CAR_R) return 1;
  }
  return 0;
}

static int32_t slew(int32_t cur, int32_t target, int32_t step) {
  int32_t ac = abs(cur), at = abs(target);
  if ((cur >= 0) == (target >= 0) && at <= ac) return target;
  if (target > cur + step) return cur + step;
  if (target < cur - step) return cur - step;
  return target;
}
static double wheel(double v, int32_t u, double dt) {
  static double vmax = -1; if (vmax < 0) vmax = getenv("VMAX") ? atof(getenv("VMAX")) : 0.5;   // m/s per wheel at 1000
  double goal = abs(u) < 300 ? 0 : u / 1000.0 * vmax;
  return v + (goal - v) * fmin(1, dt / 0.08);
}

int main(int argc, char **argv) {
  const int RUNS = 60, SECS = 90;
  int bumps = 0, stuck = 0, avoids = 0, wedged = 0;
  double pushing = 0;
  double dist = 0, cover = 0;
  srand(getenv("SEED") ? atoi(getenv("SEED")) : 7);
  for (int run = 0; run < RUNS; run++) {
    double x, y, th;
    do { x = 0.2 + frand() * (ROOM_W - 0.4); y = 0.2 + frand() * (ROOM_H - 0.4); th = frand() * 2 * PI; } while (collides(x, y, th));
    double vl = 0, vr = 0;
    int32_t cl = 0, cr = 0, l = 0, r = 0;
    int d = 255, inBump = 0, wasStuck = 0, wedgedRun = 0;
    double stillFor = 0;
    static unsigned char seen[60][50];
    for (int i = 0; i < 60; i++) for (int j = 0; j < 50; j++) seen[i][j] = 0;
    obstacleReset(0);
    for (uint32_t ms = 0; ms < SECS * 1000u; ms++) {
      const double dt = 0.001;
      if (ms % 60 == 0) d = sonar(x, y, th);
      obstacleStep(ms, (uint8_t)d, &l, &r);
      if (g_obst.state == OBS_STUCK) {             // the real car waits for the mode to be chosen again
        if (!wasStuck) { stuck++; wasStuck = 1; }
        l = r = 0;
        if (ms % 1000 == 0) { obstacleReset(ms); wasStuck = 0; }   // the driver presses Avoid again
      }
      if (l == 0 && r == 0) { cl = cr = 0; } else { cl = slew(cl, l, 5); cr = slew(cr, r, 5); }
      vl = wheel(vl, cl, dt); vr = wheel(vr, cr, dt);
      double v = (vl + vr) / 2, w = (vl - vr) / 0.13;   // w + = clockwise
      double nth = th + w * dt, nx = x + v * sin(th) * dt, ny = y + v * cos(th) * dt;
      if (!collides(nx, ny, nth)) { x = nx; y = ny; th = nth; dist += fabs(v) * dt; inBump = 0; stillFor = 0; }
      else if (!collides(x, y, nth)) { th = nth; if (!inBump && fabs(v) > 0.02) { bumps++; inBump = 1; } }
      else { if (!inBump && (fabs(v) > 0.02 || fabs(w) > 0.1)) { bumps++; inBump = 1; } }
      if (inBump && (l || r)) { stillFor += dt; pushing += dt; } else stillFor = 0;
      if (stillFor > 3 && !wedgedRun) {          // pushing against something for 3 s
        wedgedRun = 1;
        if (getenv("WHY")) printf("wedged run %2d t %5.1f: state %d d %3d L %4d R %4d x %.2f y %.2f th %3.0f\n", run, ms / 1000.0,
                                  g_obst.state, d, l, r, x, y, fmod(th * 180 / PI + 3600, 360));
      }
      for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) {   // car footprint, about 20 cm wide
        int gx = (int)(x / 0.05) + i, gy = (int)(y / 0.05) + j;
        if (gx >= 0 && gx < 60 && gy >= 0 && gy < 50) seen[gx][gy] = 1;
      }
      if (argc > 1 && run == 0 && ms % 100 == 0)
        printf("t %5.1f  x %.2f y %.2f th %4.0f  d %3d  st %d  L %4d R %4d%s\n", ms / 1000.0, x, y,
               fmod(th * 180 / PI + 3600, 360), d, g_obst.state, l, r, inBump ? "  BUMP" : "");
    }
    avoids += g_obst.avoids;
    wedged += wedgedRun;
    int c = 0; for (int i = 0; i < 60; i++) for (int j = 0; j < 50; j++) c += seen[i][j];
    cover += c / (60.0 * 50.0);
  }
  double mins = RUNS * SECS / 60.0;
  printf("%d runs x %d s: bumps %.2f/min, pushing %4.1f%% of the time, stuck 3 s+ in %2d runs, gave up %.2f/min, avoids %4.1f/min, %.1f m/min, room covered %.0f%%\n",
         RUNS, SECS, bumps / mins, pushing / (RUNS * SECS) * 100, wedged, stuck / mins, avoids / mins, dist / mins, cover / RUNS * 100);
  return 0;
}
