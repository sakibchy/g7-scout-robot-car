// Sound meter + guard mode (see sound.h).
#include "sound.h"
#include <math.h>
#include "driver/i2s.h"
#include "config.h"
#include "state.h"
#include "vision.h"
#include "mem.h"

#define MIC_PORT  I2S_NUM_0
#define MIC_BCLK  41
#define MIC_WS    42
#define MIC_DATA  2           // the mic talks in the left slot (verified 2026-12-14; right is silent)
#define MIC_RATE  16000
#define BLOCK_MS  50
#define HIST_N    60          // 3 s of blocks for /mic
#define SETTLE_MS 2000        // after the motors stop, wait this long before listening
#define GUARD_COOLDOWN_MS 5000
#define GUARD_MIN_DBFS   -60  // never trigger below this, however quiet the room
#define GUARD_EVENTS 6        // photos kept (oldest dropped), ~20 KB each in PSRAM

struct GuardEvent { uint32_t id, t_ms; float db, bg; uint8_t *jpg; size_t len; };

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static bool     s_ok = false;
static float    s_db = -140, s_peak1s = -140, s_bg = -140;   // current block, max over 1 s, background
static bool     s_parked = false, s_listening = false;       // parked = motors off; listening = parked and settled
static int16_t  s_hist[HIST_N]; static int s_histPos = 0;
static bool     s_armed = false;
static int      s_thresh = 20;                               // dB above background
static GuardEvent s_ev[GUARD_EVENTS];   // guarded by s_evMtx (not the spinlock: photos are copied under it)
static SemaphoreHandle_t s_evMtx;
static uint32_t s_nextId = 1, s_lastTrig = 0;
static volatile bool s_wantPhoto = false;
static float    s_trigDb = 0, s_trigBg = 0;

static bool micInit() {
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = MIC_RATE;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;   // both slots; we use the left one
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.dma_buf_count = 4;
  c.dma_buf_len = 128;               // 4 x 128 stereo frames (4 KB of internal DMA RAM, 32 ms of audio)
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = MIC_BCLK;
  p.ws_io_num = MIC_WS;
  p.data_out_num = I2S_PIN_NO_CHANGE;
  p.data_in_num = MIC_DATA;
  esp_err_t e = i2s_driver_install(MIC_PORT, &c, 0, nullptr);
  if (e == ESP_OK) e = i2s_set_pin(MIC_PORT, &p);
  if (e != ESP_OK) { Serial.printf("[snd] I2S init failed: %s\n", esp_err_to_name(e)); return false; }
  return true;
}

// Motors off right now? No drive command, and the STM32 is in Idle (or absent: nothing can drive then).
// If the STM32 runs a mode without telemetry reaching us, guard may false-trigger: photos only, harmless.
static bool parkedNow(uint32_t now) {
  lock(); AppCmd c = g.cmd; Telemetry t = g.tele; unlock();
  DriveOut d = driveNow(c, now, APP_TIMEOUT_MS);
  if (d.throttle || d.steer) return false;
  return !t.valid || t.mode == MODE_IDLE || t.mode == MODE_NONE;
}

static void takePhoto() {                 // called from the sound task; blocks up to ~1 s
  uint8_t *buf = nullptr; size_t cap = 0; uint32_t seen = 0;
  visionCopyJpeg(&buf, &cap, &seen, 300);             // whatever is there: sets `seen`
  size_t len = visionCopyJpeg(&buf, &cap, &seen, 1000);  // a frame taken after the sound
  portENTER_CRITICAL(&s_mux);
  float db = s_trigDb, bg = s_trigBg;
  portEXIT_CRITICAL(&s_mux);
  xSemaphoreTake(s_evMtx, portMAX_DELAY);
  int slot = 0;                                       // reuse the oldest slot
  for (int i = 1; i < GUARD_EVENTS; i++) if (s_ev[i].id < s_ev[slot].id) slot = i;
  uint8_t *old = s_ev[slot].jpg;
  s_ev[slot] = {s_nextId++, (uint32_t)millis(), db, bg, len ? buf : nullptr, len};
  xSemaphoreGive(s_evMtx);
  free(old);
  if (!len) free(buf);
  Serial.printf("[snd] guard: %.0f dBFS (bg %.0f), photo %u bytes\n", s_trigDb, s_trigBg, (unsigned)len);
}

