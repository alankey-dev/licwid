#include "power.h"
#include "board.h"
#include "hal.h"
#include "liquid.h"
#include "net.h"
#include "settings.h"
#include "ui.h"
#include <esp_sleep.h>
#include <driver/gpio.h>

static const PowerProfile PROFILES[] = {
    //  name      mhz  frame bri dim off  runOff sleep bub col wifi  lsleep
    {"Normal", 240, 30, 100, 0, 0, 0, 0, 12, 100, 0, false},
    {"Saver", 160, 50, 70, 15, 45, 0, 120, 5, 80, 600, true},
    {"Ultra", 80, 110, 35, 5, 15, 12, 30, 0, 55, 120, true},
};

static PowerMode effective = PowerMode::Normal;
static bool usb;
static int batPct = -1;
static uint32_t lastPoll;
static uint16_t curMhz;

PowerMode powerMode() { return effective; }
const PowerProfile &powerProfile() { return PROFILES[(int)effective]; }
bool powerOnUsb() { return usb; }
int powerBatteryPercent() { return batPct; }

static uint16_t pick(uint16_t user, uint16_t cap) {
  if (!cap) return user;
  return user == 0 || cap < user ? cap : user;
}
uint16_t powerDimSecs() { return pick(settings.dimSecs, powerProfile().dimSecs); }
uint16_t powerOffSecs() { return pick(settings.offSecs, powerProfile().offSecs); }
uint16_t powerSleepSecs() { return pick(settings.sleepSecs, powerProfile().sleepSecs); }
uint8_t powerBrightness() { return max(4, settings.brightness * powerProfile().brightPct / 100); }

uint32_t powerColour(uint32_t c) {
  uint32_t k = powerProfile().colourPct;
  return ((((c >> 16) & 255) * k / 100) << 16) | ((((c >> 8) & 255) * k / 100) << 8) | ((c & 255) * k / 100);
}

static PowerMode decide() {
  PowerMode m = (PowerMode)constrain((int)settings.powerMode, 0, 2);
  if (settings.autoSaver && !usb && batPct >= 0) {
    if (batPct <= 8 && m < PowerMode::Ultra) m = PowerMode::Ultra;
    else if (batPct <= 20 && m < PowerMode::Saver) m = PowerMode::Saver;
  }
  return m;
}

void powerApply() {
  effective = decide();
  const PowerProfile &p = powerProfile();
  halSetBrightness(powerBrightness());
  liquidSetBubbles(p.bubbles);
  uiApplyTheme();
  netApplyPower();
}

void powerInit() {
  Battery b = halBattery();
  usb = b.usb;
  batPct = b.charging ? -1 : b.percent;
  lastPoll = millis();
  powerApply();
}

static void setMhz(uint16_t mhz) {
  if (mhz == curMhz) return;
  curMhz = mhz;
  setCpuFrequencyMhz(mhz);
}

void powerTick(bool screenOn, bool animating, uint32_t idleMs) {
  uint32_t now = millis();
  if (now - lastPoll > 20000) {
    lastPoll = now;
    Battery b = halBattery();
    usb = b.usb;
    batPct = b.charging ? -1 : b.percent;
    if (decide() != effective) powerApply();
  }
  const PowerProfile &p = powerProfile();
  uint16_t mhz = 80;
  if (screenOn && animating) mhz = p.animMhz;
  else if (screenOn && idleMs < 3000) mhz = min<uint16_t>(p.animMhz, 160);
  setMhz(mhz);
}

void powerIdle(uint32_t nextEventMs) {
  if (!powerProfile().lightSleep || usb || halScreenOn() || netRadioOn() || audioAlarmPlaying()) return;
  if (nextEventMs < 30) return;
  uint32_t ms = min<uint32_t>(nextEventMs - 10, 1000);
  gpio_wakeup_enable((gpio_num_t)PIN_TP_INT, GPIO_INTR_LOW_LEVEL);
  gpio_wakeup_enable((gpio_num_t)PIN_BOOT, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_light_sleep_start();
}
