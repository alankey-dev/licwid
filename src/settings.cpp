#include "settings.h"
#include "sprites.h"
#include <Preferences.h>

Settings settings;

const NamedTheme THEMES[] = {
    {"Ocean", {0x07111F, 0x1E8CFF, 0x3FA9FF}},
    {"Lagoon", {0x041615, 0x14C8B4, 0x2EE6CF}},
    {"Sunset", {0x1A0B10, 0xFF6B4A, 0xFF8C61}},
    {"Lava", {0x140606, 0xE8341C, 0xFF5A3C}},
    {"Mint", {0x07150D, 0x3DDC84, 0x5EF0A0}},
    {"Grape", {0x100A1C, 0x8E5CFF, 0xA97DFF}},
    {"Honey", {0x161004, 0xFFB020, 0xFFC54D}},
    {"Rose", {0x170A12, 0xFF4F8B, 0xFF77A6}},
    {"Mono", {0x000000, 0x5E6873, 0xE6E6E6}},
};
const size_t THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);

static Preferences prefs;

void settingsLoad() {
  prefs.begin("ltimer", true);
  Settings &s = settings;
  s.wifiSsid = prefs.getString("ssid", s.wifiSsid);
  s.wifiPass = prefs.getString("pass", s.wifiPass);
  s.hostname = prefs.getString("host", s.hostname);
  s.tz = prefs.getString("tz", s.tz);
  s.tzName = prefs.getString("tzn", s.tzName);
  s.ntpServer = prefs.getString("ntp", s.ntpServer);
  s.clock24h = prefs.getBool("c24", s.clock24h);
  s.batteryPercent = prefs.getBool("bpct", s.batteryPercent);
  prefs.getBytes("pre", s.presets, sizeof(s.presets));
  s.sound = prefs.getBool("snd", s.sound);
  s.volume = prefs.getUChar("vol", s.volume);
  s.alarmSecs = prefs.getUChar("alen3", s.alarmSecs);
  s.brightness = prefs.getUChar("bri", s.brightness);
  s.dimSecs = prefs.getUShort("dim", s.dimSecs);
  s.offSecs = prefs.getUShort("off", s.offSecs);
  s.sleepSecs = prefs.getUShort("slp", s.sleepSecs);
  s.themeName = prefs.getString("thn", s.themeName);
  s.theme.bg = prefs.getULong("tbg", s.theme.bg);
  s.theme.liquid = prefs.getULong("tlq", s.theme.liquid);
  s.theme.accent = prefs.getULong("tac", s.theme.accent);
  s.lastSeconds = prefs.getUInt("last32", prefs.getUShort("last", s.lastSeconds));
  s.netEnabled = prefs.getBool("net", s.netEnabled);
  s.floater = prefs.getUChar("flt", s.floater);
  s.swimmer = prefs.getUChar("swm", s.swimmer);
  s.powerMode = prefs.getUChar("pmode", s.powerMode);
  s.autoSaver = prefs.getBool("asave", s.autoSaver);
  s.childLock = prefs.getBool("lock", s.childLock);
  s.pin = prefs.getString("pin", s.pin);
  prefs.end();
}

void settingsSave() {
  prefs.begin("ltimer", false);
  Settings &s = settings;
  prefs.putString("ssid", s.wifiSsid);
  prefs.putString("pass", s.wifiPass);
  prefs.putString("host", s.hostname);
  prefs.putString("tz", s.tz);
  prefs.putString("tzn", s.tzName);
  prefs.putString("ntp", s.ntpServer);
  prefs.putBool("c24", s.clock24h);
  prefs.putBool("bpct", s.batteryPercent);
  prefs.putBytes("pre", s.presets, sizeof(s.presets));
  prefs.putBool("snd", s.sound);
  prefs.putUChar("vol", s.volume);
  prefs.putUChar("alen3", s.alarmSecs);
  prefs.putUChar("bri", s.brightness);
  prefs.putUShort("dim", s.dimSecs);
  prefs.putUShort("off", s.offSecs);
  prefs.putUShort("slp", s.sleepSecs);
  prefs.putString("thn", s.themeName);
  prefs.putULong("tbg", s.theme.bg);
  prefs.putULong("tlq", s.theme.liquid);
  prefs.putULong("tac", s.theme.accent);
  prefs.putUInt("last32", s.lastSeconds);
  prefs.putBool("net", s.netEnabled);
  prefs.putUChar("flt", s.floater);
  prefs.putUChar("swm", s.swimmer);
  prefs.putUChar("pmode", s.powerMode);
  prefs.putBool("asave", s.autoSaver);
  prefs.putBool("lock", s.childLock);
  prefs.putString("pin", s.pin);
  prefs.end();
}

