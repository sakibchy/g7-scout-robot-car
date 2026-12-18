// T-SIMCam firmware for the Group 7 robot car.
// Role: find the coloured band, host the phone control page + video, and send
// target / app commands to the STM32 over UART. It never drives motors itself.

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include "config.h"
#include "state.h"
#include "vision.h"
#include "link.h"
#include "web.h"
#include "sound.h"
#include "feed.h"
#include "mem.h"
#include "esp_camera.h"

Shared g;
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
static Preferences prefs;

void settingsLoad() {
  Settings s;  // defaults
  prefs.begin("g7scout", true);
  s.hmin    = prefs.getUChar("hmin", s.hmin);
  s.hmax    = prefs.getUChar("hmax", s.hmax);
  s.smin    = prefs.getUChar("smin", s.smin);
  s.vmin    = prefs.getUChar("vmin", s.vmin);
  s.min_px  = prefs.getUShort("minpx", s.min_px);
  s.ir      = prefs.getBool("ir", s.ir);
  s.vflip   = prefs.getBool("vflip", s.vflip);
  s.hmirror = prefs.getBool("hmirror", s.hmirror);
  s.hd      = prefs.getBool("hd", s.hd);
  s.follow_sz = prefs.getUChar("fsz", s.follow_sz);
  s.trim    = prefs.getChar("trim", s.trim);
  prefs.end();
  lock(); g.set = s; unlock();
}

void settingsSave() {
  lock(); Settings s = g.set; unlock();
  prefs.begin("g7scout", false);
  prefs.putUChar("hmin", s.hmin);
  prefs.putUChar("hmax", s.hmax);
  prefs.putUChar("smin", s.smin);
  prefs.putUChar("vmin", s.vmin);
  prefs.putUShort("minpx", s.min_px);
  prefs.putBool("ir", s.ir);
  prefs.putBool("vflip", s.vflip);
  prefs.putBool("hmirror", s.hmirror);
  prefs.putUChar("fsz", s.follow_sz);
  prefs.putChar("trim", s.trim);
  prefs.putBool("hd", s.hd);
  prefs.end();
}

// Known networks: home WiFi and/or a phone hotspot (secrets.h). Scan, join the strongest one present.
// Returns true once connected. Scanning briefly hops channels, which can disturb phones on G7-Scout,
// so wifiMaintain() only retries while nobody is connected to the car's own WiFi.
static bool joinKnown(uint32_t waitMs) {
  const char *ssids[2] = {STA_SSID, STA2_SSID}, *passes[2] = {STA_PASS, STA2_PASS};
  int n = WiFi.scanNetworks(), pick = -1, best = -1000;
  for (int i = 0; i < n; i++)
    for (int k = 0; k < 2; k++)
      if (strlen(ssids[k]) && WiFi.SSID(i) == ssids[k] && WiFi.RSSI(i) > best) { best = WiFi.RSSI(i); pick = k; }
  WiFi.scanDelete();
  if (pick < 0) return false;
  WiFi.setAutoReconnect(false);            // we retry ourselves, only when it is safe to scan
  WiFi.begin(ssids[pick], passes[pick]);
  Serial.printf("[wifi] joining \"%s\" (%d dBm)", ssids[pick], best);
  for (uint32_t t0 = millis(); millis() - t0 < waitMs && WiFi.status() != WL_CONNECTED;) { delay(250); Serial.print('.'); }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf(" ok: http://%s/\n", WiFi.localIP().toString().c_str());
    return true;
  }
  Serial.println(" failed");
  WiFi.disconnect(false);
  return false;
}

// If a known network is configured but not joined, try again every 30 s,
// but only while no phone is connected to G7-Scout (so driving is never disturbed).
// Runs in its own low-priority task, so a scan never stalls the camera or tracker in loop().
static void wifiMaintainTask(void *) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(30000));
    if (WiFi.status() == WL_CONNECTED || WiFi.softAPgetStationNum() > 0) continue;
    joinKnown(8000);
  }
}

