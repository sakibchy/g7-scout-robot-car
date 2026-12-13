#pragma once
#include <Arduino.h>

// Shared state between the vision loop, the STM32 link task and the web server.
// Every access goes through lock()/unlock() (a spinlock; keep critical sections tiny).

struct Target {
  bool     valid = false;
  int8_t   x = 0;          // -100 (far left) .. +100 (far right)
  uint8_t  size = 0;       // 0..255, sqrt(blob area / frame area) * 255
  uint16_t pixels = 0;
  uint8_t  bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;  // bbox in DET_W x DET_H coords
  uint32_t t_ms = 0;       // when it was measured
};

struct AppCmd {
  int8_t   throttle = 0;   // -100..100
  int8_t   steer = 0;      // -100..100
  bool     estop = false;
  uint8_t  mode_req = 0;   // MODE_* or 0
  uint32_t mode_t_ms = 0;
  uint32_t t_ms = 0;       // last /cmd from the app
};

struct Telemetry {         // from the STM32
  bool     valid = false;
  uint8_t  mode = 0, flags = 0, dist_cm = 255, batt_dv = 0;
  uint8_t  servo_deg = 255;  // angle of the ultrasonic reading, 0 right .. 90 ahead .. 180 left; 255 = not sweeping
  uint8_t  line = 0;         // line sensor, bit0 = S1 (leftmost) .. bit4 = S5, 1 = sees the line
  uint32_t t_ms = 0;
  uint32_t rx_ok = 0, rx_bad = 0;
};

struct Settings {          // persisted in NVS
  uint8_t  hmin = 35, hmax = 85;   // OpenCV-style hue 0..179 (wraps if hmin > hmax)
  uint8_t  smin = 90, vmin = 60;
  uint16_t min_px = 60;            // of DET_W*DET_H = 19200
  bool     ir = true;              // IR-cut pin level
  bool     vflip = false, hmirror = false;
  bool     hd = true;               // stream 640x480 (else 320x240); tracker always 160x120
};

struct Shared {
  Target    target;
  AppCmd    cmd;
  Telemetry tele;
  Settings  set;
  float     fps = 0;         // camera/stream frames per second
  float     track_fps = 0;   // tracker frames per second
  float     enc_ms = 0;      // avg software-JPEG encode time (raw sensors), 0 if idle
  uint32_t  tx_frames = 0;
};

extern Shared g;
extern portMUX_TYPE g_mux;
inline void lock()   { portENTER_CRITICAL(&g_mux); }
inline void unlock() { portEXIT_CRITICAL(&g_mux); }

void settingsLoad();
void settingsSave();
