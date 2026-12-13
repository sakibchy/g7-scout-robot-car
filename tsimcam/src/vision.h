#pragma once
#include <Arduino.h>

bool   visionInit();          // camera + buffers
void   visionStep();          // grab one frame and publish the JPEG
void   visionStartTracker();  // start the tracker task
void   visionApplySensor();   // push flip/mirror/IR settings to hardware
void   visionStop();          // stop the camera for good (OTA update); restart to resume
bool        visionHwJpeg();     // false for raw sensors (GC2145): 320x240 only, no HD
const char *visionSensorName(); // e.g. "OV2640", "GC2145"; "none" before init

// Copy the newest JPEG into *buf (grown as needed, PSRAM). Returns length, 0 if none.
// `seen` is the caller's last frame number; blocks up to timeout_ms for a newer one.
size_t visionCopyJpeg(uint8_t **buf, size_t *cap, uint32_t *seen, uint32_t timeout_ms);

// Copy the last binary mask (DET_W*DET_H bytes, 0/255).
bool   visionCopyMask(uint8_t *out);