static void wifiInit() {
  WiFi.persistent(false);
  WiFi.onEvent([](WiFiEvent_t ev, WiFiEventInfo_t info) {
    switch (ev) {
      case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
        Serial.printf("[wifi] device joined AP (%02x:%02x:%02x:%02x:%02x:%02x)\n",
                      info.wifi_ap_staconnected.mac[0], info.wifi_ap_staconnected.mac[1],
                      info.wifi_ap_staconnected.mac[2], info.wifi_ap_staconnected.mac[3],
                      info.wifi_ap_staconnected.mac[4], info.wifi_ap_staconnected.mac[5]);
        break;
      case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
        Serial.printf("[wifi] gave IP " IPSTR "\n", IP2STR(&info.wifi_ap_staipassigned.ip));
        break;
      case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
        Serial.println("[wifi] device left AP");
        break;
      case ARDUINO_EVENT_WIFI_STA_GOT_IP:
        Serial.printf("[wifi] home network IP: http://" IPSTR "/\n", IP2STR(&info.got_ip.ip_info.ip));
        break;
      default: break;
    }
  });
  bool anyKnown = strlen(STA_SSID) > 0 || strlen(STA2_SSID) > 0;
  WiFi.mode(anyKnown ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setSleep(false);  // lower latency for video + control
  Serial.printf("[wifi] AP \"%s\" at http://%s/\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  WiFi.setHostname(HOSTNAME);
  if (anyKnown && !joinKnown(10000)) Serial.println("[wifi] no known network joined: G7-Scout only for now");
  if (anyKnown) xTaskCreatePinnedToCore(wifiMaintainTask, "wifimaint", 4096, nullptr, 1, nullptr, 0);
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
}

// Firmware updates over WiFi (espota, UDP 3232). handle() runs in loop(); while an update
// is being written, loop() is busy inside it, so vision pauses and the link task keeps the
// STM32 heartbeat going (target goes invalid, so the car stops following).
static void otaInit() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.setMdnsEnabled(false);              // wifiInit already started mDNS
  ArduinoOTA
    .onStart([]() { Serial.println("[ota] update starting, camera off"); visionStop(); })
    .onProgress([](unsigned done, unsigned total) {
      static int last = -1; int pct = total ? done * 100 / total : 0;
      if (pct / 10 != last) { last = pct / 10; Serial.printf("[ota] %d%%\n", pct); }
    })
    .onEnd([]() { Serial.println("[ota] done, rebooting"); })
    .onError([](ota_error_t e) { Serial.printf("[ota] failed: error %u, restarting\n", e); delay(200); ESP.restart(); });
  ArduinoOTA.begin();
  MDNS.enableArduino(3232, true);                // lets the IDE/espota find it as g7-scout.local
  Serial.println("[ota] ready on UDP 3232");
}

void setup() {
  pinMode(PWR_ON_PIN, OUTPUT);
  digitalWrite(PWR_ON_PIN, HIGH);   // board peripherals on

  Serial.begin(115200);
  delay(1500);                      // give USB CDC a moment to enumerate
  Serial.println("\n[boot] G7 Scout - T-SIMCam vision/WiFi co-processor");
  Serial.printf("[boot] PSRAM %u KB free\n", ESP.getFreePsram() / 1024);

  memMark("boot");
  memTask("loop (vision+OTA)", xTaskGetCurrentTaskHandle(), 8192);
  settingsLoad();
  linkInit();
  memMark("STM32 link");                       // start heartbeat to STM32 early (target invalid, app dead)

  bool camOk = visionInit();
  memMark("camera");
  if (camOk) visionStartTracker();
  else Serial.println("[boot] camera FAILED - check ribbon cable; continuing without vision");
  memMark("encoder/tracker tasks");
  soundInit();
  feedInit();
  memMark("sound (mic)");

  wifiInit();
  memMark("WiFi AP+STA, mDNS");
  otaInit();
  memMark("OTA");
  webInit();
  memMark("web + video servers");
  Serial.println("[boot] ready");
}

void loop() {
  ArduinoOTA.handle();
  static bool camOk = esp_camera_sensor_get() != nullptr;
  if (camOk) visionStep(); else delay(100);

  static uint32_t lastLog = 0;
  if (millis() - lastLog > 2000) {
    lastLog = millis();
    lock(); Shared s = g; unlock();
    Serial.printf("[stat] fps %.1f track %.1f enc %.0fms | target %s x=%d size=%u px=%u | app %s | stm %s mode=%u dist=%u ok=%lu bad=%lu | clients %d\n",
                  s.fps, s.track_fps, s.enc_ms, s.target.valid ? "YES" : "no ", s.target.x, s.target.size, s.target.pixels,
                  (s.cmd.t_ms && millis() - s.cmd.t_ms < APP_TIMEOUT_MS) ? "alive" : "--",
                  s.tele.valid ? "ok" : "--", s.tele.mode, s.tele.dist_cm,
                  (unsigned long)s.tele.rx_ok, (unsigned long)s.tele.rx_bad,
                  WiFi.softAPgetStationNum());
  }
}
