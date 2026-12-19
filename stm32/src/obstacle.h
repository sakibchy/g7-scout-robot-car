// Obstacle mode: drive forward, and when the front ultrasonic sees something close, back off and spin
// until the way ahead is clear. Uses the fixed front sensor only (the servo sweep comes later).
#pragma once
#include <stdint.h>

enum { OBS_CRUISE = 0, OBS_BRAKE = 1, OBS_BACK = 2, OBS_TURN = 3, OBS_STUCK = 4 };
enum { OBS_WHY_NONE = 0, OBS_WHY_CLOSE = 1, OBS_WHY_WEDGED = 2, OBS_WHY_NOECHO = 3 };   // sent in telemetry (protocol.md)

typedef struct {               // readable over the ST-LINK
  volatile uint32_t state;     // OBS_*
  volatile int32_t  turnDir;   // +1 spin right, -1 spin left
  volatile uint32_t avoids;    // obstacles avoided since the mode started
  volatile uint32_t stateMs;   // HAL tick when the current state began
  volatile uint32_t wedges;    // times it found itself wedged (distance not changing while driving)
  volatile uint32_t reason;    // why the last avoid started: OBS_WHY_*
} ObstacleState;
extern ObstacleState g_obst;

void obstacleReset(uint32_t now);
// distCm: front distance (255 = nothing in range). Writes the wanted wheel speeds (-1000..1000).
void obstacleStep(uint32_t now, uint8_t distCm, int32_t *left, int32_t *right);
