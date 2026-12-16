// Follow mode: drive after the coloured band the T-SIMCam tracks (target_x / target_size in the link frame).
// Steer toward the band, come closer until it looks as big as at the follow distance, never reverse toward the
// person, and never drive forward with anything under STOP_CM in front of the ultrasonic.
// Band lost: hold the last command briefly, then spin toward where it was last seen, then stop and wait.
#pragma once
#include <stdint.h>

enum { FOL_FOLLOW = 0, FOL_SEARCH = 1, FOL_WAIT = 2 };

typedef struct {               // readable over the ST-LINK
  volatile uint32_t state;     // FOL_*
  volatile int32_t  lastX;     // band position when last seen, -100 (left) .. 100 (right)
  volatile uint32_t lastSize;  // band size when last seen (64 = at the follow distance)
  volatile uint32_t seenMs;    // HAL tick the band was last seen
  volatile int32_t  fwd, turn; // last forward and turn parts, -1000..1000 (debugging)
} FollowState;
extern FollowState g_follow;

void followReset(uint32_t now);
// seen: band visible in this frame. x: -100..100 (+ = right). size: scaled by the T-SIMCam so that 64 is the
// follow distance set on the page. distCm: front ultrasonic, 255 = nothing in range.
// Writes the wanted wheel speeds (-1000..1000); *blocked = 1 if the ultrasonic is holding back forward driving.
void followStep(uint32_t now, int seen, int8_t x, uint8_t size, uint8_t distCm,
                int32_t *left, int32_t *right, int *blocked);
