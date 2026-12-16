// Camera capture + coloured-band tracker. Works with two kinds of sensor,
// picked automatically at boot:
//
// Hardware-JPEG sensor (OV2640/OV5640):
//   loop(): grab a VGA/QVGA JPEG -> publish it for the MJPEG stream.
//   tracker task: decode the newest JPEG at 1/4 or 1/2 scale (160x120 RGB888) -> track.
//
// Raw sensor (GC2145, no JPEG engine; see hardware/tsimcam-gc2145.md):
//   loop(): grab a 320x240 RGB565 frame -> shrink to 160x120 RGB888 -> track, all inline
//           (no decode, so tracking runs at camera speed).
//   encoder tasks (one per core): only while someone is watching the video, compress
//           frames to JPEG in software (esp_new_jpeg) and publish them for the stream.
//
// Tracking: HSV threshold -> largest connected blob -> centroid / size / bbox, the same for both sensors.

#include "vision.h"
#include "config.h"
#include "state.h"
#include "esp_camera.h"
#include "esp_jpg_decode.h"
#include "esp_jpeg_enc.h"           // vendor/esp_new_jpeg
#include "mem.h"

static uint8_t *s_rgb  = nullptr;            // DET_W*DET_H*3 frame the tracker works on
static uint8_t *s_mask = nullptr;            // DET_W*DET_H working mask
static uint8_t *s_maskPub = nullptr;         // copy for /mask.bmp (255 = tracked blob, 90 = other matches)
static uint16_t *s_queue = nullptr;          // flood-fill queue, DET_W*DET_H entries

static SemaphoreHandle_t s_jpgMtx;
static uint8_t  *s_jpg = nullptr;            // latest JPEG for streaming
static size_t    s_jpgLen = 0, s_jpgCap = 0;
static volatile uint32_t s_frameNo = 0;      // bumps on every published JPEG
static volatile uint16_t s_frameW = 640;

static bool        s_hwJpeg = true;          // sensor makes JPEG itself
static volatile bool s_stopped = false;      // set by visionStop() (OTA)
static const char *s_sensorName = "none";

// Raw path: loop() lends camera frame buffers straight to the encoder tasks (no copy).
// One encoder per core; each owns its frame until it returns it to the driver.
#define RAW_ENCODERS      2
#define RAW_FB_COUNT      (3 + RAW_ENCODERS)  // 1 filling + 1 queued + 1 tracking + 1 per encoder
#define RAW_JPEG_QUALITY  70                 // 1..100, higher = better; 70 costs ~1 ms more than 50
#define RAW_JPEG_IDLE_MS  2000               // stop encoding this long after the last viewer
#define RAW_JPEG_CAP      (96 * 1024)        // encoder output buffer; QVGA is ~3-20 KB
#define RAW_ENC_RELEASE_MS 10000             // close an encoder (frees ~38 KB internal RAM) after this long unused

struct Encoder {
  TaskHandle_t  task = nullptr;
  camera_fb_t  *fb = nullptr;                // lent by loop(), returned by the encoder
  uint32_t      seq = 0;                     // capture order, so late finishers can't go backwards
  volatile bool busy = false;
};
static Encoder s_enc[RAW_ENCODERS];
static uint32_t          s_seq = 0;          // frames handed out (loop only)
static uint32_t          s_pubSeq = 0;       // newest published frame (under s_jpgMtx)
static volatile uint32_t s_wantJpegMs = 0;   // last time anyone asked for a JPEG
static uint32_t          s_encUs = 0, s_encN = 0;   // encode-time stats (under lock())

static uint32_t s_rateT0 = 0, s_pubSeen = 0, s_trkN = 0;

// ---------------------------------------------------------------- camera

