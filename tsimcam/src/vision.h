#pragma once
#include <Arduino.h>

bool   visionInit();          // camera + buffers
void   visionStep();          // grab one frame and publish the JPEG
void   visionStartTracker();  // start the tracker task
void   visionApplySensor();   // push flip/mirror/IR settings to hardware

// Copy the newest JPEG into *buf (grown as needed, PSRAM). Returns length, 0 if none.
// `seen` is the caller's last frame number; blocks up to timeout_ms for a newer one.
size_t visionCopyJpeg(uint8_t **buf, size_t *cap, uint32_t *seen, uint32_t timeout_ms);

// Copy the last binary mask (DET_W*DET_H bytes, 0/255).
bool   visionCopyMask(uint8_t *out);
