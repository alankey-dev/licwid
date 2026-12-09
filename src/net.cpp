#include "net.h"
#include "hal.h"
#include "settings.h"
#include "ui.h"
#include "web_page.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <esp_sntp.h>
#include <sys/time.h>

static WebServer server(80);
static DNSServer dns;
static String apName;
static const char *AP_PASS = "liquidtimer";
static bool apOn, mdnsOn;
static uint32_t lostSince, connectStarted;
static volatile bool ntpSynced;
static bool wantReconnect;

bool netConnected() { return WiFi.status() == WL_CONNECTED; }
bool netTimeValid() { return time(nullptr) > 1700000000; }

String netInfoText() {
  if (netConnected())
    return "Wi-Fi: " + WiFi.SSID() + "\nhttp://" + WiFi.localIP().toString() + "\nhttp://" + settings.hostname + ".local";
  return "Join Wi-Fi \"" + apName + "\"\npassword: " + AP_PASS + "\nthen open http://192.168.4.1";
}

static void startAp() {
  if (apOn) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apName.c_str(), AP_PASS);
  dns.start(53, "*", WiFi.softAPIP());
  apOn = true;
  Serial.printf("AP %s up\n", apName.c_str());
}

static void stopAp() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apOn = false;
  Serial.println("AP down");
}

static void connectSta() {
  if (settings.wifiSsid.length() == 0) return;
  WiFi.disconnect(false, false);
  WiFi.setHostname(settings.hostname.c_str());
  WiFi.begin(settings.wifiSsid.c_str(), settings.wifiPass.c_str());
  connectStarted = millis();
  Serial.printf("Connecting to %s\n", settings.wifiSsid.c_str());
}

void netApplyTime() {
  setenv("TZ", settings.tz.c_str(), 1);
  tzset();
  if (netConnected()) configTzTime(settings.tz.c_str(), settings.ntpServer.c_str());
}

static void sendJson(JsonDocument &doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  server.send(code, "application/json", out);
}

static void statusJson(JsonObject doc) {
  doc["time"] = (long long)time(nullptr);
  doc["timeValid"] = netTimeValid();
  Battery b = halBattery();
  doc["battery"] = b.percent;
  doc["charging"] = b.charging;
  doc["usb"] = b.usb;
  doc["connected"] = netConnected();
  doc["ip"] = netConnected() ? WiFi.localIP().toString() : String("");
  doc["rssi"] = netConnected() ? WiFi.RSSI() : 0;
  doc["ap"] = apOn ? apName : String("");
  static const char *names[] = {"idle", "running", "paused", "done"};
  doc["timer"] = names[(int)uiTimerState()];
  doc["remaining"] = uiRemaining();
  doc["total"] = uiTotal();
}

static void handleGetSettings() {
  JsonDocument doc;
  settingsToJson(doc);
  statusJson(doc["status"].to<JsonObject>());
  sendJson(doc);
}

static bool parseBody(JsonDocument &doc) {
  if (deserializeJson(doc, server.arg("plain"))) {
    server.send(400, "application/json", "{\"error\":\"bad json\"}");
    return false;
  }
  return true;
}

void netApplySettings(JsonDocument &doc) {
  String oldHost = settings.hostname;
  uint32_t ch = settingsFromJson(doc);
  settingsSave();
  uiActivity();
  if (ch & CH_THEME) uiApplyTheme();
  if (ch & CH_PRESETS) uiApplyPresets();
  if (ch & CH_LOCK) uiApplyLock();
  if (ch & CH_BRIGHT) halSetBrightness(settings.brightness);
  if (ch & (CH_TIME | CH_CLOCK)) {
    netApplyTime();
    uiRefreshStatus();
  }
  if (oldHost != settings.hostname && mdnsOn) {
    MDNS.end();
    mdnsOn = false;
  }
  if (ch & CH_WIFI) wantReconnect = true;
}

static void handlePostSettings() {
  JsonDocument doc;
  if (!parseBody(doc)) return;
  netApplySettings(doc);
  handleGetSettings();
}

static void handleStatus() {
  JsonDocument doc;
  statusJson(doc.to<JsonObject>());
  sendJson(doc);
}

