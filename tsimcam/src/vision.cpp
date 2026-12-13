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
//   encoder task (core 0): only while someone is watching the video, compress the
//           newest frame to JPEG in software and publish it for the stream.
//
// Tracking: HSV threshold -> centroid / size / bbox, the same for both sensors.

#include "vision.h"
#include "config.h"
#include "state.h"
#include "esp_camera.h"
#include "esp_jpg_decode.h"
#include "img_converters.h"

static uint8_t *s_rgb  = nullptr;            // DET_W*DET_H*3 frame the tracker works on
static uint8_t *s_mask = nullptr;            // DET_W*DET_H working mask
static uint8_t *s_maskPub = nullptr;         // copy for /mask.bmp

static SemaphoreHandle_t s_jpgMtx;
static uint8_t  *s_jpg = nullptr;            // latest JPEG for streaming
static size_t    s_jpgLen = 0, s_jpgCap = 0;
static volatile uint32_t s_frameNo = 0;      // bumps on every published JPEG
static volatile uint16_t s_frameW = 640;

static bool        s_hwJpeg = true;          // sensor makes JPEG itself
static const char *s_sensorName = "none";

// raw path: hand-off of one RGB565 frame from loop() to the encoder task
static TaskHandle_t      s_encTask = nullptr;
static uint8_t          *s_raw = nullptr;
static size_t            s_rawLen = 0;
static uint16_t          s_rawW = 0, s_rawH = 0;
static volatile bool     s_rawFull = false;  // set by loop, cleared by encoder when done
static volatile uint32_t s_wantJpegMs = 0;   // last time anyone asked for a JPEG
#define RAW_JPEG_QUALITY  50                 // fmt2jpg: 1..100, higher = better (12 was very blocky)
#define RAW_JPEG_IDLE_MS  2000               // stop encoding this long after the last viewer
#define RAW_JPEG_CAP      (96 * 1024)        // encoder output buffer; QVGA q12 is ~3-20 KB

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
  s_jpgMtx  = xSemaphoreCreateMutex();
  if (!s_hwJpeg) s_raw = (uint8_t *)ps_malloc(320 * 240 * 2);
  if (!s_rgb || !s_mask || !s_maskPub || !s_jpgMtx || (!s_hwJpeg && !s_raw)) {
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
    if (s_hwJpeg) {                  // raw sensors stay at 320x240: VGA software JPEG is < 4 fps
      framesize_t fs = st.hd ? FRAMESIZE_VGA : FRAMESIZE_QVGA;
      if (s->status.framesize != fs) s->set_framesize(s, fs);
    }
  }
  pinMode(CAM_IR_PIN, OUTPUT);
  digitalWrite(CAM_IR_PIN, st.ir ? HIGH : LOW);
}

// ---------------------------------------------------------------- JPEG publish

static void publishJpeg(const uint8_t *data, size_t len) {
  if (xSemaphoreTake(s_jpgMtx, pdMS_TO_TICKS(20)) != pdTRUE) return;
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

static void track(uint32_t now) {
  lock(); Settings st = g.set; unlock();

  uint32_t n = 0, sx = 0, sy = 0;
  int x0 = DET_W, y0 = DET_H, x1 = -1, y1 = -1;
  const uint8_t *p = s_rgb;
  uint8_t *m = s_mask;
  for (int y = 0; y < DET_H; y++) {
    for (int x = 0; x < DET_W; x++, p += 3, m++) {
      if (hsvMatch(p[0], p[1], p[2], st)) {
        *m = 255; n++; sx += x; sy += y;
        if (x < x0) x0 = x; if (x > x1) x1 = x;
        if (y < y0) y0 = y; if (y > y1) y1 = y;
      } else {
        *m = 0;
      }
    }
  }

  Target t;
  t.t_ms = now;
  t.pixels = n > 65535 ? 65535 : n;
  t.valid = n >= st.min_px;
  if (t.valid) {
    int cx = sx / n;
    t.x = constrain((cx - DET_W / 2) * 100 / (DET_W / 2), -100, 100);
    t.size = (uint8_t)min(255.0f, sqrtf((float)n / (DET_W * DET_H)) * 255.0f);
    t.bx0 = x0; t.by0 = y0; t.bx1 = x1; t.by1 = y1;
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
  lock(); g.fps = fps; if (!s_hwJpeg) g.track_fps = tfps; unlock();
  s_pubSeen = pub; s_trkN = 0; s_rateT0 = now;
}

void visionStep() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { delay(5); return; }
  uint32_t now = millis();
  s_frameW = fb->width;

  if (s_hwJpeg) {
    publishJpeg(fb->buf, fb->len);   // tracker task decodes it
  } else {
    if (shrinkRgb565(fb)) track(now);
    // Pass the frame to the encoder if a viewer wants video and the encoder is free.
    // Signed: the viewer task may stamp s_wantJpegMs a moment *after* our `now`.
    if (s_encTask && !s_rawFull && (int32_t)(now - s_wantJpegMs) < RAW_JPEG_IDLE_MS &&
        fb->len <= 320 * 240 * 2) {
      memcpy(s_raw, fb->buf, fb->len);
      s_rawLen = fb->len; s_rawW = fb->width; s_rawH = fb->height;
      s_rawFull = true;
      xTaskNotifyGive(s_encTask);
    }
  }
  esp_camera_fb_return(fb);          // hand the buffer straight back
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

// Raw path: software JPEG for the video stream (~66 ms per 320x240 frame).
struct EncOut { uint8_t *buf; size_t len; bool overflow; };

static size_t encWrite(void *arg, size_t index, const void *data, size_t len) {
  EncOut *o = (EncOut *)arg;
  if (index + len > RAW_JPEG_CAP) { o->overflow = true; return 0; }
  memcpy(o->buf + index, data, len);
  o->len = index + len;
  return len;
}

static void encoderTask(void *) {
  uint8_t *out = (uint8_t *)ps_malloc(RAW_JPEG_CAP);
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (!s_rawFull) continue;
    EncOut o{out, 0, false};
    if (out && fmt2jpg_cb(s_raw, s_rawLen, s_rawW, s_rawH, PIXFORMAT_RGB565, RAW_JPEG_QUALITY, encWrite, &o)
        && !o.overflow && o.len) {
      publishJpeg(out, o.len);
    }
    s_rawFull = false;
  }
}

void visionStartTracker() {
  if (s_hwJpeg) {
    // Core 1 (WiFi lives on core 0), same priority as loop(); loop mostly sleeps in fb_get.
    xTaskCreatePinnedToCore(trackerTask, "tracker", 8192, nullptr, 1, nullptr, 1);
  } else {
    // Tracking is inline in loop() on core 1; JPEG encoding gets core 0 below WiFi's priority.
    xTaskCreatePinnedToCore(encoderTask, "jpegenc", 12288, nullptr, 1, &s_encTask, 0);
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
