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

static HardwareSerial &LinkSerial = Serial1;

uint8_t crc8(const uint8_t *d, size_t n) {
  uint8_t c = 0;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  }
  return c;
}

static void sendFrame(uint8_t seq) {
  uint32_t now = millis();
  lock();
  Target t = g.target;
  Detection dt = g.det;
  AppCmd c = g.cmd;
  Telemetry tl = g.tele;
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

  uint8_t f[13];
  f[0] = 0xAA; f[1] = 0x55;
  f[2] = seq;
  f[3] = (targetOk ? 0x01 : 0) | (appAlive ? 0x02 : 0) | (c.estop ? 0x04 : 0) |
         (soundGuardArmed() ? 0x08 : 0);   // guard: STM32 keeps the servo still (no radar sweep)
  f[4] = modeReq;
  f[5] = (uint8_t)(targetOk ? t.x : 0);
  f[6] = targetOk ? t.size : 0;
  f[7] = (uint8_t)d.throttle;
  f[8] = (uint8_t)d.steer;
  f[9]  = detOk ? dt.cls : DET_NONE;
  f[10] = (uint8_t)(detOk ? dt.x : 0);
  f[11] = detOk ? dt.size : 0;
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

static void linkTask(void *) {
  uint8_t seq = 0;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    pollRx();
    sendFrame(seq++);
    vTaskDelayUntil(&last, pdMS_TO_TICKS(LINK_PERIOD_MS));
  }
}

void linkInit() {
  LinkSerial.begin(LINK_BAUD, SERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN);
  // Core 0, above the Arduino loop: frames keep flowing even if vision stalls,
  // so the STM32 can rely on them as a heartbeat.
  TaskHandle_t th = nullptr;
  xTaskCreatePinnedToCore(linkTask, "link", 4096, nullptr, 5, &th, 0);
  memTask("STM32 link", th, 4096);
}
