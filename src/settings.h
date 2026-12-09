#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

struct Theme {
  uint32_t bg;
  uint32_t liquid;
  uint32_t accent;
};

struct Settings {
  String wifiSsid;
  String wifiPass;
  String hostname = "licwid";
  String tz = "GMT0BST,M3.5.0/1,M10.5.0";
  String tzName = "Europe/London";
  String ntpServer = "pool.ntp.org";
  bool clock24h = true;
  bool batteryPercent = false;
  uint16_t presets[4] = {5 * 60, 10 * 60, 15 * 60, 25 * 60};
  bool sound = true;
  uint8_t volume = 70;
  uint8_t alarmSecs = 3;
  uint8_t brightness = 200;
  uint16_t dimSecs = 30;
  uint16_t offSecs = 120;
  uint16_t sleepSecs = 60;
  String themeName = "Ocean";
  Theme theme = {0x07111F, 0x1E8CFF, 0x3FA9FF};
  uint32_t lastSeconds = 5 * 60;
  bool netEnabled = true;
  uint8_t floater = 0;
  uint8_t swimmer = 0;
  uint8_t powerMode = 0;  // 0 normal, 1 saver, 2 ultra
  bool autoSaver = true;  // drop to saver when the battery is low
  bool childLock = false;
  String pin;
};

extern Settings settings;

void settingsLoad();
void settingsSave();
void settingsToJson(JsonDocument &doc);

enum : uint32_t { CH_WIFI = 1, CH_TIME = 2, CH_THEME = 4, CH_PRESETS = 8, CH_BRIGHT = 16, CH_SOUND = 32, CH_CLOCK = 64, CH_POWER = 128, CH_LOCK = 256, CH_NET = 512, CH_SCENE = 1024, CH_MODE = 2048 };
uint32_t settingsFromJson(const JsonDocument &doc);

struct NamedTheme { const char *name; Theme t; };
extern const NamedTheme THEMES[];
extern const size_t THEME_COUNT;
