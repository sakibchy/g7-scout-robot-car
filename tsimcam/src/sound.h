#pragma once
#include <Arduino.h>

// Onboard MEMS microphone (MSM261S4030H0R, I2S: BCLK 41, WS 42, DATA 2): sound meter + guard mode.
//
// A background task measures loudness every 50 ms. It only counts while the car is parked
// (motors off and settled), because the motors drown everything out:
//   parked = no drive command from the app/agent, and the STM32 reports Idle (or no STM32 is connected).
// Guard mode: while armed and parked, a sound GUARD_DB above the background level takes a photo
// and logs an event, which the phone page shows as an alert.

void   soundInit();                                  // starts the task (needs the camera for photos)
bool   soundGuardArmed();                            // also tells the STM32 to keep the servo still
size_t soundStatusJson(char *out, size_t n);         // "snd":{...} object for /status
size_t soundGuardJson(char *out, size_t n);          // /guard: settings + event list
void   soundGuardSet(int arm, int threshDb, bool clear);   // -1 = leave unchanged
// Copy event `id`'s photo into *buf (PSRAM, caller frees). 0 if gone.
size_t soundGuardPhoto(uint32_t id, uint8_t **buf);
size_t soundHistoryJson(char *out, size_t n);        // /mic: last 3 s of 50 ms levels
