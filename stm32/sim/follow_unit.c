// Edge cases of the Follow state machine (lost band left/right/centre/close, obstacle, never reverse).
// Run from stm32/:  cc -O2 -Isrc sim/follow_unit.c src/follow.c -o .pio/follow_unit && .pio/follow_unit
#include <stdio.h>
#include "follow.h"
static const char *N[] = {"FOLLOW", "SEARCH", "WAIT"};
static void lost(const char *name, int x, int size) {
  int32_t l, r; int b;
  followReset(0);
  for (uint32_t t = 0; t < 500; t++) followStep(t, 1, x, size, 255, &l, &r, &b);
  printf("%-28s", name);
  for (uint32_t t = 500; t < 4600; t++) {
    followStep(t, 0, 0, 0, 255, &l, &r, &b);
    if (t == 600 || t == 900 || t == 2000 || t == 3700 || t == 4500)
      printf(" | %4u ms lost: %-6s L %4d R %4d", t - 500, N[g_follow.state], l, r);
  }
  printf("\n");
}
int main(void) {
  lost("last seen right (x +80)", 80, 40);
  lost("last seen left (x -60)", -60, 40);
  lost("last seen centre (x +5)", 5, 40);
  lost("last seen very close (size 120)", 70, 120);
  // fresh start: nothing seen yet -> must not move
  int32_t l, r; int b; followReset(10000); followStep(10001, 0, 0, 0, 255, &l, &r, &b);
  printf("fresh start, no band: %s L %d R %d\n", N[g_follow.state], l, r);
  // band seen but something at 30 cm -> no forward
  followReset(0); followStep(1, 1, 0, 30, 30, &l, &r, &b);
  printf("band far, obstacle 30 cm: L %d R %d blocked %d\n", l, r, b);
  followStep(2, 1, 0, 30, 200, &l, &r, &b);
  printf("band far, clear: L %d R %d blocked %d\n", l, r, b);
  followStep(3, 1, 0, 64, 200, &l, &r, &b);
  printf("band at follow distance: L %d R %d\n", l, r);
  followStep(4, 1, 0, 150, 200, &l, &r, &b);
  printf("band very close: L %d R %d (never reverses)\n", l, r);
  return 0;
}