static camera_config_t camConfig(pixformat_t pf, framesize_t fs) {
  camera_config_t c = {};
  c.pin_pwdn = CAM_PWDN_PIN;   c.pin_reset = CAM_RESET_PIN;
  c.pin_xclk = CAM_XCLK_PIN;   c.pin_sccb_sda = CAM_SIOD_PIN; c.pin_sccb_scl = CAM_SIOC_PIN;
  c.pin_d7 = CAM_Y9_PIN; c.pin_d6 = CAM_Y8_PIN; c.pin_d5 = CAM_Y7_PIN; c.pin_d4 = CAM_Y6_PIN;
  c.pin_d3 = CAM_Y5_PIN; c.pin_d2 = CAM_Y4_PIN; c.pin_d1 = CAM_Y3_PIN; c.pin_d0 = CAM_Y2_PIN;
  c.pin_vsync = CAM_VSYNC_PIN; c.pin_href = CAM_HREF_PIN; c.pin_pclk = CAM_PCLK_PIN;
  c.xclk_freq_hz = 20000000;         // GC2145: 34.5 fps at QVGA; 10 MHz halves it
  c.ledc_timer = LEDC_TIMER_0;  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = pf;
  c.frame_size = fs;
  c.jpeg_quality = 8;                // hardware JPEG only: lower = better
  c.fb_count = 2;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;  // always newest frame, low latency
  return c;
}

static void encoderTask(void *);

bool visionInit() {
  // Try hardware JPEG first, at the largest size we use so buffers fit (see visionApplySensor).
  camera_config_t c = camConfig(PIXFORMAT_JPEG, FRAMESIZE_VGA);
  esp_err_t err = esp_camera_init(&c);
  if (err == ESP_ERR_NOT_SUPPORTED) {
    // Sensor answered but has no JPEG engine (GC2145): run it raw at 320x240.
    s_hwJpeg = false;
    c = camConfig(PIXFORMAT_RGB565, FRAMESIZE_QVGA);
    c.fb_count = RAW_FB_COUNT;       // 5 x 150 KB in PSRAM
    err = esp_camera_init(&c);
  }
  if (err != ESP_OK) {
    Serial.printf("[cam] init failed: 0x%x\n", err);
    return false;
  }
  sensor_t *s = esp_camera_sensor_get();
  camera_sensor_info_t *info = esp_camera_sensor_get_info(&s->id);
  if (info) s_sensorName = info->name;
  Serial.printf("[cam] sensor %s (PID 0x%02x), %s\n", s_sensorName, s->id.PID,
                s_hwJpeg ? "hardware JPEG" : "raw RGB565 320x240 + software JPEG for video");

  s_rgb     = (uint8_t *)ps_malloc(DET_W * DET_H * 3);
  s_mask    = (uint8_t *)ps_malloc(DET_W * DET_H);
  s_maskPub = (uint8_t *)ps_malloc(DET_W * DET_H);
  s_queue   = (uint16_t *)ps_malloc(DET_W * DET_H * 2);   // PSRAM: 38 KB of SRAM is too precious (WiFi), and masks are sparse
  s_jpgMtx  = xSemaphoreCreateMutex();
  if (!s_rgb || !s_mask || !s_maskPub || !s_queue || !s_jpgMtx) {
    Serial.println("[cam] buffer alloc failed (PSRAM?)");
    return false;
  }
  memset(s_maskPub, 0, DET_W * DET_H);
  visionApplySensor();
  return true;
}

bool        visionHwJpeg()     { return s_hwJpeg; }
const char *visionSensorName() { return s_sensorName; }

void visionApplySensor() {
  lock(); Settings st = g.set; unlock();
  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    s->set_vflip(s, st.vflip);
    s->set_hmirror(s, st.hmirror);
    if (s->id.PID == GC2145_PID) {
      // esp32-camera's gc2145 set_vflip() is broken: set_reg_bits(.., 0x17, offset 0, mask 0x02, 1) always writes 0,
      // so Flip did nothing (2026-12-17). Write P0 reg 0x17 (analog mode 1) directly: bit0 = mirror, bit1 = upside down.
      s->set_reg(s, 0xfe, 0xff, 0x00);                                   // register page 0
      s->set_reg(s, 0x17, 0x03, (st.vflip ? 0x02 : 0) | (st.hmirror ? 0x01 : 0));
    }
    if (s_hwJpeg) {                  // raw sensors stay at 320x240: the GC2145 only does 12 fps at VGA
      framesize_t fs = st.hd ? FRAMESIZE_VGA : FRAMESIZE_QVGA;
      if (s->status.framesize != fs) s->set_framesize(s, fs);
    }
  }
  pinMode(CAM_IR_PIN, OUTPUT);
  digitalWrite(CAM_IR_PIN, st.ir ? HIGH : LOW);
}

