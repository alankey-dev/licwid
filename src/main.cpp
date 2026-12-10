#include <Arduino.h>
#include <lvgl.h>
#include <sys/time.h>
#include "hal.h"
#include "net.h"
#include "ota.h"
#include "power.h"
#include "settings.h"
#include "ui.h"

struct Gesture {
  bool active;
  int x1, y1, x2, y2;
  uint32_t start, dur;
} gesture;

static void handleSerial() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      line += c;
      continue;
    }
    if (!line.length()) continue;
    String cmd = line;
    line = "";
    uiActivity();
    int a, b, c2, d, e;
    if (cmd == "shot") {
      halScreenshot(Serial);
    } else if (sscanf(cmd.c_str(), "tap %d %d", &a, &b) == 2) {
      gesture = {true, a, b, a, b, millis(), 90};
    } else if (sscanf(cmd.c_str(), "drag %d %d %d %d %d", &a, &b, &c2, &d, &e) == 5) {
      gesture = {true, a, b, c2, d, millis(), (uint32_t)e};
    } else if (cmd.startsWith("set ")) {
      JsonDocument doc;
      if (deserializeJson(doc, cmd.substring(4))) {
        Serial.println("bad json");
      } else {
        netApplySettings(doc);
        Serial.println("ok");
      }
    } else if (cmd.startsWith("time ")) {
      struct timeval tv = {(time_t)atoll(cmd.c_str() + 5), 0};
      settimeofday(&tv, nullptr);
      halRtcWrite(tv.tv_sec);
      uiRefreshStatus();
      Serial.println("ok");
    } else if (cmd == "touchlog on" || cmd == "touchlog off") {
      halTouchLog(cmd.endsWith("on"));
    } else if (cmd == "fps") {
      extern uint32_t flushUs, liquidUs;
      flushUs = liquidUs = 0;
      uint32_t f0 = halFrames(), t0 = millis();
      uint32_t lvUs = 0;
      while (millis() - t0 < 2000) {
        uiTick();
        uint32_t a = micros();
        lv_timer_handler();
        lvUs += micros() - a;
        delay(2);
      }
      Serial.printf("fps=%.1f flush=%lums liquid=%lums lvgl(incl flush)=%lums of 2000\n", (halFrames() - f0) / 2.0f, flushUs / 1000, liquidUs / 1000, lvUs / 1000);
    } else if (cmd == "status") {
      Battery bt = halBattery();
      Serial.printf("timer=%d remain=%lu bat=%d chg=%d wifi=%d heap=%lu psram=%lu\n", (int)uiTimerState(),
                    (unsigned long)uiRemaining(), bt.percent, bt.charging, netConnected(),
                    (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());
      Serial.printf("screen=%d dimmed=%d inactive=%lums\n", halScreenOn(), halDimmed(), (unsigned long)lv_display_get_inactive_time(nullptr));
      Serial.printf("mode=%s cpu=%uMHz net=%d\n", powerProfile().name, (unsigned)getCpuFrequencyMhz(), (int)netState());
      Serial.println(netInfoText());
    }
  }
}

static void runGesture() {
  if (!gesture.active) return;
  uint32_t t = millis() - gesture.start;
  if (t > gesture.dur + 40) {
    halInject(false, 0, 0);
    gesture.active = false;
    return;
  }
  float k = gesture.dur ? min(1.0f, (float)t / gesture.dur) : 1.0f;
  halInject(true, gesture.x1 + (gesture.x2 - gesture.x1) * k, gesture.y1 + (gesture.y2 - gesture.y1) * k);
}

void setup() {
  Serial.begin(115200);
  Serial.setTxBufferSize(16384);
  delay(200);
  Serial.println("\nLicwid Timer starting");
  settingsLoad();
  halInit();
  halSetBrightness(settings.brightness);
  setCpuFrequencyMhz(160);

  time_t utc;
  if (halRtcRead(utc)) {
    struct timeval tv = {utc, 0};
    settimeofday(&tv, nullptr);
  }
  netInit();
  uiInit();
  powerInit();
}

void loop() {
  handleSerial();
  runGesture();
  netLoop();
  uiTick();
  if (millis() > 15000) otaConfirm();
  uint32_t next = lv_timer_handler();
  powerIdle(uiNextEventMs());
  bool animating = halScreenOn() && uiTimerState() != TimerState::Idle;
  delay(constrain(next, 2u, animating ? 4u : halScreenOn() ? 15u : 60u));
}
