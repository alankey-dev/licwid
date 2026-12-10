#include "hal.h"
#include "board.h"
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <lvgl.h>
#include <touch/TouchDrvCST92xx.h>
#include <SensorPCF85063.hpp>
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#include <ESP_I2S.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <WiFi.h>

static Arduino_DataBus *bus;
static Arduino_CO5300 *gfx;
static TouchDrvCST92xx touch;
static SensorPCF85063 rtc;
static XPowersPMU pmu;
static bool hasTouch, hasRtc, hasPmu;

static uint16_t *mirror;
static volatile bool injActive;
static int16_t injX, injY;

uint32_t flushUs;
static void flushCb(lv_display_t *disp, const lv_area_t *a, uint8_t *px) {
  uint32_t t0 = micros();
  uint32_t w = lv_area_get_width(a), h = lv_area_get_height(a);
  if (mirror)
    for (uint32_t r = 0; r < h; r++) memcpy(mirror + (a->y1 + r) * LCD_W + a->x1, px + r * w * 2, w * 2);
  gfx->draw16bitRGBBitmap(a->x1, a->y1, (uint16_t *)px, w, h);
  flushUs += micros() - t0;
  lv_display_flush_ready(disp);
}

static void rounderCb(lv_event_t *e) {
  lv_area_t *a = (lv_area_t *)lv_event_get_param(e);
  a->x1 &= ~1;
  a->y1 &= ~1;
  a->x2 |= 1;
  a->y2 |= 1;
}

static bool tpSwap = TP_SWAP_XY, tpMirX = TP_MIRROR_X, tpMirY = TP_MIRROR_Y;
static bool touchLog;
static bool screenOff;
static volatile bool wokeByTouch;

static const uint32_t RELEASE_MS = 70;
static int16_t lastX, lastY;
static uint32_t lastSeen;
static bool down;

static void readTouch(lv_indev_data_t *data) {
  int16_t x, y;
  if (injActive) {
    if (screenOff) {
      wokeByTouch = true;
      data->state = LV_INDEV_STATE_RELEASED;
      return;
    }
    data->point.x = injX;
    data->point.y = injY;
    data->state = LV_INDEV_STATE_PRESSED;
    return;
  }
  uint32_t now = millis();
  if (hasTouch && touch.getPoint(&x, &y, 1)) {
    if (touchLog) Serial.printf("touch raw %d %d\n", x, y);
    if (tpSwap) std::swap(x, y);
    if (tpMirX) x = LCD_W - 1 - x;
    if (tpMirY) y = LCD_H - 1 - y;
    lastX = constrain(x, 0, LCD_W - 1);
    lastY = constrain(y, 0, LCD_H - 1);
    lastSeen = now;
    if (!down && screenOff) wokeByTouch = true;
    down = true;
  } else if (down && now - lastSeen > RELEASE_MS) {
    down = false;
  }
  data->point.x = lastX;
  data->point.y = lastY;

  data->state = down && !screenOff ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static int16_t pressY;

static void touchCb(lv_indev_t *, lv_indev_data_t *data) {
  static bool wasPressed;
  readTouch(data);
  bool pressed = data->state == LV_INDEV_STATE_PRESSED;
  if (pressed && !wasPressed) pressY = data->point.y;
  wasPressed = pressed;
}

void halTouchLog(bool on) { touchLog = on; }

static uint32_t tickCb() { return millis(); }
static volatile uint32_t frames;
uint32_t halFrames() { return frames; }
static void refrReadyCb(lv_event_t *) { frames++; }

static I2SClass i2s;
static bool audioOk;
static volatile bool alarmRun;
static volatile uint32_t alarmUntil;
static TaskHandle_t audioTask;
static const uint32_t SR = 16000;

static void esWrite(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}
static uint8_t esRead(uint8_t reg) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)ES8311_ADDR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0;
}

static bool es8311Init() {
  Wire.beginTransmission(ES8311_ADDR);
  if (Wire.endTransmission() != 0) return false;
  esWrite(0x00, 0x1F);
  delay(20);
  esWrite(0x00, 0x00);
  esWrite(0x01, 0x30);
  esWrite(0x02, 0x00);
  esWrite(0x03, 0x10);
  esWrite(0x16, 0x24);
  esWrite(0x04, 0x10);
  esWrite(0x05, 0x00);
  esWrite(0x0B, 0x00);
  esWrite(0x0C, 0x00);
  esWrite(0x10, 0x1F);
  esWrite(0x11, 0x7F);
  esWrite(0x00, 0x80);
  esWrite(0x01, 0x3F);
  esWrite(0x02, 0x00);
  esWrite(0x05, 0x00);
  esWrite(0x03, 0x10);
  esWrite(0x04, 0x10);
  esWrite(0x07, 0x00);
  esWrite(0x08, 0xFF);
  esWrite(0x06, 0x03);
  esWrite(0x13, 0x10);
  esWrite(0x1B, 0x0A);
  esWrite(0x1C, 0x6A);
  esWrite(0x09, 0x0C);
  esWrite(0x0A, 0x0C);
  esWrite(0x17, 0xBF);
  esWrite(0x0E, 0x02);
  esWrite(0x12, 0x00);
  esWrite(0x14, 0x1A);
  esWrite(0x0D, 0x01);
  esWrite(0x15, 0x40);
  esWrite(0x37, 0x08);
  esWrite(0x45, 0x00);
  esWrite(0x31, 0x00);
  esWrite(0x32, 0xBF);
  Serial.printf("ES8311 id %02X %02X\n", esRead(0xFD), esRead(0xFE));
  return true;
}

