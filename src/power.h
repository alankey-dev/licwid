#pragma once
#include <Arduino.h>

enum class PowerMode : uint8_t { Normal, Saver, Ultra };

struct PowerProfile {
  const char *name;
  uint16_t animMhz;       // CPU clock while the liquid animates
  uint16_t frameMs;       // minimum time between liquid frames
  uint8_t brightPct;      // brightness ceiling
  uint16_t dimSecs;       // 0 = use the user's setting
  uint16_t offSecs;       // idle screen-off (timer not running); 0 = user's setting
  uint16_t runOffSecs;    // screen-off while a timer runs; 0 = stay on
  uint16_t sleepSecs;     // deep sleep after screen off; 0 = user's setting
  uint8_t bubbles;
  uint8_t colourPct;      // liquid brightness; darker pixels cost less on AMOLED
  uint16_t wifiIdleSecs;  // radio sleeps after this long without use on battery; 0 = never
  bool lightSleep;        // light-sleep between wakeups while the screen is off
};

PowerMode powerMode();  // the mode in force (user choice, or forced down when the battery is low)
const PowerProfile &powerProfile();
bool powerOnUsb();
int powerBatteryPercent();

uint16_t powerDimSecs();
uint16_t powerOffSecs();
uint16_t powerSleepSecs();
uint8_t powerBrightness();  // user brightness after the mode's ceiling
uint32_t powerColour(uint32_t rgb);

void powerInit();
void powerTick(bool screenOn, bool animating, uint32_t idleMs);
void powerApply();  // push the current mode to the display, liquid and radio
// Light-sleeps when nothing needs the CPU. nextEventMs: time until the next thing the app must do.
void powerIdle(uint32_t nextEventMs);
