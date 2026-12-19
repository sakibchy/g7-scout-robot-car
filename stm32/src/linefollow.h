// Line following from the 5-channel line sensor (line.c), used by Line mode and by Manual mode's line assist.
// Pure logic, no hardware access, so the laptop tests in sim/ can run it.
//   Line mode: drives along a black line by itself. Line lost: turn toward the side it was last seen, then stop
//   and wait to be put back on it. All five sensors black for long (car lifted, or sensor mounted too high): stop.
//   Manual line assist: the driver sets the speed, the line sets the steering while it is under the sensor.
#pragma once
#include <stdint.h>

enum { LF_FOLLOW = 0, LF_SEARCH = 1, LF_WAIT = 2, LF_BLACK = 3 };

typedef struct {               // readable over the ST-LINK
  volatile uint32_t state;     // LF_*
  volatile int32_t  pos;       // last line position seen, -100 (under S1, left) .. 100 (under S5, right)
  volatile uint32_t seenMs;    // HAL tick the line was last seen
  volatile uint32_t blackMs;   // HAL tick "all black" started (0 = not all black)
  volatile uint32_t bits;      // sensor bits after lineDebounce (what Line mode and line assist use)
} LineFollowState;
extern LineFollowState g_lf;

// Sensor filter, call once per 1 ms control step with the raw bits (g_line.bits): returns the debounced bits.
uint8_t lineDebounce(uint8_t raw);

// Line position from the sensor bits (bit0 = S1 leftmost .. bit4 = S5). Returns 0 and sets *pos if the line is
// under the sensor; -1 if no sensor sees it; -2 if all five see black.
int lineposition(uint8_t bits, int32_t *pos);

// Wheel speeds for driving at `base` (> 0) with the line at `pos`: slows down and turns harder the further the
// line is off-centre, pivoting when it is under an edge sensor.
void lineMix(int32_t pos, int32_t base, int32_t *left, int32_t *right);

void lineFollowReset(uint32_t now);
// Line mode, one step. distCm: front ultrasonic, 255 = nothing in range or sonar not used.
// Writes wheel speeds (-1000..1000); *blocked = 1 if something in front is holding the car.
void lineFollowStep(uint32_t now, uint8_t bits, uint8_t distCm, int32_t *left, int32_t *right, int *blocked);
