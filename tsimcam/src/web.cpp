// HTTP API
//   port 80:  /            control page
//             /cmd?t=&s=&e=&m=   app heartbeat + drive command (returns status JSON)
//             /status      status JSON
//             /config?hmin=&hmax=&smin=&vmin=&minpx=&ir=&vflip=&hmirror=&hd=&fsz=&trim=&save=1   (fsz: Follow distance, trim: straight trim %)
//             /capture.jpg latest frame
//             /mask.bmp    tracker mask (160x120, white = band colour)
//             /agent?t=&s=&ms=&m=  timed drive pulse for a remote agent (capped; see config.h)
//             /agent?stop=1        cancel the pulse
//             /mem         memory diagnostics
//             /mic         sound level history: last 3 s in 50 ms blocks (dBFS)
//             /guard?arm=0|1&th=dB&clear=1   guard mode settings + event list
//             /guard.jpg?id=N               photo taken at guard event N
//   port 81:  /stream      MJPEG, up to STREAM_MAX_CLIENTS viewers at once (own small server, see below)

#include <Arduino.h>
#include <WiFi.h>
#include "esp_http_server.h"
#include "lwip/sockets.h"
#include "config.h"
#include "state.h"
#include "vision.h"
#include "web.h"
#include "page.h"
#include "mem.h"
#include "sound.h"
#include "feed.h"

static httpd_handle_t s_main = nullptr;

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

// System resources for the page's System card. Slow values are cached.
static uint32_t s_appSize = 0, s_appPart = 0;     // filled once in webInit (getSketchSize hashes the image)
static float chipTempC() {                        // the S3 sensor is reconfigured on each read: sample every 5 s
  static float t = -100; static uint32_t at = 0;
  if (!at || millis() - at > 5000) { float v = temperatureRead(); t = isnan(v) ? -100 : v; at = millis(); }
  return t;
}

static esp_err_t sendStatus(httpd_req_t *req, int drv = 0) {
  uint32_t now = millis();
  lock(); Shared s = g; unlock();
  bool tgt = s.target.valid && now - s.target.t_ms < TARGET_TIMEOUT_MS;
  bool alive = s.cmd.t_ms && now - s.cmd.t_ms < APP_TIMEOUT_MS;
  char j[1536];
  int len = snprintf(j, sizeof j,
    "{\"fps\":%.1f,\"tfps\":%.1f,"
    "\"tgt\":{\"v\":%d,\"x\":%d,\"sz\":%u,\"px\":%u,\"b\":[%u,%u,%u,%u]},"
    "\"det\":{\"v\":%d,\"cls\":%u,\"x\":%d,\"sz\":%u,\"conf\":%u},"
    "\"app\":{\"alive\":%d,\"t\":%d,\"s\":%d,\"e\":%d,\"m\":%u,\"agent\":%ld,\"drv\":%d},"
    "\"stm\":{\"v\":%d,\"mode\":%u,\"flags\":%u,\"dist\":%u,\"batt\":%.1f,\"servo\":%u,\"line\":%u,\"ok\":%lu,\"bad\":%lu},"
    "\"tx\":%lu,"
    "\"cfg\":{\"hmin\":%u,\"hmax\":%u,\"smin\":%u,\"vmin\":%u,\"minpx\":%u,\"ir\":%d,\"vflip\":%d,\"hmirror\":%d,\"hd\":%d,\"fsz\":%u,\"trim\":%d},"
    "\"cam\":{\"name\":\"%s\",\"hwjpeg\":%d},"
    "\"wifi\":{\"clients\":%d,\"sta\":\"%s\",\"rssi\":%d},"
    "\"res\":{\"heap\":%u,\"heapT\":%u,\"heapMin\":%u,\"ps\":%u,\"psT\":%u,\"app\":%u,\"appT\":%u,\"up\":%lu,\"temp\":%.1f}}",
    s.fps, s.track_fps,
    tgt, s.target.x, s.target.size, s.target.pixels, s.target.bx0, s.target.by0, s.target.bx1, s.target.by1,
    s.det.valid && now - s.det.t_ms < DET_TIMEOUT_MS, s.det.cls, s.det.x, s.det.size, s.det.conf,
    alive, s.cmd.throttle, s.cmd.steer, s.cmd.estop, s.cmd.mode_req,
    (long)(s.cmd.agent_until && (int32_t)(s.cmd.agent_until - now) > 0 ? (int32_t)(s.cmd.agent_until - now) : 0), drv,
    s.tele.valid, s.tele.mode, s.tele.flags, s.tele.dist_cm, s.tele.batt_dv / 10.0f, s.tele.servo_deg, s.tele.line,
    (unsigned long)s.tele.rx_ok, (unsigned long)s.tele.rx_bad,
    (unsigned long)s.tx_frames,
    s.set.hmin, s.set.hmax, s.set.smin, s.set.vmin, s.set.min_px, s.set.ir, s.set.vflip, s.set.hmirror, s.set.hd, s.set.follow_sz, (int)s.set.trim,
    visionSensorName(), visionHwJpeg(),
    WiFi.softAPgetStationNum(),
    WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "",
    WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0,
    ESP.getFreeHeap(), ESP.getHeapSize(), ESP.getMinFreeHeap(), ESP.getFreePsram(), ESP.getPsramSize(),
    s_appSize, s_appPart, (unsigned long)(now / 1000), chipTempC());
  if (len > 0 && len < (int)sizeof j - 2) {          // append ,"snd":{...} before the closing brace
    len--;
    len += snprintf(j + len, sizeof j - len, ",");
    len += soundStatusJson(j + len, sizeof j - len);
    len += snprintf(j + len, sizeof j - len, ",");
    len += feedStatusJson(j + len, sizeof j - len);
    snprintf(j + len, sizeof j - len, "}");
  }
  return sendJson(req, j);
}