static String hex(uint32_t c) {
  char b[8];
  snprintf(b, sizeof(b), "#%06lX", (unsigned long)(c & 0xFFFFFF));
  return b;
}

static uint32_t parseHex(const char *s, uint32_t fallback) {
  if (!s) return fallback;
  if (*s == '#') s++;
  if (strlen(s) != 6) return fallback;
  return strtoul(s, nullptr, 16);
}

void settingsToJson(JsonDocument &doc) {
  Settings &s = settings;
  doc["ssid"] = s.wifiSsid;
  doc["hasPass"] = s.wifiPass.length() > 0;
  doc["hostname"] = s.hostname;
  doc["tz"] = s.tz;
  doc["tzName"] = s.tzName;
  doc["ntp"] = s.ntpServer;
  doc["clock24h"] = s.clock24h;
  doc["batteryPercent"] = s.batteryPercent;
  JsonArray p = doc["presets"].to<JsonArray>();
  for (auto v : s.presets) p.add(v);
  doc["netEnabled"] = s.netEnabled;
  doc["floater"] = s.floater;
  doc["swimmer"] = s.swimmer;
  doc["powerMode"] = s.powerMode;
  doc["autoSaver"] = s.autoSaver;
  JsonArray fl = doc["floaters"].to<JsonArray>();
  for (int i = 0; i < FLOATER_COUNT; i++) fl.add(FLOATER_NAMES[i]);
  JsonArray sw = doc["swimmers"].to<JsonArray>();
  for (int i = 0; i < SWIMMER_COUNT; i++) sw.add(SWIMMER_NAMES[i]);
  doc["childLock"] = s.childLock;
  doc["hasPin"] = s.pin.length() == 4;
  doc["sound"] = s.sound;
  doc["volume"] = s.volume;
  doc["alarmSecs"] = s.alarmSecs;
  doc["brightness"] = s.brightness;
  doc["dimSecs"] = s.dimSecs;
  doc["offSecs"] = s.offSecs;
  doc["sleepSecs"] = s.sleepSecs;
  doc["themeName"] = s.themeName;
  doc["bg"] = hex(s.theme.bg);
  doc["liquid"] = hex(s.theme.liquid);
  doc["accent"] = hex(s.theme.accent);
  JsonArray th = doc["themes"].to<JsonArray>();
  for (size_t i = 0; i < THEME_COUNT; i++) {
    JsonObject o = th.add<JsonObject>();
    o["name"] = THEMES[i].name;
    o["bg"] = hex(THEMES[i].t.bg);
    o["liquid"] = hex(THEMES[i].t.liquid);
    o["accent"] = hex(THEMES[i].t.accent);
  }
}

