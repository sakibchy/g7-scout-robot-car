#include "feed.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "config.h"
#include "state.h"
#include "feed_ca.h"

// Stats, shown in /status as "feed". Written only by the feed task; read with a plain copy (small ints).
static struct {
  uint32_t ok = 0, fail = 0, skipped = 0;  // posts sent OK / failed / skipped for low memory
  int code = 0;                            // last HTTP status (negative = connection error)
  uint32_t ms = 0;                         // duration of the last post
  uint32_t heapBefore = 0, heapAfter = 0;  // free internal heap around the first TLS connection
  uint32_t lowest = 0xFFFFFFFF;            // lowest free internal heap seen right after a post
  bool connected = false;
  uint32_t pauses = 0;                     // times video made the feed close its connection
} s;

static volatile int s_pauseReq = 0;        // video viewers currently asking the feed to stay closed
static volatile bool s_closed = true;      // true while the feed holds no HTTPS connection
static volatile bool s_busy = false;       // true during a post (a handshake can't be interrupted)
static volatile uint32_t s_resumeAt = 0;   // don't reconnect before this (video encoders need time to free)

static const char *modeName(uint8_t m) {
  static const char *n[] = {"none", "idle", "manual", "line", "obstacle", "follow"};
  return m <= 5 ? n[m] : "unknown";
}

static int buildPayload(char *j, size_t n) {
  uint32_t now = millis();
  lock(); Shared c = g; unlock();
  bool link = c.tele.valid;
  bool appAlive = c.cmd.t_ms && now - c.cmd.t_ms < APP_TIMEOUT_MS;
  const char *stop = c.cmd.estop ? "estop" : !link ? "link_lost" : (c.tele.flags & 1) ? "obstacle"
                   : (c.tele.mode == 2 && !appAlive) ? "app_gone" : "none";
  char dist[8], servo[8], batt[8];
  if (link && c.tele.dist_cm < 255) snprintf(dist, sizeof dist, "%u", c.tele.dist_cm); else strcpy(dist, "null");
  if (link && c.tele.servo_deg <= 180) snprintf(servo, sizeof servo, "%u", c.tele.servo_deg); else strcpy(servo, "null");
  if (link && c.tele.batt_dv) snprintf(batt, sizeof batt, "%.1f", c.tele.batt_dv / 10.0f); else strcpy(batt, "null");
  uint8_t L = c.tele.line;
  return snprintf(j, n,
    "{\"v\":1,\"uptime\":%lu,\"mode\":\"%s\",\"link\":{\"ok\":%s,\"age_ms\":%lu},\"stop\":\"%s\","
    "\"dist_cm\":%s,\"servo_deg\":%s,\"line\":[%d,%d,%d,%d,%d],\"batt_v\":%s,\"wifi_rssi\":%d,"
    "\"fps\":%.1f,\"events\":[]}",
    (unsigned long)(now / 1000), link ? modeName(c.tele.mode) : "none", link ? "true" : "false",
    (unsigned long)(c.tele.t_ms ? now - c.tele.t_ms : 0), stop, dist, servo,
    link && (L & 1), link && (L & 2), link && (L & 4), link && (L & 8), link && (L & 16), batt,
    (int)WiFi.RSSI(), c.fps);
}

static void feedTask(void *) {
  static WiFiClientSecure tls;     // static: one TLS session, kept open between posts (keep-alive)
  static HTTPClient http;
  tls.setCACert(FEED_CA_PEM);
  tls.setTimeout(5);
  http.setReuse(true);
  http.setTimeout(5000);
  char body[512];
  uint32_t nextPost = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(100));        // check often so a new video viewer is never kept waiting
    if (s_pauseReq || WiFi.status() != WL_CONNECTED) {
      if (s.connected) { http.end(); tls.stop(); s.connected = false; if (s_pauseReq) s.pauses++; }
      s_closed = true;
      continue;
    }
    if ((int32_t)(millis() - s_resumeAt) < 0 || (int32_t)(millis() - nextPost) < 0) continue;
    nextPost = millis() + FEED_PERIOD_MS;
    uint32_t heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    if (!s.connected && heap < FEED_MIN_HEAP) { s.skipped++; continue; }   // a new TLS handshake needs room
    int len = buildPayload(body, sizeof body);
    if (len <= 0 || len >= (int)sizeof body) continue;
    s_busy = true; s_closed = false;
    uint32_t t0 = millis();
    if (!s.connected) { s.heapBefore = heap; http.begin(tls, FEED_URL); }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", "Bearer " FEED_KEY);
    int code = http.POST((uint8_t *)body, len);
    s.ms = millis() - t0;
    s.code = code;
    uint32_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    if (after < s.lowest) s.lowest = after;
    if (code > 0) {
      http.getString();                       // drain the reply so the connection can be reused
      if (!s.connected) { s.heapAfter = after; s.connected = true; }
      if (code >= 200 && code < 300) s.ok++; else s.fail++;
    } else {
      s.fail++;
      http.end(); tls.stop();                 // connection broken: start over next time
      s.connected = false;
    }
    if (!s.connected) s_closed = true;
    s_busy = false;
  }
}

bool feedPauseForVideo(uint32_t timeoutMs) {
  s_pauseReq = s_pauseReq + 1;
  if (!FEED_ENABLED || !strlen(FEED_KEY)) return true;
  uint32_t t0 = millis();
  while (!(s_closed && !s_busy)) {
    if (millis() - t0 > timeoutMs) return false;
    vTaskDelay(pdMS_TO_TICKS(20));
  }
  return true;
}

void feedResume() {
  if (s_pauseReq > 0) s_pauseReq = s_pauseReq - 1;
  if (!s_pauseReq) s_resumeAt = millis() + 5000;   // video encoders close 2 s after the last viewer
}

void feedInit() {
  if (!FEED_ENABLED || !strlen(FEED_KEY)) { Serial.println("[feed] off"); return; }
  // 8 KB stack: mbedTLS needs a few KB of stack during the handshake.
  xTaskCreatePinnedToCore(feedTask, "feed", 8192, nullptr, 1, nullptr, 0);
  Serial.printf("[feed] posting to %s every %d ms\n", FEED_URL, FEED_PERIOD_MS);
}

size_t feedStatusJson(char *out, size_t n) {
  return snprintf(out, n,
    "\"feed\":{\"on\":%d,\"ok\":%lu,\"fail\":%lu,\"skip\":%lu,\"code\":%d,\"ms\":%lu,\"conn\":%d,"
    "\"heapBefore\":%lu,\"heapAfter\":%lu,\"lowest\":%lu,\"pauses\":%lu,\"video\":%d}",
    FEED_ENABLED && strlen(FEED_KEY) > 0, (unsigned long)s.ok, (unsigned long)s.fail, (unsigned long)s.skipped, s.code,
    (unsigned long)s.ms, s.connected, (unsigned long)s.heapBefore, (unsigned long)s.heapAfter,
    (unsigned long)(s.lowest == 0xFFFFFFFF ? 0 : s.lowest), (unsigned long)s.pauses, (int)s_pauseReq);
}