// ---------------------------------------------------------------- handlers

static esp_err_t hIndex(httpd_req_t *req) {
  Serial.println("[web] control page requested");
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, PAGE_HTML, sizeof(PAGE_HTML) - 1);
}

// /cmd?t=&s=&c=<page id>[&e=1][&r=1][&m=][&o=1][&so=1][&la=1]   t/s -100..100, e=1 press E-STOP, r=1 release it, m = mode request,
//   o=1 brake assist off, so=1 sonar off (Manual, Line), la=1 line assist on (Manual).
// One page drives at a time: the first page to move the stick gets the drive slot. Another page can take
// over once the driver has been idle (no stick input) or gone for DRIVER_FREE_MS. Other pages can watch,
// press E-STOP and release it, but their stick input is ignored while someone else drives.
// E-STOP is latched: a heartbeat never clears it, only an explicit r=1.
static esp_err_t hCmd(httpd_req_t *req) {
  char q[112]; getQuery(req, q, sizeof q);
  int t = 0, s = 0, e = 0, r = 0, m = 0, c = 0, o = 0, so = 0, la = 0;
  qInt(q, "o", &o); qInt(q, "so", &so); qInt(q, "la", &la);
  qInt(q, "t", &t); qInt(q, "s", &s); qInt(q, "e", &e); qInt(q, "r", &r); qInt(q, "c", &c);
  bool hasMode = qInt(q, "m", &m) && m >= MODE_IDLE && m <= MODE_FOLLOW;
  uint32_t id = c ? (uint32_t)c : 0xFFFFFFFFu;           // pages without an id share one slot
  t = constrain(t, -100, 100); s = constrain(s, -100, 100);
  bool wants = t || s;
  uint32_t now = millis();
  int drv;
  lock();
  AppCmd &k = g.cmd;
  if (e) { k.estop = true; k.agent_until = 0; }
  else if (r) k.estop = false;
  bool gone = !k.driver || now - k.drv_seen > DRIVER_FREE_MS;
  bool idle = now - k.drv_input > DRIVER_FREE_MS;
  if (id != k.driver && wants && (gone || idle)) {        // take the free drive slot
    k.driver = id; k.drv_input = now;
  }
  if (id == k.driver) {
    k.drv_seen = now;
    if (wants) k.drv_input = now;
    k.throttle = t; k.steer = s;
    k.no_obst = o == 1;
    k.sonar_off = so == 1;
    k.line_assist = la == 1;
    k.t_ms = now;
    if (wants) k.agent_until = 0;                          // a human driving cancels any agent pulse
    if (hasMode) { k.mode_req = m; k.mode_t_ms = now; }
    drv = 1;
  } else if (gone) {                                       // nobody drives: keep the app alive, stopped
    k.driver = 0; k.throttle = 0; k.steer = 0; k.no_obst = false; k.sonar_off = false; k.line_assist = false;
    k.t_ms = now;
    if (hasMode) { k.mode_req = m; k.mode_t_ms = now; }
    drv = 0;
  } else {
    drv = 2;                                               // someone else drives: watch only
  }
  unlock();
  return sendStatus(req, drv);
}

static esp_err_t hStatus(httpd_req_t *req) { return sendStatus(req); }

static esp_err_t hMic(httpd_req_t *req) {
  char j[512];
  soundHistoryJson(j, sizeof j);
  return sendJson(req, j);
}

