// Host simulation of stm32/src/linefollow.c (Line mode): the car drives round taped tracks.
// Car (as in obstacle_sim.c): wheel base 0.13 m, motors with no motion under |300|, 0.5 m/s per wheel at 1000,
// 80 ms lag. Line sensor: 5 spots 15 mm apart on a bar SENSOR_OFF ahead of the wheel axle (caster at the front).
// A spot reads black when it is over the tape (18 mm wide). Sensor faults like the ones seen on the bench: the bar
// rocks and reads all black for a few ms now and then; single spots flicker at the tape edge.
// Tracks: an oval (curves r 0.30 m), a tight oval (r 0.15 m), a square with rounded 90-degree corners (r 0.05 m),
// and an S-bend loop. Prints per track: distance covered along the tape in 60 s, laps, times the line was lost
// and how long the car stood still having given up.
// Run from stm32/:
//   cc -O2 -Isrc sim/line_sim.c src/linefollow.c -lm -o .pio/line_sim && .pio/line_sim
// Env: SEED=n, VMAX=m/s at 1000 (default 0.5), OFF=m sensor ahead of the axle (default 0.10), STALL=n (wheels stop
// under this, default 300), MIRROR=1 (sensor fitted the other way round), NOISE=p (each spot flips with chance p per
// ms), NODEB=1 (skip the sensor filter, as before 2026-12-19), RUNS=1 (print every run). Any argument: trace of the first run (second argument: track number).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "linefollow.h"

#define PI 3.14159265
#define WB 0.13
#define TAPE_HALF 0.009
#define SPOT 0.015

static double frand(void) { return rand() / (double)RAND_MAX; }

// Track = dense polyline (closed). Built from straight and arc pieces.
#define MAXP 20000
static double TX[MAXP], TY[MAXP], TS[MAXP];
static int TN;
static double px, py, ph;   // pen
static void seg(double len) {
  for (double s = 0; s < len; s += 0.002) { TX[TN] = px; TY[TN] = py; TN++; px += 0.002 * sin(ph); py += 0.002 * cos(ph); }
}
static void arc(double r, double deg) {   // + = turn right
  double len = r * fabs(deg) * PI / 180, step = 0.002;
  for (double s = 0; s < len; s += step) {
    TX[TN] = px; TY[TN] = py; TN++;
    px += step * sin(ph); py += step * cos(ph);
    ph += (deg > 0 ? 1 : -1) * step / r;
  }
}
static void build(int which) {
  TN = 0; px = 0; py = 0; ph = 0;
  if (which == 0) { for (int i = 0; i < 2; i++) { seg(1.0); arc(0.30, 180); } }
  if (which == 1) { for (int i = 0; i < 2; i++) { seg(0.6); arc(0.15, 180); } }
  if (which == 2) { for (int i = 0; i < 4; i++) { seg(0.8); arc(0.05, 90); } }
  if (which == 3) { seg(0.5); arc(0.25, 90); arc(0.25, -90); arc(0.25, 180); seg(0.5); arc(0.25, 90); arc(0.25, -90);
                    arc(0.25, 180); }
  double s = 0;
  for (int i = 0; i < TN; i++) { TS[i] = s; int j = (i + 1) % TN; s += hypot(TX[j] - TX[i], TY[j] - TY[i]); }
}
static const char *TRACK[] = {"oval r30", "tight oval r15", "square, 90-deg corners", "S-bends r25"};

static int nearest(double x, double y, int hint, double *d) {   // search near the last index (track can cross itself)
  int best = hint; double bd = 1e9;
  for (int k = -400; k <= 400; k++) {
    int i = ((hint + k) % TN + TN) % TN;
    double dd = hypot(TX[i] - x, TY[i] - y);
    if (dd < bd) { bd = dd; best = i; }
  }
  *d = bd; return best;
}
static int onTape(double x, double y, int hint) {   // flickers within 2 mm of the tape edge
  double d; nearest(x, y, hint, &d);
  if (fabs(d - TAPE_HALF) < 0.002) return frand() < 0.5;
  return d < TAPE_HALF;
}

static int32_t slew(int32_t cur, int32_t target, int32_t step) {
  int32_t ac = abs(cur), at = abs(target);
  if ((cur >= 0) == (target >= 0) && at <= ac) return target;
  if (target > cur + step) return cur + step;
  if (target < cur - step) return cur - step;
  return target;
}
static double vmax = 0.5, off = 0.10, noise = 0;
static int stall = 300, mirror = 0;
static double wheel(double v, int32_t u, double dt) {
  double goal = abs(u) < stall ? 0 : u / 1000.0 * vmax;
  return v + (goal - v) * fmin(1, dt / 0.08);
}

