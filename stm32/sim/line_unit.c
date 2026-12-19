// Line mode logic on the laptop: positions, steering mix, lost line, gaps, all-black, obstacle.
// Run from stm32/:  cc -O2 -Wall -Isrc sim/line_unit.c src/linefollow.c -o .pio/line_unit && .pio/line_unit
#include <stdio.h>
#include "linefollow.h"
static const char *N[] = {"FOLLOW", "SEARCH", "WAIT", "BLACK"};
static int fails;
static void check(int ok, const char *what) { if (!ok) { fails++; printf("  FAIL: %s\n", what); } }
static void run(const char *name, uint8_t before, uint8_t after, uint32_t afterMs, uint8_t dist) {
  int32_t l = 0, r = 0; int b = 0;
  lineFollowReset(0);
  uint32_t t = 1;
  for (; t < 300; t++) lineFollowStep(t, before, 255, &l, &r, &b);
  printf("%-34s on %02X: %-6s L %4d R %4d |", name, before, N[g_lf.state], l, r);
  for (uint32_t s = 0; s < afterMs; s++, t++) {
    lineFollowStep(t, after, dist, &l, &r, &b);
    if (s == 100 || s == 350 || s == 1000 || s == afterMs - 1)
      printf(" %4u ms %02X: %-6s L %4d R %4d%s |", s, after, N[g_lf.state], l, r, b ? " blk" : "");
  }
  printf("\n");
}
int main(void) {
  printf("positions:");
  uint8_t pats[] = {0x01, 0x03, 0x02, 0x06, 0x04, 0x0C, 0x08, 0x18, 0x10};
  int32_t last = -101;
  for (unsigned i = 0; i < sizeof pats; i++) {
    int32_t p; lineposition(pats[i], &p); printf(" %02X=%d", pats[i], p);
    check(p > last, "position grows left to right"); last = p;
  }
  int32_t p; check(lineposition(0, &p) == -1, "none = -1"); check(lineposition(0x1F, &p) == -2, "all = -2");
  printf("\nmix (base 520):");
  for (int32_t q = -100; q <= 100; q += 50) { int32_t l, r; lineMix(q, 520, &l, &r); printf(" pos %4d: L %4d R %4d;", q, l, r);
    if (q > 0) check(l > r, "line right -> left wheel faster");
    if (q < 0) check(r > l, "line left -> right wheel faster");
  }
  printf("\n");
  run("centred, straight", 0x04, 0x04, 1200, 255);
  run("off the right edge (curve right)", 0x10, 0x00, 2000, 255);
  run("off the left edge", 0x01, 0x00, 2000, 255);
  run("lost while centred (gap/end)", 0x04, 0x00, 1200, 255);
  run("crossing line (all black, short)", 0x04, 0x1F, 200, 255);
  run("lifted (all black, long)", 0x04, 0x1F, 1200, 255);
  run("obstacle 15 cm on the line", 0x04, 0x04, 1200, 15);
  // the results that matter
  int32_t l, r; int b;
  lineFollowReset(0); for (uint32_t t = 1; t < 100; t++) lineFollowStep(t, 0x10, 255, &l, &r, &b);
  for (uint32_t t = 100; t < 500; t++) lineFollowStep(t, 0, 255, &l, &r, &b);
  check(g_lf.state == LF_SEARCH && l > 0 && r < 0, "lost to the right: spin right");
  for (uint32_t t = 500; t < 2000; t++) lineFollowStep(t, 0, 255, &l, &r, &b);
  check(g_lf.state == LF_WAIT && !l && !r, "gives up and stops");
  lineFollowStep(2000, 0x04, 255, &l, &r, &b);
  check(g_lf.state == LF_FOLLOW && l > 0 && r > 0, "put back on the line: drives again");
  lineFollowReset(0); for (uint32_t t = 1; t < 1000; t++) lineFollowStep(t, 0x1F, 255, &l, &r, &b);
  check(!l && !r, "started all black (lifted): never moves");
  lineFollowReset(0); for (uint32_t t = 1; t < 1000; t++) lineFollowStep(t, 0x00, 255, &l, &r, &b);
  check(!l && !r && g_lf.state == LF_WAIT, "started with no line: waits");
  lineFollowReset(0); for (uint32_t t = 1; t < 200; t++) lineFollowStep(t, 0x04, 10, &l, &r, &b);
  check(!l && !r && b, "obstacle: stopped, blocked");
  // sensor filter: a 1-2 ms flicker is ignored, a reading that holds 3 ms counts
  for (int i = 0; i < 10; i++) lineDebounce(0x04);
  check(lineDebounce(0x04) == 0x04, "filter: steady reading passes");
  lineDebounce(0x00); lineDebounce(0x00);
  check(lineDebounce(0x04) == 0x04, "filter: 2 ms dropout ignored");
  lineDebounce(0x0C); lineDebounce(0x0C);
  check(lineDebounce(0x0C) == 0x0C, "filter: new reading after 3 ms");
  // short all black while in a curve keeps steering the same way (not straight)
  lineFollowReset(0); for (uint32_t t = 1; t < 100; t++) lineFollowStep(t, 0x18, 255, &l, &r, &b);
  lineFollowStep(100, 0x1F, 255, &l, &r, &b);
  check(l > r, "short all black in a right curve: keeps turning right");
  printf(fails ? "%d FAILED\n" : "all checks passed\n", fails);
  return fails != 0;
}
