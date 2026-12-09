#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

void netInit();
void netLoop();
bool netConnected();
String netInfoText();
bool netTimeValid();
void netApplyTime();
void netApplySettings(JsonDocument &doc);

enum class NetState { Off, Sleeping, Setup, Connecting, Connected };
NetState netState();
bool netRadioOn();           // radio powered (Wi-Fi on, not power-sleeping)
void netSetEnabled(bool on);  // master switch, remembered across reboots
void netWake();               // bring the radio back after a power-saving sleep
void netApplyPower();         // re-read the power mode (TX power, modem sleep)

struct NetScanItem {
  char ssid[33];
  int8_t rssi;
  bool secure;
};
void netScanStart();
int netScanPoll(NetScanItem *out, int max);  // -1 while scanning, else the number found
void netJoin(const String &ssid, const String &pass);