// ---------------------------------------------------------------- JPEG publish

static void publishJpeg(const uint8_t *data, size_t len, uint32_t seq) {
  if (xSemaphoreTake(s_jpgMtx, pdMS_TO_TICKS(20)) != pdTRUE) return;
  if (seq <= s_pubSeq) { xSemaphoreGive(s_jpgMtx); return; }   // a newer frame beat us
  s_pubSeq = seq;
  if (len > s_jpgCap) {
    free(s_jpg);
    s_jpgCap = len + 8192;
    s_jpg = (uint8_t *)ps_malloc(s_jpgCap);
    if (!s_jpg) s_jpgCap = 0;
  }
  if (s_jpg) { memcpy(s_jpg, data, len); s_jpgLen = len; s_frameNo++; }
  xSemaphoreGive(s_jpgMtx);
}

// ---------------------------------------------------------------- JPEG decode (hardware-JPEG path)

struct DecCtx { const uint8_t *src; size_t len; bool sizeOk; };

static size_t decRead(void *arg, size_t index, uint8_t *buf, size_t len) {
  DecCtx *c = (DecCtx *)arg;
  if (index >= c->len) return 0;
  if (index + len > c->len) len = c->len - index;
  if (buf) memcpy(buf, c->src + index, len);
  return len;
}

static bool decWrite(void *arg, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
  DecCtx *c = (DecCtx *)arg;
  if (!data) {                       // start (x=y=0, w/h = output size) or end call
    if (x == 0 && y == 0) c->sizeOk = (w == DET_W && h == DET_H);
    return c->sizeOk;
  }
  for (uint16_t r = 0; r < h; r++) { // data is an RGB888 block, row-major
    uint16_t yy = y + r;
    if (yy >= DET_H) break;
    int cw = (x + w > DET_W) ? DET_W - x : w;
    if (cw > 0) memcpy(s_rgb + (yy * DET_W + x) * 3, data + r * w * 3, cw * 3);
  }
  return true;
}

// ---------------------------------------------------------------- RGB565 shrink (raw path)

// Big-endian RGB565 frame (as the driver delivers it) -> DET_W x DET_H RGB888 in s_rgb.
// Each output pixel is the average of a 2x2 patch, which also cuts sensor noise.
static bool shrinkRgb565(const camera_fb_t *fb) {
  const int f = fb->width / DET_W;
  if (f < 2 || fb->height / DET_H != f) return false;
  const int stride = fb->width * 2;
  uint8_t *o = s_rgb;
  for (int y = 0; y < DET_H; y++) {
    const uint8_t *r0 = fb->buf + (y * f) * stride;
    const uint8_t *r1 = r0 + stride;
    for (int x = 0; x < DET_W; x++) {
      const int i = x * f * 2;
      uint16_t a = (r0[i] << 8) | r0[i + 1], b = (r0[i + 2] << 8) | r0[i + 3];
      uint16_t c = (r1[i] << 8) | r1[i + 1], d = (r1[i + 2] << 8) | r1[i + 3];
      uint16_t R = (a >> 11) + (b >> 11) + (c >> 11) + (d >> 11);                       // 4 x 0..31
      uint16_t G = ((a >> 5) & 63) + ((b >> 5) & 63) + ((c >> 5) & 63) + ((d >> 5) & 63); // 4 x 0..63
      uint16_t B = (a & 31) + (b & 31) + (c & 31) + (d & 31);
      *o++ = (R * 255) / 124;
      *o++ = (G * 255) / 252;
      *o++ = (B * 255) / 124;
    }
  }
  return true;
}

// ---------------------------------------------------------------- tracker

