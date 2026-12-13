// HTTP API
//   port 80:  /            control page
//             /cmd?t=&s=&e=&m=   app heartbeat + drive command (returns status JSON)
//             /status      status JSON
//             /config?hmin=&hmax=&smin=&vmin=&minpx=&ir=&vflip=&hmirror=&hd=&save=1
//             /capture.jpg latest frame
//             /mask.bmp    tracker mask (160x120, white = band colour)
//   port 81:  /stream      MJPEG

#include <Arduino.h>
#include <WiFi.h>
#include "esp_http_server.h"
#include "config.h"
#include "state.h"
#include "vision.h"
#include "web.h"
#include "page.h"

static httpd_handle_t s_main = nullptr, s_stream = nullptr;

// ---------------------------------------------------------------- helpers

static bool qInt(const char *q, const char *key, int *out) {
  char v[16];
  if (!q || httpd_query_key_value(q, key, v, sizeof v) != ESP_OK) return false;
  *out = atoi(v);
  return true;
}

static void getQuery(httpd_req_t *req, char *buf, size_t n) {
  buf[0] = 0;
  if (httpd_req_get_url_query_len(req) + 1 > n || httpd_req_get_url_query_str(req, buf, n) != ESP_OK) buf[0] = 0;
}

static esp_err_t sendJson(httpd_req_t *req, const char *json) {
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_sendstr(req, json);
}

static esp_err_t sendStatus(httpd_req_t *req) {
  uint32_t now = millis();
  lock(); Shared s = g; unlock();
  bool tgt = s.target.valid && now - s.target.t_ms < TARGET_TIMEOUT_MS;
  bool alive = s.cmd.t_ms && now - s.cmd.t_ms < APP_TIMEOUT_MS;
  char j[800];
  snprintf(j, sizeof j,
    "{\"fps\":%.1f,\"tfps\":%.1f,"
    "\"tgt\":{\"v\":%d,\"x\":%d,\"sz\":%u,\"px\":%u,\"b\":[%u,%u,%u,%u]},"
    "\"app\":{\"alive\":%d,\"t\":%d,\"s\":%d,\"e\":%d,\"m\":%u},"
    "\"stm\":{\"v\":%d,\"mode\":%u,\"flags\":%u,\"dist\":%u,\"batt\":%.1f,\"ok\":%lu,\"bad\":%lu},"
    "\"tx\":%lu,"
    "\"cfg\":{\"hmin\":%u,\"hmax\":%u,\"smin\":%u,\"vmin\":%u,\"minpx\":%u,\"ir\":%d,\"vflip\":%d,\"hmirror\":%d,\"hd\":%d},"
    "\"cam\":{\"name\":\"%s\",\"hwjpeg\":%d},"
    "\"wifi\":{\"clients\":%d,\"sta\":\"%s\"},\"heap\":%u,\"psram\":%u}",
    s.fps, s.track_fps,
    tgt, s.target.x, s.target.size, s.target.pixels, s.target.bx0, s.target.by0, s.target.bx1, s.target.by1,
    alive, s.cmd.throttle, s.cmd.steer, s.cmd.estop, s.cmd.mode_req,
    s.tele.valid, s.tele.mode, s.tele.flags, s.tele.dist_cm, s.tele.batt_dv / 10.0f,
    (unsigned long)s.tele.rx_ok, (unsigned long)s.tele.rx_bad,
    (unsigned long)s.tx_frames,
    s.set.hmin, s.set.hmax, s.set.smin, s.set.vmin, s.set.min_px, s.set.ir, s.set.vflip, s.set.hmirror, s.set.hd,
    visionSensorName(), visionHwJpeg(),
    WiFi.softAPgetStationNum(),
    WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "",
    ESP.getFreeHeap(), ESP.getFreePsram());
  return sendJson(req, j);
}

// ---------------------------------------------------------------- handlers

static esp_err_t hIndex(httpd_req_t *req) {
  Serial.println("[web] control page requested");
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, PAGE_HTML, sizeof(PAGE_HTML) - 1);
}

static esp_err_t hCmd(httpd_req_t *req) {
  char q[96]; getQuery(req, q, sizeof q);
  int t = 0, s = 0, e = 0, m = 0;
  qInt(q, "t", &t); qInt(q, "s", &s); qInt(q, "e", &e);
  bool hasMode = qInt(q, "m", &m) && m >= MODE_IDLE && m <= MODE_FOLLOW;
  uint32_t now = millis();
  lock();
  g.cmd.throttle = constrain(t, -100, 100);
  g.cmd.steer = constrain(s, -100, 100);
  g.cmd.estop = e != 0;
  if (hasMode) { g.cmd.mode_req = m; g.cmd.mode_t_ms = now; }
  g.cmd.t_ms = now;
  unlock();
  return sendStatus(req);
}

static esp_err_t hStatus(httpd_req_t *req) { return sendStatus(req); }