static void handleScan() {
  int n = WiFi.scanComplete();
  JsonDocument doc;
  if (n == WIFI_SCAN_FAILED) {
    WiFi.scanNetworks(true);
    doc["scanning"] = true;
  } else if (n == WIFI_SCAN_RUNNING) {
    doc["scanning"] = true;
  } else {
    JsonArray a = doc["networks"].to<JsonArray>();
    for (int i = 0; i < n; i++) {
      String ssid = WiFi.SSID(i);
      if (!ssid.length()) continue;
      bool dup = false;
      for (JsonObject o : a) dup |= o["ssid"] == ssid;
      if (dup) continue;
      JsonObject o = a.add<JsonObject>();
      o["ssid"] = ssid;
      o["rssi"] = WiFi.RSSI(i);
      o["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    }
    WiFi.scanDelete();
    if (server.hasArg("refresh")) {
      WiFi.scanNetworks(true);
      doc["scanning"] = true;
    }
  }
  sendJson(doc);
}

static void handleSetTime() {
  JsonDocument doc;
  if (!parseBody(doc)) return;
  long long epoch = doc["epoch"] | 0LL;
  if (epoch < 1700000000LL) {
    server.send(400, "application/json", "{\"error\":\"bad time\"}");
    return;
  }
  struct timeval tv = {(time_t)epoch, 0};
  settimeofday(&tv, nullptr);
  halRtcWrite((time_t)epoch);
  uiRefreshStatus();
  handleStatus();
}

static void handleTimer() {
  JsonDocument doc;
  if (!parseBody(doc)) return;
  String action = doc["action"] | "";
  uiActivity();
  halScreen(true);
  if (action == "start") uiStartTimer(constrain((int)(doc["seconds"] | 0), 1, 23 * 3600 + 59 * 60 + 59));
  else if (action == "pause") uiPauseToggle();
  else if (action == "stop") uiStop();
  handleStatus();
}

static void handleRoot() {
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html", WEB_PAGE);
}

static void handleNotFound() {
  server.sendHeader("Location", String("http://") + (apOn && !netConnected() ? "192.168.4.1" : WiFi.localIP().toString()) + "/", true);
  server.send(302, "text/plain", "");
}

static void onNtpSync(struct timeval *) { ntpSynced = true; }

void netInit() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char b[32];
  snprintf(b, sizeof(b), "LiquidTimer-%02X%02X", mac[4], mac[5]);
  apName = b;

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  sntp_set_time_sync_notification_cb(onNtpSync);
  setenv("TZ", settings.tz.c_str(), 1);
  tzset();

  if (settings.wifiSsid.length()) {
    WiFi.mode(WIFI_STA);
    connectSta();
  } else {
    startAp();
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.on("/api/settings", HTTP_POST, handlePostSettings);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/time", HTTP_POST, handleSetTime);
  server.on("/api/timer", HTTP_POST, handleTimer);
  server.on("/api/alarm-test", HTTP_POST, [] {
    audioStartAlarm(4, settings.volume);
    server.send(200, "application/json", "{}");
  });
  server.on("/api/reboot", HTTP_POST, [] {
    server.send(200, "application/json", "{}");
    delay(300);
    ESP.restart();
  });
  server.onNotFound(handleNotFound);
  server.begin();
}

void netLoop() {
  server.handleClient();
  if (apOn) dns.processNextRequest();

  if (wantReconnect) {
    wantReconnect = false;
    if (settings.wifiSsid.length()) connectSta();
  }

  bool up = netConnected();
  static bool wasUp;
  if (up && !wasUp) {
    Serial.printf("Wi-Fi up: %s\n", WiFi.localIP().toString().c_str());
    configTzTime(settings.tz.c_str(), settings.ntpServer.c_str());
    if (!mdnsOn) mdnsOn = MDNS.begin(settings.hostname.c_str());
    if (mdnsOn) MDNS.addService("http", "tcp", 80);
    lostSince = 0;
  }
  if (up && apOn && WiFi.softAPgetStationNum() == 0) stopAp();
  if (!up) {
    if (!lostSince) lostSince = millis();
    if (!apOn && millis() - lostSince > 20000) startAp();

    if (settings.wifiSsid.length() && millis() - connectStarted > 30000 && WiFi.softAPgetStationNum() == 0) connectSta();
  }
  if (!up && wasUp && mdnsOn) {
    MDNS.end();
    mdnsOn = false;
  }
  wasUp = up;

  if (ntpSynced) {
    ntpSynced = false;
    halRtcWrite(time(nullptr));
    Serial.println("NTP synced, RTC updated");
  }
}