// OpenCV-style HSV: H 0..179, S/V 0..255
static inline bool hsvMatch(uint8_t r, uint8_t g_, uint8_t b, const Settings &t) {
  uint8_t mx = max(r, max(g_, b)), mn = min(r, min(g_, b));
  if (mx < t.vmin || mx == 0) return false;
  int d = mx - mn;
  if ((d * 255) / mx < t.smin) return false;
  int h;
  if (d == 0)        h = 0;
  else if (mx == r)  h = (30 * (g_ - b)) / d;
  else if (mx == g_) h = 60 + (30 * (b - r)) / d;
  else               h = 120 + (30 * (r - g_)) / d;
  if (h < 0) h += 180;
  return (t.hmin <= t.hmax) ? (h >= t.hmin && h <= t.hmax)
                            : (h >= t.hmin || h <= t.hmax);   // wraps (red)
}

// One connected region of matching pixels (8-connected).
struct Blob { uint32_t n = 0, sx = 0, sy = 0; int x0 = DET_W, y0 = DET_H, x1 = -1, y1 = -1; };

// Flood-fill from `seed`, turning every connected pixel with value `from` into `to`.
static Blob flood(uint8_t *m, int seed, uint8_t from, uint8_t to) {
  Blob b;
  int head = 0, tail = 0;
  s_queue[tail++] = seed; m[seed] = to;
  while (head < tail) {
    int i = s_queue[head++], x = i % DET_W, y = i / DET_W;
    b.n++; b.sx += x; b.sy += y;
    if (x < b.x0) b.x0 = x; if (x > b.x1) b.x1 = x;
    if (y < b.y0) b.y0 = y; if (y > b.y1) b.y1 = y;
    for (int dy = -1; dy <= 1; dy++) {
      int ny = y + dy;
      if (ny < 0 || ny >= DET_H) continue;
      for (int dx = -1; dx <= 1; dx++) {
        int nx = x + dx;
        if (nx < 0 || nx >= DET_W) continue;
        int j = ny * DET_W + nx;
        if (m[j] == from) { m[j] = to; s_queue[tail++] = j; }   // each pixel is queued once
      }
    }
  }
  return b;
}

// Threshold the frame, then follow only the LARGEST connected blob of band colour.
// Scattered background pixels of a similar hue no longer drag the target position.
static void track(uint32_t now) {
  lock(); Settings st = g.set; unlock();

  const uint8_t *p = s_rgb;
  uint8_t *m = s_mask;
  for (int i = 0; i < DET_W * DET_H; i++, p += 3) m[i] = hsvMatch(p[0], p[1], p[2], st) ? 1 : 0;

  Blob best; int bestSeed = -1;
  for (int i = 0; i < DET_W * DET_H; i++) {
    if (m[i] != 1) continue;
    Blob b = flood(m, i, 1, 2);
    if (b.n > best.n) { best = b; bestSeed = i; }
  }
  if (bestSeed >= 0) flood(m, bestSeed, 2, 255);          // mark the winner for the mask view
  for (int i = 0; i < DET_W * DET_H; i++) if (m[i] == 2) m[i] = 90;   // other matches: grey

  Target t;
  t.t_ms = now;
  t.pixels = best.n > 65535 ? 65535 : best.n;
  t.valid = best.n >= st.min_px;
  if (t.valid) {
    int cx = best.sx / best.n;
    t.x = constrain((cx - DET_W / 2) * 100 / (DET_W / 2), -100, 100);
    t.size = (uint8_t)min(255.0f, sqrtf((float)best.n / (DET_W * DET_H)) * 255.0f);
    t.bx0 = best.x0; t.by0 = best.y0; t.bx1 = best.x1; t.by1 = best.y1;
  }
  lock(); g.target = t; unlock();

  memcpy(s_maskPub, s_mask, DET_W * DET_H);   // debug view only; tearing is fine
  s_trkN++;
}

// ---------------------------------------------------------------- main step

// Stream fps = JPEGs published per second; track fps = frames tracked per second.
static void updateRates(uint32_t now) {
  if (now - s_rateT0 < 1000) return;
  uint32_t pub = s_frameNo, dt = now - s_rateT0;
  float fps = (pub - s_pubSeen) * 1000.0f / dt;
  float tfps = s_trkN * 1000.0f / dt;
  lock();
  g.fps = fps;
  if (!s_hwJpeg) g.track_fps = tfps;
  g.enc_ms = s_encN ? s_encUs / 1000.0f / s_encN : 0;
  s_encUs = 0; s_encN = 0;
  unlock();
  s_pubSeen = pub; s_trkN = 0; s_rateT0 = now;
}