static void soundTask(void *) {
  static int32_t buf[256];                // 128 stereo frames = 8 ms
  const int perBlock = MIC_RATE * BLOCK_MS / 1000;
  uint32_t parkedSince = 0, peakT = 0;
  // the mic needs a moment after its clock starts
  size_t got;
  for (int i = 0; i < 25; i++) i2s_read(MIC_PORT, buf, sizeof buf, &got, pdMS_TO_TICKS(100));

  for (;;) {
    double sum = 0, sq = 0; int n = 0;
    while (n < perBlock) {
      if (i2s_read(MIC_PORT, buf, sizeof buf, &got, pdMS_TO_TICKS(200)) != ESP_OK || !got) continue;
      for (size_t i = 0; i + 1 < got / 4; i += 2) { double v = buf[i] >> 8; sum += v; sq += v * v; n++; }
    }
    double mean = sum / n, var = sq / n - mean * mean;       // RMS without the DC offset
    float db = var > 0 ? 20.0f * log10f(sqrtf(var) / 8388608.0f) : -140.0f;

    uint32_t now = millis();
    bool parked = parkedNow(now);
    if (!parked) parkedSince = 0; else if (!parkedSince) parkedSince = now;
    bool listening = parked && now - parkedSince >= SETTLE_MS;

    portENTER_CRITICAL(&s_mux);
    s_db = db;
    if (db >= s_peak1s || now - peakT > 1000) { s_peak1s = db; peakT = now; }
    s_hist[s_histPos] = (int16_t)lroundf(db); s_histPos = (s_histPos + 1) % HIST_N;
    s_parked = parked; s_listening = listening;
    bool trig = false;
    if (listening) {
      if (s_bg < -139) s_bg = db;                             // first block after settling
      trig = s_armed && db >= s_bg + s_thresh && db >= GUARD_MIN_DBFS &&
             (!s_lastTrig || now - s_lastTrig > GUARD_COOLDOWN_MS);
      if (trig) { s_lastTrig = now; s_trigDb = db; s_trigBg = s_bg; }
      // Background follows quiet quickly and loud slowly (~10 s), so one clap doesn't raise it.
      else s_bg += (db - s_bg) * (db < s_bg ? 0.2f : 0.005f);
    } else {
      s_bg = -140;                                            // motors ran: relearn the room
    }
    portEXIT_CRITICAL(&s_mux);
    if (trig) takePhoto();
  }
}

void soundInit() {
  memset(s_ev, 0, sizeof s_ev);
  s_evMtx = xSemaphoreCreateMutex();
  for (auto &h : s_hist) h = -140;
  if (!micInit()) return;
  s_ok = true;
  TaskHandle_t th = nullptr;
  xTaskCreatePinnedToCore(soundTask, "sound", 4096, nullptr, 3, &th, 0);
  memTask("sound (mic)", th, 4096);
}

bool soundGuardArmed() { return s_armed; }

size_t soundStatusJson(char *out, size_t n) {
  portENTER_CRITICAL(&s_mux);
  float db = s_db, pk = s_peak1s, bg = s_bg; bool parked = s_parked, lis = s_listening, armed = s_armed;
  int th = s_thresh; uint32_t lastId = s_nextId - 1, lastT = s_lastTrig;
  portEXIT_CRITICAL(&s_mux);
  return snprintf(out, n,
    "\"snd\":{\"ok\":%d,\"db\":%.1f,\"pk\":%.1f,\"bg\":%.1f,\"parked\":%d,\"lis\":%d,\"guard\":%d,\"th\":%d,\"ev\":%lu,\"evAge\":%ld}",
    s_ok, db, pk, bg, parked, lis, armed, th, (unsigned long)lastId,
    lastT ? (long)((millis() - lastT) / 1000) : -1L);
}

