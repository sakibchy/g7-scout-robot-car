#pragma once
#include <Arduino.h>

// Onboard MEMS microphone (MSM261S4030H0R, I2S: BCLK 41, WS 42, DATA 2). Test only for now:
// /mic records for a moment and reports the sound level of each I2S channel.
size_t micReportJson(char *out, size_t n, int ms);   // records `ms` ms (blocks the caller)