void visionStep() {
  if (s_stopped) { delay(20); return; }
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { delay(5); return; }
  uint32_t now = millis();
  s_frameW = fb->width;

  if (s_hwJpeg) {
    publishJpeg(fb->buf, fb->len, ++s_seq);   // tracker task decodes it
    esp_camera_fb_return(fb);                 // hand the buffer straight back
  } else {
    if (shrinkRgb565(fb)) track(now);
    // Lend the frame to a free encoder if someone is watching; otherwise return it.
    // Signed: the viewer task may stamp s_wantJpegMs a moment *after* our `now`.
    Encoder *e = nullptr;
    if ((int32_t)(now - s_wantJpegMs) < RAW_JPEG_IDLE_MS)
      for (auto &c : s_enc) if (c.task && !c.busy) { e = &c; break; }
    if (e) {
      e->fb = fb; e->seq = ++s_seq; e->busy = true;
      xTaskNotifyGive(e->task);
    } else {
      esp_camera_fb_return(fb);
    }
  }
  updateRates(now);
}

// Hardware-JPEG path: the tracker runs in its own task on the newest published frame,
// so slow decoding never holds up the camera or the video stream (it just skips frames).
static void trackerTask(void *) {
  uint8_t *buf = nullptr; size_t cap = 0; uint32_t seen = 0;
  uint32_t n = 0, t0 = millis();
  for (;;) {
    size_t len = visionCopyJpeg(&buf, &cap, &seen, 1000);
    if (!len) continue;
    uint32_t now = millis();
    DecCtx ctx{buf, len, false};
    jpg_scale_t scale = s_frameW >= DET_W * 4 ? JPG_SCALE_4X : JPG_SCALE_2X;
    if (esp_jpg_decode(len, scale, decRead, decWrite, &ctx) == ESP_OK && ctx.sizeOk) {
      track(now);
      n++;
    }
    if (now - t0 >= 1000) {
      float tfps = n * 1000.0f / (now - t0);
      lock(); g.track_fps = tfps; unlock();
      n = 0; t0 = now;
    }
  }
}

// Raw path: software JPEG for the video stream, with Espressif's SIMD encoder
// (esp_new_jpeg, vendor/esp_new_jpeg): ~31 ms per 320x240 frame vs ~68 ms for fmt2jpg.
// Each encoder task has its own handle, so the two run fully in parallel.
static void encoderTask(void *arg) {
  Encoder *e = (Encoder *)arg;
  uint8_t *out = (uint8_t *)ps_malloc(RAW_JPEG_CAP);
  uint8_t *aligned = nullptr;        // only if a frame buffer is ever not 16-byte aligned
  jpeg_enc_handle_t h = nullptr;
  int hw = 0, hh = 0;
  bool marked = false;
  for (;;) {
    // Idle with nobody watching: close the encoder so its ~38 KB of internal RAM is free
    // for WiFi (and later an ML model). Reopening for the next viewer takes a few ms.
    if (!ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(RAW_ENC_RELEASE_MS))) {
      if (h && !e->busy) { jpeg_enc_close(h); h = nullptr; hw = hh = 0; }
      continue;
    }
    if (!e->busy) continue;
    camera_fb_t *fb = e->fb;
    uint32_t t0 = micros();
    if (!h || hw != fb->width || hh != fb->height) {   // (re)open for this frame size
      if (h) jpeg_enc_close(h);
      h = nullptr;
      jpeg_enc_config_t c = DEFAULT_JPEG_ENC_CONFIG();
      c.width = fb->width; c.height = fb->height;
      c.src_type = JPEG_PIXEL_FORMAT_RGB565_BE;       // what esp32-camera delivers
      c.subsampling = JPEG_SUBSAMPLE_420;
      c.quality = RAW_JPEG_QUALITY;
      int r = jpeg_enc_open(&c, &h);
      if (r != JPEG_ERR_OK) { Serial.printf("[cam] jpeg_enc_open failed: %d\n", r); h = nullptr; }
      else if (!marked) { marked = true; memMark(e == &s_enc[0] ? "JPEG encoder 0 (first viewer)" : "JPEG encoder 1 (first viewer)"); }
      hw = fb->width; hh = fb->height;
    }
    const uint8_t *src = fb->buf;
    if (((uintptr_t)src & 15) && fb->len <= 320 * 240 * 2) {   // encoder needs 16-byte alignment
      if (!aligned) aligned = (uint8_t *)jpeg_calloc_align(320 * 240 * 2, 16);
      if (aligned) { memcpy(aligned, src, fb->len); src = aligned; }
    }
    int outLen = 0;
    bool ok = h && out && ((uintptr_t)src & 15) == 0 &&
              jpeg_enc_process(h, src, fb->len, out, RAW_JPEG_CAP, &outLen) == JPEG_ERR_OK && outLen > 0;
    uint32_t us = micros() - t0;
    esp_camera_fb_return(fb);        // give the buffer back to the camera before publishing
    if (ok) publishJpeg(out, outLen, e->seq);
    lock(); s_encUs += us; s_encN++; unlock();
    e->fb = nullptr;
    e->busy = false;
  }
}