static void esVolume(uint8_t vol) {
  esWrite(0x32, vol == 0 ? 0 : 0x83 + (uint16_t)vol * 0x3C / 100);
}

static void playNote(float freq, uint32_t ms, uint32_t slotMs, float amp) {
  static int16_t buf[256 * 2];
  uint32_t total = SR * slotMs / 1000, sounding = SR * ms / 1000, n = 0;
  float ph = 0, ph2 = 0, inc = 2 * PI * freq / SR, inc2 = 2 * PI * freq * 2.01f / SR;
  while (n < total) {
    if ((!alarmRun || (int32_t)(millis() - alarmUntil) >= 0) && amp > 0.05f && slotMs > 100) return;
    uint32_t chunk = min<uint32_t>(256, total - n);
    for (uint32_t i = 0; i < chunk; i++, n++) {
      float s = 0;
      if (n < sounding) {
        float t = (float)n / SR;
        float env = expf(-t * 5.5f) * min(1.0f, n / 40.0f);
        s = (sinf(ph) + 0.35f * sinf(ph2)) * env * amp;
        ph += inc;
        ph2 += inc2;
        if (ph > 2 * PI) ph -= 2 * PI;
        if (ph2 > 2 * PI) ph2 -= 2 * PI;
      }
      int16_t v = (int16_t)(s * 22000);
      buf[i * 2] = v;
      buf[i * 2 + 1] = v;
    }
    i2s.write((uint8_t *)buf, chunk * 4);
  }
}

static void audioLoop(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (!audioOk) continue;
    digitalWrite(PIN_PA_EN, HIGH);
    if (alarmRun) {
      while (alarmRun && millis() < alarmUntil) {
        playNote(1318.5f, 600, 220, 0.8f);
        playNote(1046.5f, 600, 220, 0.8f);
        playNote(1568.0f, 900, 900, 0.8f);
        for (int i = 0; i < 10 && alarmRun; i++) playNote(0, 0, 50, 0);
      }
      alarmRun = false;
    } else {
      playNote(2200, 25, 40, 0.25f);
    }
    playNote(0, 0, 60, 0);
    digitalWrite(PIN_PA_EN, LOW);
  }
}

void audioStartAlarm(uint32_t seconds, uint8_t volume) {
  if (audioOk) esVolume(volume);
  alarmUntil = millis() + seconds * 1000;
  alarmRun = true;
  if (audioTask) xTaskNotifyGive(audioTask);
}
void audioStopAlarm() { alarmRun = false; }
bool audioAlarmPlaying() { return alarmRun; }
void audioClick(uint8_t volume) {
  if (alarmRun || !audioTask) return;
  if (audioOk) esVolume(volume);
  xTaskNotifyGive(audioTask);
}

int16_t halPressY() { return pressY; }

void halInject(bool pressed, int16_t x, int16_t y) {
  injX = x;
  injY = y;
  injActive = pressed;
}

void halScreenshot(Stream &out) {
  if (!mirror) mirror = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
  lv_refr_now(nullptr);
  out.printf("SHOT %d %d\n", LCD_W, LCD_H);
  out.write((uint8_t *)mirror, LCD_W * LCD_H * 2);
  out.flush();
  out.print("\nEND\n");
}

static uint8_t brightness = 200;
static bool dimmed;
void halDim(bool dim) {
  if (dim == dimmed) return;
  dimmed = dim;
  if (gfx && !screenOff) gfx->setBrightness(dim ? max(4, brightness / 6) : brightness);
}
bool halDimmed() { return dimmed; }

void halDeepSleep() {
  Serial.println("Deep sleep: touch the screen or press BOOT to wake");
  Serial.flush();
  audioStopAlarm();
  digitalWrite(PIN_PA_EN, LOW);
  if (gfx) {
    gfx->setBrightness(0);
    gfx->displayOff();
  }
  WiFi.mode(WIFI_OFF);

  esp_sleep_enable_ext1_wakeup((1ULL << PIN_TP_INT) | (1ULL << PIN_BOOT), ESP_EXT1_WAKEUP_ANY_LOW);
  esp_deep_sleep_start();
}
void halSetBrightness(uint8_t v) {
  brightness = v;
  if (gfx && !screenOff) gfx->setBrightness(dimmed ? max(4, v / 6) : v);
}

void halScreen(bool on) {
  if (!gfx || on == !screenOff) return;
  screenOff = !on;
  if (on) {
    dimmed = false;
    gfx->displayOn();
    gfx->setBrightness(brightness);
  } else {
    gfx->setBrightness(0);
    gfx->displayOff();
  }
}
bool halScreenOn() { return !screenOff; }