static esp_err_t hConfig(httpd_req_t *req) {
  char q[192]; getQuery(req, q, sizeof q);
  int v;
  lock();
  Settings &st = g.set;
  if (qInt(q, "hmin", &v))    st.hmin = constrain(v, 0, 179);
  if (qInt(q, "hmax", &v))    st.hmax = constrain(v, 0, 179);
  if (qInt(q, "smin", &v))    st.smin = constrain(v, 0, 255);
  if (qInt(q, "vmin", &v))    st.vmin = constrain(v, 0, 255);
  if (qInt(q, "minpx", &v))   st.min_px = constrain(v, 1, DET_W * DET_H);
  if (qInt(q, "ir", &v))      st.ir = v != 0;
  if (qInt(q, "vflip", &v))   st.vflip = v != 0;
  if (qInt(q, "hmirror", &v)) st.hmirror = v != 0;
  if (qInt(q, "hd", &v))      st.hd = v != 0;
  unlock();
  visionApplySensor();
  if (qInt(q, "save", &v) && v) settingsSave();
  return sendStatus(req);
}

static esp_err_t hCapture(httpd_req_t *req) {
  uint8_t *buf = nullptr; size_t cap = 0; uint32_t seen = 0;
  size_t len = visionCopyJpeg(&buf, &cap, &seen, 1000);
  if (!len) { free(buf); httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no frame"); return ESP_FAIL; }
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  esp_err_t r = httpd_resp_send(req, (const char *)buf, len);
  free(buf);
  return r;
}

static esp_err_t hMask(httpd_req_t *req) {
  // 8-bit grayscale BMP, bottom-up rows (160 is already a multiple of 4)
  const uint32_t palSz = 256 * 4, pixSz = DET_W * DET_H, off = 54 + palSz, fileSz = off + pixSz;
  uint8_t *bmp = (uint8_t *)ps_malloc(fileSz);
  uint8_t *mask = (uint8_t *)ps_malloc(pixSz);
  if (!bmp || !mask || !visionCopyMask(mask)) {
    free(bmp); free(mask);
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no mask"); return ESP_FAIL;
  }
  memset(bmp, 0, 54);
  auto w32 = [&](int o, uint32_t v) { bmp[o] = v; bmp[o+1] = v >> 8; bmp[o+2] = v >> 16; bmp[o+3] = v >> 24; };
  bmp[0] = 'B'; bmp[1] = 'M'; w32(2, fileSz); w32(10, off);
  w32(14, 40); w32(18, DET_W); w32(22, DET_H); bmp[26] = 1; bmp[28] = 8; w32(34, pixSz); w32(46, 256);
  for (int i = 0; i < 256; i++) { bmp[54+i*4] = bmp[55+i*4] = bmp[56+i*4] = i; bmp[57+i*4] = 0; }
  for (int y = 0; y < DET_H; y++) memcpy(bmp + off + y * DET_W, mask + (DET_H - 1 - y) * DET_W, DET_W);
  httpd_resp_set_type(req, "image/bmp");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  esp_err_t r = httpd_resp_send(req, (const char *)bmp, fileSz);
  free(bmp); free(mask);
  return r;
}

#define BOUNDARY "g7robocarframe"
static esp_err_t hStream(httpd_req_t *req) {
  httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=" BOUNDARY);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  uint8_t *buf = nullptr; size_t cap = 0; uint32_t seen = 0, frames = 0;
  char hdr[96];
  esp_err_t r = ESP_OK;
  Serial.println("[web] video stream started");
  while (r == ESP_OK) {
    size_t len = visionCopyJpeg(&buf, &cap, &seen, 2000);
    if (!len) { Serial.println("[web] stream: no new frame in 2 s"); continue; }
    int n = snprintf(hdr, sizeof hdr, "\r\n--" BOUNDARY "\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", len);
    r = httpd_resp_send_chunk(req, hdr, n);
    if (r == ESP_OK) r = httpd_resp_send_chunk(req, (const char *)buf, len);
    if (r == ESP_OK) frames++;
  }
  Serial.printf("[web] video stream ended after %lu frames\n", (unsigned long)frames);
  free(buf);
  return r;
}

// ---------------------------------------------------------------- init

void webInit() {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.server_port = 80;
  c.ctrl_port = 32768;
  c.max_open_sockets = 5;
  c.lru_purge_enable = true;
  c.stack_size = 6144;
  if (httpd_start(&s_main, &c) == ESP_OK) {
    const httpd_uri_t uris[] = {
      {"/", HTTP_GET, hIndex, nullptr},
      {"/cmd", HTTP_GET, hCmd, nullptr},
      {"/status", HTTP_GET, hStatus, nullptr},
      {"/config", HTTP_GET, hConfig, nullptr},
      {"/capture.jpg", HTTP_GET, hCapture, nullptr},
      {"/mask.bmp", HTTP_GET, hMask, nullptr},
    };
    for (auto &u : uris) httpd_register_uri_handler(s_main, &u);
  }

  httpd_config_t c2 = HTTPD_DEFAULT_CONFIG();
  c2.server_port = 81;
  c2.ctrl_port = 32769;
  c2.max_open_sockets = 3;
  c2.lru_purge_enable = true;
  c2.stack_size = 6144;
  if (httpd_start(&s_stream, &c2) == ESP_OK) {
    httpd_uri_t u = {"/stream", HTTP_GET, hStream, nullptr};
    httpd_register_uri_handler(s_stream, &u);
  }
  Serial.println("[web] http :80 (control), :81/stream (video)");
}