int main(int argc, char **argv) {
  if (getenv("VMAX")) vmax = atof(getenv("VMAX"));
  if (getenv("OFF")) off = atof(getenv("OFF"));
  if (getenv("STALL")) stall = atoi(getenv("STALL"));
  if (getenv("MIRROR")) mirror = atoi(getenv("MIRROR"));
  if (getenv("NOISE")) noise = atof(getenv("NOISE"));
  int seed = getenv("SEED") ? atoi(getenv("SEED")) : 1;
  const double SECS = 60, dt = 0.001;
  const int RUNS = 5;
  double totalAll = 0; int givesAll = 0;
  for (int tr = 0; tr < 4; tr++) {
    build(tr);
    double len = TS[TN - 1];
    double sumDist = 0; int sumLost = 0, gaveUp = 0;
    for (int run = 0; run < RUNS; run++) {
      srand(seed * 100 + tr * 10 + run);
      // start on the tape, axle 0.1 m along, slightly off and askew
      int i0 = 50;
      double h0 = atan2(TX[i0 + 1] - TX[i0], TY[i0 + 1] - TY[i0]);
      double th = h0 + (frand() - 0.5) * 0.2;
      double sx = TX[i0] + (frand() - 0.5) * 0.01, sy = TY[i0] + (frand() - 0.5) * 0.01;
      double x = sx - off * sin(th), y = sy - off * cos(th);   // axle behind the sensor
      double vl = 0, vr = 0;
      int32_t cl = 0, cr = 0, l = 0, r = 0; int blk;
      int hint = i0, lastIdx = i0, laps = 0, wasLost = 0, lost = 0;
      double along = 0, idle = 0, rockUntil = 0;
      lineFollowReset(0);
      for (double t = 0; t < SECS; t += dt) {
        uint32_t ms = (uint32_t)(t * 1000) + 1;
        double bx = x + off * sin(th), by = y + off * cos(th);
        int h; double dd; hint = nearest(bx, by, hint, &dd); h = hint;
        uint8_t bits = 0;
        for (int k = 0; k < 5; k++) {
          double lat = (k - 2) * SPOT;                         // S1 left .. S5 right
          double qx = bx + lat * cos(th), qy = by - lat * sin(th);
          int b = onTape(qx, qy, h);
          if (frand() < noise) b = !b;                         // random flicker (sunlight, shiny floor)
          bits |= (uint8_t)(b << (mirror ? 4 - k : k));
        }
        if (t > rockUntil && frand() < 0.0007) rockUntil = t + 0.005 + frand() * 0.02;   // bar rocks: ~every 1.5 s
        if (t < rockUntil) bits = 0x1F;
        lineFollowStep(ms, getenv("NODEB") ? bits : lineDebounce(bits), 255, &l, &r, &blk);
        cl = slew(cl, l, 10); cr = slew(cr, r, 10);
        if (!l && !r) cl = cr = 0;
        vl = wheel(vl, cl, dt); vr = wheel(vr, cr, dt);
        double v = (vl + vr) / 2, w = (vl - vr) / WB;          // + w = turning right (clockwise)
        x += v * sin(th) * dt; y += v * cos(th) * dt; th += w * dt;
        int isLost = g_lf.state == LF_SEARCH || g_lf.state == LF_WAIT;   // count losses longer than 30 ms
        wasLost = isLost ? wasLost + 1 : 0;
        if (wasLost == 30) lost++;
        if (g_lf.state == LF_WAIT || g_lf.state == LF_BLACK) idle += dt;
        // progress along the tape (only while the sensor is near it)
        double ad; int ai = nearest(x + off * sin(th), y + off * cos(th), lastIdx, &ad);
        if (ad < 0.05) {
          double ds = TS[ai] - TS[lastIdx];
          if (ds < -len / 2) { ds += len; laps++; } else if (ds > len / 2) { ds -= len; laps--; }
          along += ds; lastIdx = ai;
        }
        if (argc > 1 && run == 0 && tr == (argc > 2 ? atoi(argv[2]) : 0) && ((int)(t * 1000)) % 50 == 0)
          printf("%6.2f s bits %c%c%c%c%c st %d pos %4d L %4d R %4d off %5.1f mm along %.2f\n", t,
                 bits & 1 ? '#' : '.', bits & 2 ? '#' : '.', bits & 4 ? '#' : '.', bits & 8 ? '#' : '.', bits & 16 ? '#' : '.',
                 g_lf.state, g_lf.pos, l, r, dd * 1000, along);
        if (g_lf.state == LF_WAIT && idle > 2) break;          // gave up: stays stopped
      }
      if (g_lf.state == LF_WAIT) gaveUp++;
      if (getenv("RUNS")) printf("  run %d: along %.2f m, laps %d, lost %d, idle %.1f s, end state %d\n", run, along, laps, lost, idle, g_lf.state);
      sumDist += along; sumLost += lost;
    }
    printf("%-24s %5.1f m in %2.0f s (%.2f m/s), lost %4.1f times/run, gave up %d of %d runs\n", TRACK[tr],
           sumDist / RUNS, SECS, sumDist / RUNS / SECS, sumLost / (double)RUNS, gaveUp, RUNS);
    totalAll += sumDist / RUNS; givesAll += gaveUp;
  }
  printf("total %.1f m, gave up %d\n", totalAll, givesAll);
  return 0;
}
