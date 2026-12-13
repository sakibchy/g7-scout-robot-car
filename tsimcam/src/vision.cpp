// Camera capture + coloured-band tracker.
//
// loop(): grab a VGA/QVGA JPEG -> publish it for the MJPEG stream.
// tracker task: decode the newest frame at 1/4 or 1/2 scale (always 160x120 RGB888) -> HSV threshold -> centroid / size / bbox.

#include "vision.h"
#include "config.h"
#include "state.h"
#include "esp_camera.h"
#include "esp_jpg_decode.h"

static uint8_t *s_rgb  = nullptr;            // DET_W*DET_H*3 decoded frame
static uint8_t *s_mask = nullptr;            // DET_W*DET_H working mask
static uint8_t *s_maskPub = nullptr;         // copy for /mask.bmp

static SemaphoreHandle_t s_jpgMtx;
static uint8_t  *s_jpg = nullptr;            // latest JPEG for streaming
static size_t    s_jpgLen = 0, s_jpgCap = 0;
static volatile uint32_t s_frameNo = 0;
static volatile uint16_t s_frameW = 640;

static uint32_t s_fpsT0 = 0, s_fpsN = 0;

// ---------------------------------------------------------------- camera

bool visionInit() {
  camera_config_t c = {};
  c.pin_pwdn = CAM_PWDN_PIN;   c.pin_reset = CAM_RESET_PIN;
  c.pin_xclk = CAM_XCLK_PIN;   c.pin_sccb_sda = CAM_SIOD_PIN; c.pin_sccb_scl = CAM_SIOC_PIN;
  c.pin_d7 = CAM_Y9_PIN; c.pin_d6 = CAM_Y8_PIN; c.pin_d5 = CAM_Y7_PIN; c.pin_d4 = CAM_Y6_PIN;
  c.pin_d3 = CAM_Y5_PIN; c.pin_d2 = CAM_Y4_PIN; c.pin_d1 = CAM_Y3_PIN; c.pin_d0 = CAM_Y2_PIN;
  c.pin_vsync = CAM_VSYNC_PIN; c.pin_href = CAM_HREF_PIN; c.pin_pclk = CAM_PCLK_PIN;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_0;  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_VGA;      // init at the largest size we use so buffers fit; see visionApplySensor
  c.jpeg_quality = 8;               // lower = better; 8 gave a crisp image in RoomMonitor
  c.fb_count = 2;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;  // always newest frame, low latency

  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("[cam] init failed: 0x%x\n", err);
    if (err == ESP_ERR_NOT_SUPPORTED) {        // sensor found but no hardware JPEG: identify it
      c.pixel_format = PIXFORMAT_RGB565;
      c.frame_size = FRAMESIZE_QVGA;
      if (esp_camera_init(&c) == ESP_OK) {
        sensor_t *s = esp_camera_sensor_get();
        camera_sensor_info_t *info = esp_camera_sensor_get_info(&s->id);
        Serial.printf("[cam] sensor is %s (PID 0x%02x), no JPEG - this firmware needs an OV2640/OV5640\n",
                      info ? info->name : "unknown", s->id.PID);
        esp_camera_deinit();
      }
    }
    return false;
  }
  sensor_t *s = esp_camera_sensor_get();
  Serial.printf("[cam] sensor PID 0x%02x\n", s->id.PID);

  s_rgb     = (uint8_t *)ps_malloc(DET_W * DET_H * 3);
  s_mask    = (uint8_t *)ps_malloc(DET_W * DET_H);
  s_maskPub = (uint8_t *)ps_malloc(DET_W * DET_H);
  s_jpgMtx  = xSemaphoreCreateMutex();
  if (!s_rgb || !s_mask || !s_maskPub || !s_jpgMtx) {
    Serial.println("[cam] buffer alloc failed (PSRAM?)");
    return false;
  }
  memset(s_maskPub, 0, DET_W * DET_H);
  visionApplySensor();
  return true;
}

void visionApplySensor() {
  lock(); Settings st = g.set; unlock();
  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    s->set_vflip(s, st.vflip);
    s->set_hmirror(s, st.hmirror);
    framesize_t fs = st.hd ? FRAMESIZE_VGA : FRAMESIZE_QVGA;
    if (s->status.framesize != fs) s->set_framesize(s, fs);
  }
  pinMode(CAM_IR_PIN, OUTPUT);
  digitalWrite(CAM_IR_PIN, st.ir ? HIGH : LOW);
}

// ---------------------------------------------------------------- JPEG decode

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
}

// ---------------------------------------------------------------- main step

void visionStep() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { delay(5); return; }
  uint32_t now = millis();

  // 1. publish JPEG for the stream
  if (xSemaphoreTake(s_jpgMtx, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (fb->len > s_jpgCap) {
      free(s_jpg);
      s_jpgCap = fb->len + 8192;
      s_jpg = (uint8_t *)ps_malloc(s_jpgCap);
      if (!s_jpg) s_jpgCap = 0;
    }
    if (s_jpg) { memcpy(s_jpg, fb->buf, fb->len); s_jpgLen = fb->len; s_frameNo++; }
    xSemaphoreGive(s_jpgMtx);
  }

  s_frameW = fb->width;
  esp_camera_fb_return(fb);   // hand the buffer straight back: video runs at camera speed

  // 2. fps
  s_fpsN++;
  if (now - s_fpsT0 >= 1000) {
    float fps = s_fpsN * 1000.0f / (now - s_fpsT0);
    lock(); g.fps = fps; unlock();
    s_fpsN = 0; s_fpsT0 = now;
  }
}

// Tracker runs in its own task on the newest published frame, so slow decoding
// never holds up the camera or the video stream (it just skips frames).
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
      memcpy(s_maskPub, s_mask, DET_W * DET_H);   // debug view only; tearing is fine
      n++;
    }
    if (now - t0 >= 1000) {
      float tfps = n * 1000.0f / (now - t0);
      lock(); g.track_fps = tfps; unlock();
      n = 0; t0 = now;
    }
  }
}

void visionStartTracker() {
  // Core 1 (WiFi lives on core 0), same priority as loop(); loop mostly sleeps in fb_get.
  xTaskCreatePinnedToCore(trackerTask, "tracker", 8192, nullptr, 1, nullptr, 1);
}

size_t visionCopyJpeg(uint8_t **buf, size_t *cap, uint32_t *seen, uint32_t timeout_ms) {
  uint32_t t0 = millis();
  while (s_frameNo == *seen) {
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