static esp_err_t hGuard(httpd_req_t *req) {
  char q[64]; getQuery(req, q, sizeof q);
  int arm = -1, th = -1, clr = 0;
  qInt(q, "arm", &arm); qInt(q, "th", &th); qInt(q, "clear", &clr);
  if (arm >= 0 || th >= 0 || clr) soundGuardSet(arm, th, clr != 0);
  char j[768];
  soundGuardJson(j, sizeof j);
  return sendJson(req, j);
}

static esp_err_t hGuardJpg(httpd_req_t *req) {
  char q[32]; getQuery(req, q, sizeof q);
  int id = 0; qInt(q, "id", &id);
  uint8_t *buf = nullptr;
  size_t len = id > 0 ? soundGuardPhoto((uint32_t)id, &buf) : 0;
  if (!len) { httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "no photo"); return ESP_FAIL; }
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Cache-Control", "max-age=3600");   // a given id's photo never changes
  esp_err_t r = httpd_resp_send(req, (const char *)buf, len);
  free(buf);
  return r;
}

static esp_err_t hMem(httpd_req_t *req) {               // memory diagnostics (see mem.h)
  char *j = (char *)ps_malloc(6144);
  if (!j) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "oom");
  memReportJson(j, 6144);
  esp_err_t r = sendJson(req, j);
  free(j);
  return r;
}

// Timed drive pulse for a remote agent. Refused while the app's E-STOP is on or a human
// is driving; values capped to AGENT_MAX_PCT, duration to AGENT_MAX_MS. The link task
// stops sending it when the time is up, so a crashed or slow agent can't leave the car driving.
static esp_err_t hAgent(httpd_req_t *req) {
  char q[96]; getQuery(req, q, sizeof q);
  int t = 0, s = 0, ms = 0, m = 0, stop = 0;
  qInt(q, "t", &t); qInt(q, "s", &s); qInt(q, "ms", &ms); qInt(q, "stop", &stop);
  bool hasMode = qInt(q, "m", &m) && m >= MODE_IDLE && m <= MODE_FOLLOW;
  uint32_t now = millis();
  const char *why = nullptr;
  lock();
  bool human = g.cmd.t_ms && (now - g.cmd.t_ms) < APP_TIMEOUT_MS && (g.cmd.throttle || g.cmd.steer);
  if (stop) g.cmd.agent_until = 0;
  else if (g.cmd.estop) why = "estop";
  else if (human) why = "human driving";
  else {
    if (hasMode) { g.cmd.mode_req = m; g.cmd.mode_t_ms = now; }
    g.cmd.agent_t = constrain(t, -AGENT_MAX_PCT, AGENT_MAX_PCT);
    g.cmd.agent_s = constrain(s, -AGENT_MAX_PCT, AGENT_MAX_PCT);
    ms = constrain(ms, 0, AGENT_MAX_MS);
    g.cmd.agent_until = ms ? now + ms : 0;
  }
  unlock();
  if (why) {
    char j[64]; snprintf(j, sizeof j, "{\"ok\":false,\"why\":\"%s\"}", why);
    httpd_resp_set_status(req, "409 Conflict");
    return sendJson(req, j);
  }
  return sendStatus(req);
}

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
  if (qInt(q, "fsz", &v))     st.follow_sz = constrain(v, 8, 200);
  if (qInt(q, "trim", &v))    st.trim = constrain(v, -25, 25);
  unlock();
  visionApplySensor();
  if (qInt(q, "save", &v) && v) settingsSave();
  return sendStatus(req);
}