size_t soundGuardJson(char *out, size_t n) {
  GuardEvent ev[GUARD_EVENTS];
  portENTER_CRITICAL(&s_mux);
  bool armed = s_armed; int th = s_thresh;
  portEXIT_CRITICAL(&s_mux);
  xSemaphoreTake(s_evMtx, portMAX_DELAY);
  memcpy(ev, s_ev, sizeof ev);
  xSemaphoreGive(s_evMtx);
  uint32_t now = millis();
  int len = snprintf(out, n, "{\"armed\":%d,\"th\":%d,\"min\":%d,\"events\":[", armed, th, GUARD_MIN_DBFS);
  bool first = true;
  for (uint32_t want = UINT32_MAX;;) {                      // newest first
    int best = -1;
    for (int i = 0; i < GUARD_EVENTS; i++)
      if (ev[i].id && ev[i].id < want && (best < 0 || ev[i].id > ev[best].id)) best = i;
    if (best < 0) break;
    const GuardEvent &e = ev[best];
    len += snprintf(out + len, n - len, "%s{\"id\":%lu,\"age\":%lu,\"db\":%.0f,\"bg\":%.0f,\"photo\":%d}",
                    first ? "" : ",", (unsigned long)e.id, (unsigned long)((now - e.t_ms) / 1000), e.db, e.bg, e.len > 0);
    first = false; want = e.id;
  }
  len += snprintf(out + len, n - len, "]}");
  return len;
}

void soundGuardSet(int arm, int threshDb, bool clear) {
  uint8_t *toFree[GUARD_EVENTS] = {};
  portENTER_CRITICAL(&s_mux);
  if (arm >= 0) { s_armed = arm != 0; s_lastTrig = 0; }
  if (threshDb >= 0) s_thresh = constrain(threshDb, 6, 50);
  portEXIT_CRITICAL(&s_mux);
  if (clear) {
    xSemaphoreTake(s_evMtx, portMAX_DELAY);
    for (int i = 0; i < GUARD_EVENTS; i++) { toFree[i] = s_ev[i].jpg; s_ev[i] = {}; }
    xSemaphoreGive(s_evMtx);
  }
  for (auto p : toFree) free(p);
}

size_t soundGuardPhoto(uint32_t id, uint8_t **buf) {
  *buf = nullptr;
  size_t len = 0;
  if (xSemaphoreTake(s_evMtx, pdMS_TO_TICKS(500)) != pdTRUE) return 0;
  for (int i = 0; i < GUARD_EVENTS; i++)
    if (s_ev[i].id == id && s_ev[i].jpg && (*buf = (uint8_t *)ps_malloc(s_ev[i].len))) {
      memcpy(*buf, s_ev[i].jpg, s_ev[i].len); len = s_ev[i].len;
    }
  xSemaphoreGive(s_evMtx);
  return len;
}

size_t soundHistoryJson(char *out, size_t n) {
  int16_t h[HIST_N]; int pos;
  portENTER_CRITICAL(&s_mux);
  memcpy(h, s_hist, sizeof h); pos = s_histPos;
  float bg = s_bg; bool lis = s_listening;
  portEXIT_CRITICAL(&s_mux);
  int len = snprintf(out, n, "{\"ok\":%d,\"block_ms\":%d,\"bg\":%.1f,\"listening\":%d,\"db\":[", s_ok, BLOCK_MS, bg, lis);
  for (int i = 0; i < HIST_N; i++)
    len += snprintf(out + len, n - len, "%s%d", i ? "," : "", h[(pos + i) % HIST_N]);
  len += snprintf(out + len, n - len, "]}");
  return len;
}
