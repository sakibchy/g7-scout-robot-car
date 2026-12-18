#pragma once
#include <stdint.h>

// ---------------- WiFi ----------------
// The board always runs its own access point so the car works anywhere.
// Phone/laptop: join this network, then open http://192.168.4.1/
#define AP_SSID   "G7-Scout"
#define AP_PASS   "cse331g7"          // >= 8 chars

// Optional: also join an existing 2.4 GHz network (ESP32-S3 has no 5 GHz). At startup the board scans once and
// joins whichever known network is present (strongest first). If none is found it runs its own AP only and
// stops trying, so phones on G7-Scout aren't disturbed by background scanning.
// Put real credentials in src/secrets.h (gitignored), e.g.
//   #define STA_SSID "MyWifi"
//   #define STA_PASS "hunter22"
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef STA_SSID
#define STA_SSID  ""          // empty = AP only
#endif
#ifndef STA_PASS
#define STA_PASS  ""
#endif
// Optional second network, e.g. a phone hotspot for the demo (set it to 2.4 GHz on the phone).
//   #define STA2_SSID "MyPhone"
//   #define STA2_PASS "hotspotpass"
#ifndef STA2_SSID
#define STA2_SSID ""
#endif
#ifndef STA2_PASS
#define STA2_PASS ""
#endif
#define HOSTNAME  "g7-scout"          // http://g7-scout.local/ when on STA

// ---------------- Live feed (docs/feed-api.md) ----------------
// Posts status to the G7 Scout page on Sakib's site while the board has internet. Off unless FEED_KEY is set
// in secrets.h (the same value as the site's Cloudflare secret G7_DEVICE_KEY). Read-only: never drives.
#ifndef FEED_KEY
#define FEED_KEY ""
#endif
// Parked 2026-12-15: with the feed's HTTPS connection open, a video viewer ran the board out of RAM and
// froze it. The pause-for-video logic below fixes that in theory but is untested. Keep this 0 until tested.
#define FEED_ENABLED    0
#define FEED_URL        "https://sakibchy.pages.dev/api/g7scout"
#define FEED_PERIOD_MS  3000
#define FEED_MIN_HEAP   45000   // free internal RAM needed before opening a new HTTPS connection

// ---------------- Over-the-air firmware updates ----------------
// After one USB flash with OTA in it, flash over WiFi:  pio run -e ota -t upload
// (the laptop must be on the same network: the car's AP or the home WiFi).
// The password must match upload_flags in platformio.ini; override both via secrets.h if you like.
#ifndef OTA_PASS
#define OTA_PASS  AP_PASS
#endif

// ---------------- Board pins: T-SIMCam V1.3 ----------------
// Verified against the V1.3 schematic + a live probe; see hardware/tsimcam-board.md.
#define PWR_ON_PIN     1    // must be HIGH before using peripherals
#define CAM_IR_PIN     18   // IR-cut filter (V1.3)
#define CAM_PWDN_PIN   -1
#define CAM_RESET_PIN  -1
#define CAM_XCLK_PIN   14
#define CAM_SIOD_PIN   4
#define CAM_SIOC_PIN   5
#define CAM_Y9_PIN     15
#define CAM_Y8_PIN     16
#define CAM_Y7_PIN     17
#define CAM_Y6_PIN     12
#define CAM_Y5_PIN     10
#define CAM_Y4_PIN     8
#define CAM_Y3_PIN     9
#define CAM_Y2_PIN     11
#define CAM_VSYNC_PIN  6
#define CAM_HREF_PIN   7
#define CAM_PCLK_PIN   13

// ---------------- Link to STM32 ----------------
// 6-pin header pins IO45/IO46 (the Mini PCIe modem UART; slot is empty on our board).
// The P1 header (43/44) is a small JST socket that jumpers don't fit.
// IO45 is a strapping pin (VDD_SPI): it must only go to the STM32 RX (an input),
// never to a pin that drives it high at boot. IO46 only matters in download mode.
#define LINK_TX_PIN    45   // -> STM32 PA10 (USART1 RX)
#define LINK_RX_PIN    46   // <- STM32 PA9  (USART1 TX)
#define LINK_BAUD      115200
#define LINK_PERIOD_MS 50   // 20 Hz frames to the STM32

// ---------------- Timing / safety ----------------
#define APP_TIMEOUT_MS     500   // no /cmd from app for this long -> app_alive = 0
#define DRIVER_FREE_MS     1000  // driver idle (no stick input) or gone this long -> another page may take over
#define TARGET_TIMEOUT_MS  300   // detection older than this -> target invalid
#define DET_TIMEOUT_MS     500   // ML detection older than this -> not sent
#define MODE_REQ_MS        1000  // how long to keep sending a mode request

// ---------------- Remote agent driving (/agent, tools/agent_drive.py) ----------------
// A program (e.g. Claude on the laptop) may drive in short timed pulses. Priority:
// app E-STOP > a human pressing the pad/stick > agent pulse > stop.
#define AGENT_MAX_PCT      40    // throttle/steer cap for agent commands
#define AGENT_MAX_MS       1000  // longest single pulse; the car stops by itself after it

// ---------------- Vision ----------------
// Camera streams VGA (640x480) or QVGA JPEG; the tracker always decodes it down to 160x120.
#define DET_W 160
#define DET_H 120

// ML detection classes sent to the STM32 (protocol byte 9). Reserved for the sign-card model (docs/ideas.md).
enum : uint8_t { DET_NONE = 0, DET_STOP = 1, DET_LEFT = 2, DET_RIGHT = 3, DET_UTURN = 4 };
// det_class 0xF0 = settings frame to the STM32: det_x = which setting, det_size = value (docs/protocol.md)
#define LINK_DET_SETTING 0xF0
#define LINK_SET_TRIM    1     // straight trim, int8 -25..25 %

// Mode numbers shared with the STM32 (see README.md)
enum : uint8_t {
  MODE_NONE = 0, MODE_IDLE = 1, MODE_MANUAL = 2,
  MODE_LINE = 3, MODE_OBSTACLE = 4, MODE_FOLLOW = 5
};