static esp_err_t hCapture(httpd_req_t *req) {
  // The newest JPEG may be old: with nobody watching, raw sensors stop encoding. Take it only to
  // learn its frame number, then wait for a frame captured after this request.
  uint8_t *buf = nullptr; size_t cap = 0; uint32_t seen = 0;
  feedPauseForVideo(4000);                 // a photo starts the JPEG encoders too (see the stream)
  visionCopyJpeg(&buf, &cap, &seen, 300);
  size_t len = visionCopyJpeg(&buf, &cap, &seen, 1000);
  feedResume();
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

// ---------------------------------------------------------------- video stream (:81)
// esp_http_server runs one handler at a time per server, so an endless MJPEG handler
// blocks every other viewer. Instead: a tiny accept loop, one task per viewer.
// Send timeouts drop clients that vanished without closing (phone locked, WiFi lost).

#define BOUNDARY            "g7scoutframe"
#define STREAM_PORT         81
#define STREAM_MAX_CLIENTS  3
#define STREAM_SEND_TIMEOUT 3        // s; a stuck viewer is dropped after this

static volatile int s_streamClients = 0;

static bool sendAll(int fd, const void *data, size_t len) {
  const uint8_t *p = (const uint8_t *)data;
  while (len) {
    int n = send(fd, p, len, 0);
    if (n <= 0) return false;
    p += n; len -= n;
  }
  return true;
}

static void streamClientTask(void *arg) {
  int fd = (int)(intptr_t)arg;
  timeval tv{STREAM_SEND_TIMEOUT, 0};
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
  timeval rtv{2, 0};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof rtv);
  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);

  char req[256];
  int n = recv(fd, req, sizeof req - 1, 0);       // request line + headers; only the path matters
  req[n > 0 ? n : 0] = 0;
  if (n <= 0 || strncmp(req, "GET /stream", 11) != 0) {
    static const char nf[] = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    sendAll(fd, nf, sizeof nf - 1);
  } else {
    static const char hdr[] =
      "HTTP/1.1 200 OK\r\n"
      "Content-Type: multipart/x-mixed-replace;boundary=" BOUNDARY "\r\n"
      "Access-Control-Allow-Origin: *\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
    uint8_t *buf = nullptr; size_t cap = 0; uint32_t seen = 0, frames = 0;
    char part[96];
    // Close the live feed's HTTPS connection first: both together run the board out of RAM.
    if (!feedPauseForVideo(4000)) Serial.println("[web] feed did not close in time");
    Serial.printf("[web] video viewer joined (%d watching)\n", (int)s_streamClients);
    bool ok = sendAll(fd, hdr, sizeof hdr - 1);
    while (ok) {
      size_t len = visionCopyJpeg(&buf, &cap, &seen, 2000);
      if (!len) continue;                         // camera stalled; keep the connection
      int h = snprintf(part, sizeof part, "\r\n--" BOUNDARY "\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", len);
      ok = sendAll(fd, part, h) && sendAll(fd, buf, len);
      if (ok) frames++;
    }
    free(buf);
    feedResume();
    Serial.printf("[web] video viewer left after %lu frames\n", (unsigned long)frames);
  }
  shutdown(fd, SHUT_RDWR);
  close(fd);
  s_streamClients--;
  vTaskDelete(nullptr);
}

static void streamServerTask(void *) {
  int ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  int one = 1;
  setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in a = {};
  a.sin_family = AF_INET; a.sin_port = htons(STREAM_PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
  if (ls < 0 || bind(ls, (sockaddr *)&a, sizeof a) != 0 || listen(ls, 4) != 0) {
    Serial.println("[web] video server failed to start");
    vTaskDelete(nullptr);
  }
  for (;;) {
    int fd = accept(ls, nullptr, nullptr);
    if (fd < 0) { delay(10); continue; }
    if (s_streamClients >= STREAM_MAX_CLIENTS) {
      static const char busy[] = "HTTP/1.1 503 Busy\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
      sendAll(fd, busy, sizeof busy - 1);
      close(fd);
      continue;
    }
    s_streamClients++;
    if (xTaskCreate(streamClientTask, "stream", 6144, (void *)(intptr_t)fd, 5, nullptr) != pdPASS) {
      close(fd);
      s_streamClients--;
    }
  }
}

// ---------------------------------------------------------------- init

void webInit() {
  s_appSize = ESP.getSketchSize();
  s_appPart = ESP.getFreeSketchSpace();   // size of the OTA slot = app partition size

  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.server_port = 80;
  c.ctrl_port = 32768;
  c.max_open_sockets = 5;
  c.lru_purge_enable = true;
  c.stack_size = 6144;
  c.max_uri_handlers = 12;            // default is 8
  if (httpd_start(&s_main, &c) == ESP_OK) {
    const httpd_uri_t uris[] = {
      {"/", HTTP_GET, hIndex, nullptr},
      {"/cmd", HTTP_GET, hCmd, nullptr},
      {"/status", HTTP_GET, hStatus, nullptr},
      {"/config", HTTP_GET, hConfig, nullptr},
      {"/capture.jpg", HTTP_GET, hCapture, nullptr},
      {"/mask.bmp", HTTP_GET, hMask, nullptr},
      {"/agent", HTTP_GET, hAgent, nullptr},
      {"/mem", HTTP_GET, hMem, nullptr},
      {"/mic", HTTP_GET, hMic, nullptr},
      {"/guard", HTTP_GET, hGuard, nullptr},
      {"/guard.jpg", HTTP_GET, hGuardJpg, nullptr},
    };
    for (auto &u : uris) httpd_register_uri_handler(s_main, &u);
  }

  TaskHandle_t th = nullptr;
  xTaskCreate(streamServerTask, "streamsrv", 3072, nullptr, 5, &th);
  memTask("video accept loop", th, 3072);
  Serial.println("[web] http :80 (control), :81/stream (video)");
}