static uint32_t bootDownAt, lastPmuPoll;
static bool bootDown, bootLongSent;

HalButton halPollButtons() {
  uint32_t now = millis();
  if (wokeByTouch) {
    wokeByTouch = false;
    return HalButton::Wake;
  }
  bool b = digitalRead(PIN_BOOT) == LOW;
  if (b && !bootDown) {
    bootDown = true;
    bootLongSent = false;
    bootDownAt = now;
  } else if (b && bootDown && !bootLongSent && now - bootDownAt > 700) {
    bootLongSent = true;
    return HalButton::BootLong;
  } else if (!b && bootDown) {
    bootDown = false;
    if (!bootLongSent && now - bootDownAt > 30) return HalButton::BootShort;
  }
  if (hasPmu && now - lastPmuPoll > 80) {
    lastPmuPoll = now;
    pmu.getIrqStatus();
    bool shortP = pmu.isPekeyShortPressIrq();
    bool longP = pmu.isPekeyLongPressIrq();
    if (shortP || longP) pmu.clearIrqStatus();
    if (shortP) return HalButton::PwrShort;
    if (longP) return HalButton::PwrLong;
  }
  return HalButton::None;
}

Battery halBattery() {
  Battery b{-1, false, false};
  if (!hasPmu) return b;
  b.usb = pmu.isVbusIn();
  b.charging = pmu.isCharging();
  if (pmu.isBatteryConnect()) b.percent = pmu.getBatteryPercent();
  return b;
}

static time_t utcFromTm(const struct tm &t) {
  int y = t.tm_year + 1900, m = t.tm_mon + 1, d = t.tm_mday;
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long days = (long)era * 146097 + (long)doe - 719468;
  return (time_t)days * 86400 + t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
}

bool halRtcRead(time_t &utc) {
  if (!hasRtc) return false;
  struct tm t = rtc.getDateTime().toUnixTime();
  if (t.tm_year + 1900 < 2024) return false;
  utc = utcFromTm(t);
  return true;
}

void halRtcWrite(time_t utc) {
  if (!hasRtc) return;
  struct tm t;
  gmtime_r(&utc, &t);
  rtc.setDateTime(RTC_DateTime(t));
}

void halInit() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);

  hasPmu = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, PIN_I2C_SDA, PIN_I2C_SCL);
  if (hasPmu) {
    pmu.enableBattDetection();
    pmu.enableBattVoltageMeasure();
    pmu.disableSystemVoltageMeasure();
    pmu.disableVbusVoltageMeasure();
    pmu.disableTSPinMeasure();
    pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    pmu.clearIrqStatus();
    pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ | XPOWERS_AXP2101_PKEY_LONG_IRQ);
  }
  pinMode(PIN_BOOT, INPUT_PULLUP);
  Serial.printf("PMU %s\n", hasPmu ? "ok" : "missing");

  hasRtc = rtc.begin(Wire, PIN_I2C_SDA, PIN_I2C_SCL);
  Serial.printf("RTC %s\n", hasRtc ? "ok" : "missing");

  bus = new Arduino_ESP32QSPI(PIN_LCD_CS, PIN_LCD_SCLK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3);
  gfx = new Arduino_CO5300(bus, PIN_LCD_RST, 0, LCD_W, LCD_H, LCD_COL_OFFSET, 0, 0, 0);
  if (!gfx->begin(80000000)) Serial.println("Display init failed");
  gfx->fillScreen(0x0000);

  touch.setPins(PIN_TP_RST, PIN_TP_INT);
  hasTouch = touch.begin(Wire, TP_ADDR, PIN_I2C_SDA, PIN_I2C_SCL);
  Serial.printf("Touch %s\n", hasTouch ? "ok" : "missing");

  lv_init();
  lv_tick_set_cb(tickCb);
  lv_display_t *disp = lv_display_create(LCD_W, LCD_H);
  size_t bufBytes = LCD_W * 60 * 2;
  void *b1 = heap_caps_malloc(bufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  void *b2 = heap_caps_malloc(bufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  lv_display_set_buffers(disp, b1, b2, bufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flushCb);
  lv_display_add_event_cb(disp, rounderCb, LV_EVENT_INVALIDATE_AREA, nullptr);
  lv_display_add_event_cb(disp, refrReadyCb, LV_EVENT_REFR_READY, nullptr);

  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchCb);
  lv_indev_set_long_press_time(indev, 1000);

  pinMode(PIN_PA_EN, OUTPUT);
  digitalWrite(PIN_PA_EN, LOW);

  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_DOUT, PIN_I2S_DIN, PIN_I2S_MCLK);
  audioOk = i2s.begin(I2S_MODE_STD, SR, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  if (audioOk) {
    delay(10);
    audioOk = es8311Init();
  }
  Serial.printf("Audio %s\n", audioOk ? "ok" : "missing");
  xTaskCreatePinnedToCore(audioLoop, "audio", 4096, nullptr, 5, &audioTask, 0);
}
