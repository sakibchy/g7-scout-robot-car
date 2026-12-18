// UART link to the STM32 (protocol in README.md).
//
// ESP32 -> STM32, 13 bytes @ 20 Hz:
//   AA 55 seq flags mode_req target_x target_size throttle steer det_class det_x det_size crc8
// STM32 -> ESP32, 10 bytes (any rate, ~10 Hz suggested):
//   AA 56 seq mode flags dist_cm batt_dv servo_deg line crc8
// crc8: poly 0x07, init 0x00, over the bytes between the 2 sync bytes and the crc.

#include "link.h"
#include "config.h"
#include "state.h"
#include "mem.h"
#include "sound.h"
#include <WiFi.h>
#include "driver/uart.h"

// ---- WiFi flashing of the STM32 (tools/stm32_flash.py) ----
// The laptop connects to TCP STM_BRIDGE_PORT and sends one byte: 'B' = first ask the STM32 to jump into its
// ROM serial loader (mode_req 0xB0, honoured only in Idle), 'R' = raw (the STM32 is already in the loader,
// e.g. BOOT0 = 1 after a failed flash). The link then turns into a transparent 8E1 pipe until the laptop
// disconnects or goes quiet for BRIDGE_IDLE_MS, and normal frames resume at 8N1.
#define STM_BRIDGE_PORT  2323
#define BRIDGE_IDLE_MS   15000
#define MODE_REQ_BOOT    0xB0
#define BOOT_REQ_FRAMES  3      // exactly the STM32's BOOT_REQ_FRAMES: it jumps right after the 3rd, and the ROM
                                // loader takes the FIRST byte it sees as the 0x7F baud probe, so nothing may follow
#define LINK_UART        UART_NUM_1   // Serial1
static WiFiServer *s_bridgeSrv;
static volatile bool s_bridging;
bool linkBridging() { return s_bridging; }

static HardwareSerial &LinkSerial = Serial1;

uint8_t crc8(const uint8_t *d, size_t n) {
  uint8_t c = 0;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  }
  return c;
}

static void sendFrame(uint8_t seq, uint8_t forceModeReq = 0) {
  uint32_t now = millis();
  lock();
  Target t = g.target;
  Detection dt = g.det;
  AppCmd c = g.cmd;
  Telemetry tl = g.tele;
  uint8_t fsz = g.set.follow_sz;
  int8_t trim = g.set.trim;
  unlock();

  bool targetOk = t.valid && (now - t.t_ms) < TARGET_TIMEOUT_MS;
  bool detOk = dt.valid && dt.cls && (now - dt.t_ms) < DET_TIMEOUT_MS;
  DriveOut d = driveNow(c, now, APP_TIMEOUT_MS);
  bool appAlive = d.alive;

  // Keep asking for a mode change until the STM32 reports it, or give up after MODE_REQ_MS.
  uint8_t modeReq = 0;
  if (c.mode_req && (now - c.mode_t_ms) < MODE_REQ_MS &&
      !(tl.valid && tl.mode == c.mode_req))
    modeReq = c.mode_req;
  if (forceModeReq) modeReq = forceModeReq;

  uint8_t f[13];
  f[0] = 0xAA; f[1] = 0x55;
  f[2] = seq;
  f[3] = (targetOk ? 0x01 : 0) | (appAlive ? 0x02 : 0) | (c.estop ? 0x04 : 0) |
         (soundGuardArmed() ? 0x08 : 0) |     // guard: STM32 keeps the servo still (no radar sweep)
         (appAlive && c.no_obst ? 0x10 : 0) |  // Manual mode: brake assist off (the page only warns)
         (appAlive && c.sonar_off ? 0x20 : 0) |  // Manual and Line: ultrasonic switched off
         (appAlive && c.line_assist ? 0x40 : 0); // Manual: line assist on
  f[4] = modeReq;
  f[5] = (uint8_t)(targetOk ? t.x : 0);
  // Band size scaled so 64 = the follow distance set on the page: the STM32 needs no idea of the band's real size.
  f[6] = targetOk ? (uint8_t)min(255, (int)t.size * 64 / max(1, (int)fsz)) : 0;
  f[7] = (uint8_t)d.throttle;
  f[8] = (uint8_t)d.steer;
  f[9]  = detOk ? dt.cls : DET_NONE;
  f[10] = (uint8_t)(detOk ? dt.x : 0);
  f[11] = detOk ? dt.size : 0;
  if (seq % 10 == 0) {                 // every 10th frame (2 per second): a settings frame instead of the detection
    f[9] = LINK_DET_SETTING; f[10] = LINK_SET_TRIM; f[11] = (uint8_t)trim;
  }
  f[12] = crc8(f + 2, 10);
  LinkSerial.write(f, sizeof f);

  lock(); g.tx_frames++; unlock();
}

