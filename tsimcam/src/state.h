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

struct Detection {         // from an on-board ML model (none yet: always invalid). See docs/ideas.md
  bool     valid = false;
  uint8_t  cls = 0;        // DET_* class, 0 = nothing
  int8_t   x = 0;          // -100 (left) .. +100 (right)
  uint8_t  size = 0;       // 0..255, grows as it gets closer (same scale as Target.size)
  uint8_t  conf = 0;       // 0..100 %
  uint32_t t_ms = 0;
};

struct AppCmd {
  int8_t   throttle = 0;   // -100..100
  int8_t   steer = 0;      // -100..100
  bool     estop = false;  // latched: set by any page, cleared only by an explicit release
  bool     no_obst = false; // driver's page switched the Manual-mode obstacle stop off (sent with every /cmd as o=1)
  bool     sonar_off = false;   // driver's page switched the ultrasonic off (Manual and Line), /cmd so=1
  bool     line_assist = false; // driver's page switched Manual-mode line assist on, /cmd la=1
  uint8_t  mode_req = 0;   // MODE_* or 0
  uint32_t mode_t_ms = 0;
  uint32_t t_ms = 0;       // last /cmd from the driving page (or from any page while nobody drives)
  uint32_t driver = 0;     // client id of the page holding the drive slot (0 = none)
  uint32_t drv_seen = 0;   // last /cmd from the driver
  uint32_t drv_input = 0;  // last non-zero stick input from the driver
  int8_t   agent_t = 0, agent_s = 0;   // remote agent pulse (see /agent)
  uint32_t agent_until = 0;            // millis() when the pulse ends; 0 = none
};

// The drive command the STM32 should get right now. Priority:
// E-STOP > human input on the page > agent pulse > nothing.
struct DriveOut { int8_t throttle, steer; bool alive, agent; };
inline DriveOut driveNow(const AppCmd &c, uint32_t now, uint32_t appTimeoutMs) {
  bool human = c.t_ms && (now - c.t_ms) < appTimeoutMs;
  bool agent = c.agent_until && (int32_t)(c.agent_until - now) > 0 && !c.estop;
  if (c.estop)                             return {0, 0, human || agent, false};
  if (human && (c.throttle || c.steer))    return {c.throttle, c.steer, true, false};
  if (agent)                               return {c.agent_t, c.agent_s, true, true};
  return {0, 0, human, false};
}

struct Telemetry {         // from the STM32
  bool     valid = false;
  uint8_t  mode = 0, flags = 0, dist_cm = 255, batt_dv = 0;
  uint8_t  servo_deg = 255;  // angle of the ultrasonic reading, 0 right .. 90 ahead .. 180 left; 255 = not sweeping
  uint8_t  line = 0;         // line sensor, bit0 = S1 (leftmost) .. bit4 = S5, 1 = sees the line; bit5 = not connected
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
  uint8_t  follow_sz = 40;          // band size (raw) at the follow distance; page: Set follow distance
  int8_t   trim = 0;                // straight trim -25..25 %: + slows the right wheel (car pulls left), - the left
};

struct Shared {
  Target    target;
  Detection det;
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
