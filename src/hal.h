#pragma once
#include <Arduino.h>
#include <time.h>

void halInit();
void halSetBrightness(uint8_t v);
void halScreen(bool on);
bool halScreenOn();
void halDim(bool dim);
bool halDimmed();
void halDeepSleep();

enum class HalButton { None, BootShort, BootLong, PwrShort, PwrLong, Wake };
HalButton halPollButtons();
void halTouchLog(bool on);
int16_t halPressY();  // where the current touch began

struct Battery {
  int percent;
  bool charging;
  bool usb;
};
Battery halBattery();

bool halRtcRead(time_t &utc);
void halRtcWrite(time_t utc);

void audioStartAlarm(uint32_t seconds, uint8_t volume);
void audioStopAlarm();
bool audioAlarmPlaying();
void audioClick(uint8_t volume);

void halInject(bool pressed, int16_t x, int16_t y);
void halScreenshot(Stream &out);
uint32_t halFrames();