// Byte-wise parser for STM32 -> ESP32 telemetry.
static void pollRx() {
  static uint8_t buf[10];
  static uint8_t pos = 0;
  while (LinkSerial.available()) {
    uint8_t b = LinkSerial.read();
    if (pos == 0 && b != 0xAA) continue;
    if (pos == 1 && b != 0x56) { pos = (b == 0xAA) ? 1 : 0; continue; }
    buf[pos++] = b;
    if (pos < sizeof buf) continue;
    pos = 0;
    bool ok = crc8(buf + 2, 7) == buf[9];
    lock();
    if (ok) {
      g.tele.valid = true;
      g.tele.mode = buf[3];
      g.tele.flags = buf[4];
      g.tele.dist_cm = buf[5];
      g.tele.batt_dv = buf[6];
      g.tele.servo_deg = buf[7];
      g.tele.line = buf[8];
      g.tele.t_ms = millis();
      g.tele.rx_ok++;
    } else {
      g.tele.rx_bad++;
    }
    unlock();
  }
  // Telemetry goes stale after 1 s
  lock();
  if (g.tele.valid && millis() - g.tele.t_ms > 1000) g.tele.valid = false;
  unlock();
}

static void bridge(WiFiClient cl, uint8_t &seq) {
  cl.setNoDelay(true);
  uint32_t t0 = millis();
  while (!cl.available() && millis() - t0 < 2000) delay(5);
  int mode = cl.available() ? cl.read() : -1;
  if (mode != 'B' && mode != 'R') { cl.stop(); return; }
  s_bridging = true;
  Serial.printf("[link] STM32 flash bridge from %s (%c)\n", cl.remoteIP().toString().c_str(), mode);
  if (mode == 'B') {                       // ask the STM32 to jump into its ROM loader (it must be in Idle)
    for (int i = 0; i < BOOT_REQ_FRAMES; i++) { sendFrame(seq++, MODE_REQ_BOOT); delay(LINK_PERIOD_MS); }
    LinkSerial.flush();
  }
  delay(300);                              // silence: the STM32 jumps and the ROM loader starts listening
  // Switch to 8E1 in place. end()/begin() would release the TX pin for a moment, and the glitch would reach
  // the ROM loader as a bogus first byte.
  uart_set_parity(LINK_UART, UART_PARITY_EVEN);
  while (LinkSerial.available()) LinkSerial.read();
  cl.write('K');                           // pipe ready
  uint8_t buf[512];
  uint32_t lastAct = millis();
  while (cl.connected() && millis() - lastAct < BRIDGE_IDLE_MS) {
    bool any = false;
    int n = cl.available();
    if (n > 0) { n = cl.read(buf, n > (int)sizeof buf ? sizeof buf : n); if (n > 0) { LinkSerial.write(buf, n); any = true; } }
    n = LinkSerial.available();
    if (n > 0) { n = LinkSerial.readBytes(buf, n > (int)sizeof buf ? sizeof buf : n); if (n > 0) { cl.write(buf, n); any = true; } }
    if (any) lastAct = millis(); else delay(1);
  }
  cl.stop();
  LinkSerial.flush();
  delay(200);                              // the new STM32 firmware starts (after Go) and sets up its UART
  uart_set_parity(LINK_UART, UART_PARITY_DISABLE);
  while (LinkSerial.available()) LinkSerial.read();
  s_bridging = false;
  Serial.println("[link] flash bridge closed, link frames resume");
}

static void linkTask(void *) {
  uint8_t seq = 0;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    if (!s_bridgeSrv && WiFi.getMode() != WIFI_MODE_NULL) {   // WiFi comes up after the link starts
      s_bridgeSrv = new WiFiServer(STM_BRIDGE_PORT);
      s_bridgeSrv->begin();
    }
    if (s_bridgeSrv && s_bridgeSrv->hasClient()) {
      bridge(s_bridgeSrv->available(), seq);
      last = xTaskGetTickCount();
    }
    pollRx();
    sendFrame(seq++);
    vTaskDelayUntil(&last, pdMS_TO_TICKS(LINK_PERIOD_MS));
  }
}

void linkInit() {
  // 4 KB receive buffer (default 256): in the flash bridge the ROM loader answers a read with a whole block at
  // once, and with weak WiFi the TCP write can stall long enough to overflow 256 bytes (lost byte, failed
  // verify, 2026-12-17). Must be set before begin().
  LinkSerial.setRxBufferSize(4096);
  LinkSerial.begin(LINK_BAUD, SERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN);
  // Core 0, above the Arduino loop: frames keep flowing even if vision stalls,
  // so the STM32 can rely on them as a heartbeat.
  TaskHandle_t th = nullptr;
  xTaskCreatePinnedToCore(linkTask, "link", 4096, nullptr, 5, &th, 0);
  memTask("STM32 link", th, 4096);
}