// Stop the camera before an OTA update. While the update runs, loop() is busy inside
// ArduinoOTA.handle() and nobody collects frames; the driver's cam_task then overflows its
// stack on the buffer-full path and the board panics. Wait for encoders to hand their
// borrowed frames back, then shut the driver down. Called from loop() (OTA onStart).
void visionStop() {
  if (s_stopped) return;
  s_stopped = true;
  for (int k = 0; k < 50; k++) {                 // up to 0.5 s
    bool busy = false;
    for (auto &e : s_enc) busy |= e.busy;
    if (!busy) break;
    delay(10);
  }
  esp_camera_deinit();
}

void visionStartTracker() {
  if (s_hwJpeg) {
    // Core 1 (WiFi lives on core 0), same priority as loop(); loop mostly sleeps in fb_get.
    TaskHandle_t th = nullptr;
    xTaskCreatePinnedToCore(trackerTask, "tracker", 8192, nullptr, 1, &th, 1);
    memTask("tracker", th, 8192);
  } else {
    // Tracking is inline in loop() on core 1. One encoder per core at priority 1:
    // below WiFi on core 0, and below loop() on core 1, which we raise to 2 here
    // (this runs inside setup(), i.e. in the Arduino loop task) so tracking always
    // preempts encoding and keeps its full frame rate.
    vTaskPrioritySet(nullptr, 2);
    for (int i = 0; i < RAW_ENCODERS; i++)
      xTaskCreatePinnedToCore(encoderTask, i ? "jpegenc1" : "jpegenc0", 12288, &s_enc[i], 1,
                              &s_enc[i].task, i % 2);
    for (int i = 0; i < RAW_ENCODERS; i++) memTask(i ? "jpeg encoder 1" : "jpeg encoder 0", s_enc[i].task, 12288);
  }
}

size_t visionCopyJpeg(uint8_t **buf, size_t *cap, uint32_t *seen, uint32_t timeout_ms) {
  uint32_t t0 = millis();
  s_wantJpegMs = t0;                 // keeps the raw-path encoder running while someone watches
  while (s_frameNo == *seen) {
    s_wantJpegMs = millis();
    if (millis() - t0 > timeout_ms) return 0;
    delay(5);
  }
  size_t len = 0;
  if (xSemaphoreTake(s_jpgMtx, pdMS_TO_TICKS(100)) == pdTRUE) {
    if (s_jpgLen > *cap) {
      free(*buf);
      *cap = s_jpgLen + 8192;
      *buf = (uint8_t *)ps_malloc(*cap);
      if (!*buf) *cap = 0;
    }
    if (*buf) { memcpy(*buf, s_jpg, s_jpgLen); len = s_jpgLen; }
    *seen = s_frameNo;
    xSemaphoreGive(s_jpgMtx);
  }
  return len;
}

bool visionCopyMask(uint8_t *out) {
  if (!s_maskPub) return false;
  // 19 KB copy inside a spinlock would be too long; the mask is only a debug view,
  // so a torn frame is acceptable.
  memcpy(out, s_maskPub, DET_W * DET_H);
  return true;
}