uint32_t settingsFromJson(const JsonDocument &doc) {
  Settings &s = settings;
  uint32_t ch = 0;
  if (doc["ssid"].is<const char *>()) {
    s.wifiSsid = doc["ssid"].as<const char *>();
    ch |= CH_WIFI;
  }

  if (doc["pass"].is<const char *>() && strlen(doc["pass"].as<const char *>()) > 0) {
    s.wifiPass = doc["pass"].as<const char *>();
    ch |= CH_WIFI;
  } else if (doc["clearPass"] | false) {
    s.wifiPass = "";
    ch |= CH_WIFI;
  }
  if (doc["hostname"].is<const char *>()) {
    String h = doc["hostname"].as<const char *>();
    h.trim();
    if (h.length()) s.hostname = h;
  }
  if (doc["tz"].is<const char *>()) {
    s.tz = doc["tz"].as<const char *>();
    ch |= CH_TIME;
  }
  if (doc["tzName"].is<const char *>()) s.tzName = doc["tzName"].as<const char *>();
  if (doc["ntp"].is<const char *>()) {
    s.ntpServer = doc["ntp"].as<const char *>();
    ch |= CH_TIME;
  }
  if (doc["batteryPercent"].is<bool>()) {
    s.batteryPercent = doc["batteryPercent"];
    ch |= CH_CLOCK;
  }
  if (doc["clock24h"].is<bool>()) {
    s.clock24h = doc["clock24h"];
    ch |= CH_CLOCK;
  }
  if (doc["presets"].is<JsonArrayConst>()) {
    JsonArrayConst a = doc["presets"];
    for (size_t i = 0; i < 4 && i < a.size(); i++) {
      int v = a[i] | 0;
      s.presets[i] = constrain(v, 1, 99 * 60 + 59);
    }
    ch |= CH_PRESETS;
  }
  if (doc["pin"].is<const char *>()) {
    String p = doc["pin"].as<const char *>();
    bool ok = p.length() == 4;
    for (char c : p) ok &= c >= '0' && c <= '9';
    if (ok || p.isEmpty()) { s.pin = p; ch |= CH_LOCK; }
    if (p.isEmpty()) s.childLock = false;
  }
  if (doc["childLock"].is<bool>()) {
    s.childLock = doc["childLock"].as<bool>() && s.pin.length() == 4;
    ch |= CH_LOCK;
  }
  if (doc["netEnabled"].is<bool>()) { s.netEnabled = doc["netEnabled"]; ch |= CH_NET; }
  if (doc["floater"].is<int>()) { s.floater = constrain(doc["floater"].as<int>(), 0, FLOATER_COUNT - 1); ch |= CH_SCENE; }
  if (doc["swimmer"].is<int>()) { s.swimmer = constrain(doc["swimmer"].as<int>(), 0, SWIMMER_COUNT - 1); ch |= CH_SCENE; }
  if (doc["powerMode"].is<int>()) { s.powerMode = constrain(doc["powerMode"].as<int>(), 0, 2); ch |= CH_MODE; }
  if (doc["autoSaver"].is<bool>()) { s.autoSaver = doc["autoSaver"]; ch |= CH_MODE; }
  if (doc["sound"].is<bool>()) { s.sound = doc["sound"]; ch |= CH_SOUND; }
  if (doc["volume"].is<int>()) { s.volume = constrain(doc["volume"].as<int>(), 0, 100); ch |= CH_SOUND; }
  if (doc["alarmSecs"].is<int>()) s.alarmSecs = constrain(doc["alarmSecs"].as<int>(), 1, 60);
  if (doc["brightness"].is<int>()) {
    s.brightness = constrain(doc["brightness"].as<int>(), 5, 255);
    ch |= CH_BRIGHT;
  }
  if (doc["dimSecs"].is<int>()) { s.dimSecs = constrain(doc["dimSecs"].as<int>(), 0, 3600); ch |= CH_POWER; }
  if (doc["offSecs"].is<int>()) { s.offSecs = constrain(doc["offSecs"].as<int>(), 0, 7200); ch |= CH_POWER; }
  if (doc["sleepSecs"].is<int>()) { s.sleepSecs = constrain(doc["sleepSecs"].as<int>(), 0, 7200); ch |= CH_POWER; }
  if (doc["themeName"].is<const char *>()) { s.themeName = doc["themeName"].as<const char *>(); ch |= CH_THEME; }
  if (doc["bg"].is<const char *>()) { s.theme.bg = parseHex(doc["bg"], s.theme.bg); ch |= CH_THEME; }
  if (doc["liquid"].is<const char *>()) { s.theme.liquid = parseHex(doc["liquid"], s.theme.liquid); ch |= CH_THEME; }
  if (doc["accent"].is<const char *>()) { s.theme.accent = parseHex(doc["accent"], s.theme.accent); ch |= CH_THEME; }
  return ch;
}
