// UART link to the T-SIMCam (ESP32-S3), protocol in docs/protocol.md.
//   USART1 115200 8N1: PA9 TX -> T-SIMCam IO46, PA10 RX <- T-SIMCam IO45, common GND.
#pragma once
#include <stdint.h>

typedef struct {        // ESP32 -> STM32 frame, decoded
  uint8_t seq, flags, modeReq;
  int8_t  targetX;
  uint8_t targetSize;
  int8_t  throttle, steer;
  uint8_t detClass;
  int8_t  detX;
  uint8_t detSize;
} LinkFrame;

#define LINK_TARGET_VALID 0x01
#define LINK_APP_ALIVE    0x02
#define LINK_ESTOP        0x04
#define LINK_GUARD        0x08
#define LINK_NO_OBST      0x10   // Manual mode: obstacle stop switched off on the page
#define LINK_SONAR_OFF    0x20   // Manual and Line mode: ultrasonic switched off on the page (not triggered, ignored)
#define LINK_LINE_ASSIST  0x40   // Manual mode: line assist on (the line steers while the driver goes forward)

// det_class 0xF0 = settings frame (sent every 10th frame): det_x says which setting, det_size carries its value.
#define LINK_DET_SETTING  0xF0
#define LINK_SET_TRIM     1        // straight trim, int8 -25..25 % (motor.c)

typedef struct {        // telemetry STM32 -> ESP32
  uint8_t mode, flags, distCm, batt01V, servoDeg, lineBits;
} LinkTelemetry;

void linkInit(void);
int  linkFresh(uint32_t maxAgeMs);           // 1 if a valid frame arrived within maxAgeMs
const LinkFrame *linkLast(void);             // latest valid frame
void linkSendTelemetry(const LinkTelemetry *t);

// Counters, readable over the ST-LINK (tools/link.sh).
typedef struct {
  volatile uint32_t bytes, frames, crcErrors, lastFrameMs;
  LinkFrame last;
  uint8_t _pad[2];
  volatile uint32_t framingErrors, noiseErrors, overruns, rawPos;
  volatile uint8_t raw[32];     // last 32 bytes received, ring buffer (debugging)
} LinkStats;
extern LinkStats g_link;
