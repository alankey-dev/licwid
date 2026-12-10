#include "ui.h"
#include "board.h"
#include "hal.h"
#include "liquid.h"
#include "net.h"
#include "ota.h"
#include "power.h"
#include "settings.h"
#include <lvgl.h>

LV_FONT_DECLARE(font_time);
LV_FONT_DECLARE(font_time_sm);
LV_FONT_DECLARE(font_roller);
LV_FONT_DECLARE(font_btn);
LV_FONT_DECLARE(font_start);
LV_FONT_DECLARE(font_status);
LV_FONT_DECLARE(font_small);

static lv_obj_t *scrPick, *scrRun;

static lv_obj_t *sbar, *sbWifi, *sbTime, *sbDate, *sbBatBody, *sbBatFill, *sbBatPct, *sbCharge;

static lv_obj_t *rollHr, *rollMin, *rollSec, *colon2Lbl, *hrLbl, *hrBtn, *hrBtnLbl;
static bool showHours;
static lv_obj_t *presetBtn[4], *presetLbl[4], *presetUnit[4], *startBtn, *startLbl, *colonLbl, *minLbl, *secLbl;
static lv_obj_t *fades[6];

static int digitMode = -1;
static void setDigits(uint32_t secs);
static lv_obj_t *digitBox, *digit[8], *subLbl, *pauseBtn, *stopBtn, *iconPause, *iconPlay, *iconStop;

static lv_obj_t *toast, *toastLbl;
static uint32_t toastUntil;

static TimerState state = TimerState::Idle;
static uint32_t totalMs, remainMs, endAt;
static uint32_t lastFrame, lastShownSec = UINT32_MAX, lastStatus, lastBattery;

static lv_obj_t *alertWash;
static uint32_t flashStart, flashUntil;
static const uint32_t PULSE_MS = 1500;
static const lv_opa_t PULSE_MAX = LV_OPA_50;

static void stopFlash() {
  if (!flashUntil) return;
  flashUntil = 0;
  lv_obj_add_flag(alertWash, LV_OBJ_FLAG_HIDDEN);
}

static lv_color_t C(uint32_t rgb) { return lv_color_hex(rgb); }
static float luminance(uint32_t c) {
  return (0.2126f * ((c >> 16) & 0xFF) + 0.7152f * ((c >> 8) & 0xFF) + 0.0722f * (c & 0xFF)) / 255.0f;
}

static void click() {
  if (settings.sound) audioClick(settings.volume / 2);
}

static bool unlockedRun;
static uint32_t adultUntil;
static const uint32_t ADULT_MS = 2 * 60 * 1000;
static lv_obj_t *lockBtn;
static void updateRunControls();
static void buildLockButton();

static bool lockActive() { return settings.childLock && settings.pin.length() == 4; }
static bool runLocked() {
  return lockActive() && (state == TimerState::Running || state == TimerState::Paused) && !unlockedRun;
}
static bool adultOk() { return !lockActive() || (adultUntil && (int32_t)(adultUntil - millis()) > 0); }

enum class PinMode { Verify, SetNew, Confirm };
static lv_obj_t *pinView, *pinTitle, *pinDots[4];
static String pinEntry, pinFirst;
static PinMode padMode;
static void (*pinOnOk)();
static uint8_t pinFails;
static uint32_t pinBlockedUntil;

static void pinPaintDots() {
  for (int i = 0; i < 4; i++)
    lv_obj_set_style_bg_opa(pinDots[i], i < (int)pinEntry.length() ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

static void shakeCb(void *o, int32_t v) { lv_obj_set_style_translate_x((lv_obj_t *)o, v, 0); }
static void pinShake() {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, pinTitle);
  lv_anim_set_exec_cb(&a, shakeCb);
  lv_anim_set_values(&a, -10, 10);
  lv_anim_set_duration(&a, 60);
  lv_anim_set_playback_duration(&a, 60);
  lv_anim_set_repeat_count(&a, 3);
  lv_anim_set_completed_cb(&a, [](lv_anim_t *a) { lv_obj_set_style_translate_x((lv_obj_t *)a->var, 0, 0); });
  lv_anim_start(&a);
}

static const char *pinTitleFor(PinMode m) {
  return m == PinMode::Verify ? "Enter PIN" : m == PinMode::SetNew ? "Choose a 4-digit PIN" : "Enter it again";
}

static void pinShow(PinMode m, void (*ok)()) {
  padMode = m;
  pinOnOk = ok;
  pinEntry = "";
  lv_label_set_text(pinTitle, pinTitleFor(m));
  pinPaintDots();
  lv_obj_remove_flag(pinView, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(pinView);
}

static void pinHide() { lv_obj_add_flag(pinView, LV_OBJ_FLAG_HIDDEN); }

static void pinComplete() {
  if (padMode == PinMode::Verify) {
    if (pinEntry == settings.pin) {
      pinFails = 0;
      adultUntil = millis() + ADULT_MS;
      unlockedRun = true;
      pinHide();
      updateRunControls();
      if (pinOnOk) pinOnOk();
    } else {
      pinEntry = "";
      if (++pinFails >= 5) {
        pinFails = 0;
        pinBlockedUntil = millis() + 30000;
        lv_label_set_text(pinTitle, "Too many tries, wait 30 s");
      } else {
        lv_label_set_text(pinTitle, "Wrong PIN");
      }
      pinShake();
    }
  } else if (padMode == PinMode::SetNew) {
    pinFirst = pinEntry;
    pinEntry = "";
    padMode = PinMode::Confirm;
    lv_label_set_text(pinTitle, pinTitleFor(padMode));
  } else {
    if (pinEntry == pinFirst) {
      settings.pin = pinEntry;
      settings.childLock = true;
      settingsSave();
      adultUntil = millis() + ADULT_MS;
      pinHide();
      if (pinOnOk) pinOnOk();
    } else {
      pinEntry = "";
      padMode = PinMode::SetNew;
      lv_label_set_text(pinTitle, "Didn't match, try again");
      pinShake();
    }
  }
  pinPaintDots();
}

static void pinKey(lv_event_t *e) {
  lv_obj_t *m = (lv_obj_t *)lv_event_get_target(e);
  const char *t = lv_buttonmatrix_get_button_text(m, lv_buttonmatrix_get_selected_button(m));
  if (!t) return;
  if (!strcmp(t, "Exit")) {
    pinHide();
    return;
  }
  if (!strcmp(t, "Del")) {
    if (pinEntry.length()) pinEntry.remove(pinEntry.length() - 1);
    pinPaintDots();
    return;
  }
  if (pinBlockedUntil && (int32_t)(pinBlockedUntil - millis()) > 0) {
    pinShake();
    return;
  }
  pinBlockedUntil = 0;
  if (pinEntry.length() < 4) pinEntry += t;
  pinPaintDots();
  if (pinEntry.length() == 4) pinComplete();
}

static void buildPinPad() {
  pinView = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(pinView);
  lv_obj_set_size(pinView, LCD_W, LCD_H);
  lv_obj_set_style_bg_opa(pinView, LV_OPA_COVER, 0);
  lv_obj_add_flag(pinView, (lv_obj_flag_t)(LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE));

  pinTitle = lv_label_create(pinView);
  lv_obj_set_style_text_font(pinTitle, &font_status, 0);
  lv_obj_set_style_text_color(pinTitle, lv_color_white(), 0);
  lv_obj_align(pinTitle, LV_ALIGN_TOP_MID, 0, 72);

  lv_obj_t *dots = lv_obj_create(pinView);
  lv_obj_remove_style_all(dots);
  lv_obj_set_size(dots, 140, 20);
  lv_obj_align(dots, LV_ALIGN_TOP_MID, 0, 106);
  lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  for (int i = 0; i < 4; i++) {
    lv_obj_t *d = lv_obj_create(dots);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 14, 14);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(d, 2, 0);
    lv_obj_set_style_border_color(d, lv_color_white(), 0);
    lv_obj_set_style_bg_color(d, lv_color_white(), 0);
    pinDots[i] = d;
  }

  static const char *map[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n", "Exit", "0", "Del", ""};
  lv_obj_t *m = lv_buttonmatrix_create(pinView);
  lv_buttonmatrix_set_map(m, map);
  lv_obj_set_size(m, 252, 284);
  lv_obj_align(m, LV_ALIGN_TOP_MID, 0, 138);
  lv_obj_set_style_bg_opa(m, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(m, 0, 0);
  lv_obj_set_style_pad_all(m, 0, 0);
  lv_obj_set_style_pad_gap(m, 10, 0);
  lv_obj_set_style_text_font(m, &font_btn, LV_PART_ITEMS);
  lv_obj_set_style_text_color(m, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(m, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(m, LV_OPA_10, LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(m, LV_OPA_30, LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_radius(m, LV_RADIUS_CIRCLE, LV_PART_ITEMS);
  lv_obj_set_style_border_width(m, 0, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(m, 0, LV_PART_ITEMS);
  lv_obj_add_event_cb(m, pinKey, LV_EVENT_VALUE_CHANGED, nullptr);
}

static lv_obj_t *qs, *qsSound, *qsVol, *qsBright, *qsBatPct, *qsLock, *netView, *netInfo;
static const int MAX_OVERLAYS = 8, MAX_ACCENT_BTNS = 16;
static lv_obj_t *overlays[MAX_OVERLAYS], *accentBtn[MAX_ACCENT_BTNS], *accentSw[3];
static int overlayN, accentN, accentSwN;
static bool overlayOpen() {
  for (int i = 0; i < overlayN; i++)
    if (!lv_obj_has_flag(overlays[i], LV_OBJ_FLAG_HIDDEN)) return true;
  return false;
}

static void qsClose() {
  settingsSave();
  for (int i = 0; i < overlayN; i++) lv_obj_add_flag(overlays[i], LV_OBJ_FLAG_HIDDEN);
}

static void qsOpen() {
  if (settings.sound) lv_obj_add_state(qsSound, LV_STATE_CHECKED);
  else lv_obj_remove_state(qsSound, LV_STATE_CHECKED);
  if (settings.batteryPercent) lv_obj_add_state(qsBatPct, LV_STATE_CHECKED);
  else lv_obj_remove_state(qsBatPct, LV_STATE_CHECKED);
  if (lockActive()) lv_obj_add_state(qsLock, LV_STATE_CHECKED);
  else lv_obj_remove_state(qsLock, LV_STATE_CHECKED);
  lv_slider_set_value(qsVol, settings.volume, LV_ANIM_OFF);
  lv_slider_set_value(qsBright, settings.brightness, LV_ANIM_OFF);
  lv_obj_remove_flag(qs, LV_OBJ_FLAG_HIDDEN);
}

static void sbarClicked(lv_event_t *) {
  if (adultOk()) qsOpen();
  else pinShow(PinMode::Verify, qsOpen);
}

static void swiped(lv_event_t *) {
  lv_indev_t *indev = lv_indev_active();
  lv_dir_t dir = lv_indev_get_gesture_dir(indev);
  if (dir != LV_DIR_TOP && dir != LV_DIR_BOTTOM) return;
  // A vertical swipe is never a tap on whatever it started on.
  lv_indev_wait_release(indev);
  if (!lv_obj_has_flag(pinView, LV_OBJ_FLAG_HIDDEN)) return;
  if (dir == LV_DIR_TOP && overlayOpen() && halPressY() > LCD_H - 120) qsClose();
  else if (dir == LV_DIR_BOTTOM && !overlayOpen() && halPressY() < 80) sbarClicked(nullptr);
}

static void swipeable(lv_obj_t *o) {
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_add_event_cb(o, swiped, LV_EVENT_GESTURE, nullptr);
}

static lv_obj_t *qsRow(lv_obj_t *parent, const char *text) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, 280, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t *l = lv_label_create(row);
  lv_obj_set_style_text_font(l, &font_status, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_label_set_text(l, text);
  return row;
}

static lv_obj_t *qsSwitch(lv_obj_t *row) {
  lv_obj_t *sw = lv_switch_create(row);
  lv_obj_set_size(sw, 58, 32);
  return sw;
}

static lv_obj_t *qsSlider(lv_obj_t *parent, int min, int max) {
  lv_obj_t *sl = lv_slider_create(parent);
  lv_obj_set_size(sl, 260, 10);
  lv_slider_set_range(sl, min, max);
  lv_obj_set_ext_click_area(sl, 18);
  return sl;
}

static lv_obj_t *pillButton(lv_obj_t *parent, const char *text, bool filled, lv_event_cb_t cb, int w = 150) {
  lv_obj_t *b = lv_button_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, w, 50);
  if (filled && accentN < MAX_ACCENT_BTNS) accentBtn[accentN++] = b;
  lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(b, filled ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(0x3FA9FF), 0);
  lv_obj_set_style_border_width(b, filled ? 0 : 2, 0);
  lv_obj_set_style_border_color(b, lv_color_white(), 0);
  lv_obj_set_style_border_opa(b, LV_OPA_50, 0);
  lv_obj_set_ext_click_area(b, 10);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &font_status, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

static lv_obj_t *netSwitch, *scanView, *scanList, *scanMsg, *passView, *passTitle, *passTa, *passKb, *powerView, *powerBtn[3], *powerDesc, *powerAuto;
static NetScanItem scanItems[12];
static bool scanning;
static char joinSsid[33];

static lv_obj_t *makeOverlay() {
  lv_obj_t *o = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, LCD_W, LCD_H);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_add_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(o, 12, 0);
  if (overlayN < MAX_OVERLAYS) overlays[overlayN++] = o;
  return o;
}

static lv_obj_t *heading(lv_obj_t *p, const char *t) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, &font_start, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_label_set_text(l, t);
  return l;
}

static lv_obj_t *infoLabel(lv_obj_t *p, const char *t) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, &font_status, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_obj_set_style_text_opa(l, LV_OPA_80, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(l, 6, 0);
  lv_label_set_text(l, t);
  return l;
}

static lv_obj_t *buttonRow(lv_obj_t *p, int w) {
  lv_obj_t *r = lv_obj_create(p);
  lv_obj_remove_style_all(r);
  lv_obj_set_size(r, w, 56);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(r, 10, 0);
  return r;
}

static void hide(lv_obj_t *o) { lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
static void reveal(lv_obj_t *o) { lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN); }

static void netPaint() {
  lv_label_set_text(netInfo, netInfoText().c_str());
  if (settings.netEnabled) lv_obj_add_state(netSwitch, LV_STATE_CHECKED);
  else lv_obj_remove_state(netSwitch, LV_STATE_CHECKED);
}

static void netOpen(lv_event_t *) {
  netPaint();
  reveal(netView);
}

static void scanFill(int n) {
  lv_obj_clean(scanList);
  if (n <= 0) {
    lv_label_set_text(scanMsg, "No networks found");
    reveal(scanMsg);
    return;
  }
  hide(scanMsg);
  for (int i = 0; i < n; i++) {
    char txt[48];
    snprintf(txt, sizeof(txt), scanItems[i].secure ? "%s" : "%s (open)", scanItems[i].ssid);
    lv_obj_t *b = lv_list_add_button(scanList, nullptr, txt);
    lv_obj_set_style_bg_opa(b, LV_OPA_20, 0);
    lv_obj_set_style_bg_color(b, lv_color_white(), 0);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_text_color(b, lv_color_white(), 0);
    lv_obj_set_style_text_font(b, &font_status, 0);
    lv_label_set_long_mode(lv_obj_get_child(b, 0), LV_LABEL_LONG_DOT);
    lv_obj_add_event_cb(b, [](lv_event_t *e) {
      const NetScanItem &it = scanItems[(intptr_t)lv_event_get_user_data(e)];
      strlcpy(joinSsid, it.ssid, sizeof(joinSsid));
      if (!it.secure) {
        netJoin(joinSsid, "");
        hide(scanView);
        uiToast(String("Joining ") + joinSsid);
        return;
      }
      lv_label_set_text(passTitle, joinSsid);
      lv_textarea_set_text(passTa, "");
      reveal(passView);
    }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
}

static void scanBegin() {
  if (!netRadioOn()) {
    lv_obj_clean(scanList);
    lv_label_set_text(scanMsg, "Turn Wi-Fi on first");
    reveal(scanMsg);
    return;
  }
  lv_obj_clean(scanList);
  lv_label_set_text(scanMsg, "Scanning...");
  reveal(scanMsg);
  netScanStart();
  scanning = true;
}

static void buildNetworkView() {
  netView = makeOverlay();
  swipeable(netView);
  heading(netView, "Wi-Fi");
  lv_obj_t *row = qsRow(netView, "Wi-Fi on");
  netSwitch = qsSwitch(row);
  accentSw[accentSwN++] = netSwitch;
  lv_obj_add_event_cb(netSwitch, [](lv_event_t *) {
    netSetEnabled(lv_obj_has_state(netSwitch, LV_STATE_CHECKED));
    lv_label_set_text(netInfo, netInfoText().c_str());
  }, LV_EVENT_VALUE_CHANGED, nullptr);
  netInfo = infoLabel(netView, "");
  lv_obj_t *r = buttonRow(netView, 330);
  pillButton(r, "Join", false, [](lv_event_t *) {
    reveal(scanView);
    scanBegin();
  }, 110);
  pillButton(r, "Wake", false, [](lv_event_t *) {
    netWake();
    netPaint();
  }, 110);
  pillButton(r, "Back", true, [](lv_event_t *) { hide(netView); }, 100);

  scanView = makeOverlay();
  heading(scanView, "Join Wi-Fi");
  scanMsg = infoLabel(scanView, "Scanning...");
  scanList = lv_list_create(scanView);
  lv_obj_set_size(scanList, 310, 190);
  lv_obj_set_style_bg_opa(scanList, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(scanList, 0, 0);
  lv_obj_set_style_pad_all(scanList, 0, 0);
  lv_obj_set_style_pad_row(scanList, 6, 0);
  r = buttonRow(scanView, 310);
  pillButton(r, "Rescan", false, [](lv_event_t *) { scanBegin(); }, 140);
  pillButton(r, "Back", true, [](lv_event_t *) { hide(scanView); }, 140);

  passView = makeOverlay();
  lv_obj_set_layout(passView, LV_LAYOUT_NONE);
  passTitle = infoLabel(passView, "");
  lv_obj_set_width(passTitle, 240);
  lv_label_set_long_mode(passTitle, LV_LABEL_LONG_DOT);
  lv_obj_align(passTitle, LV_ALIGN_TOP_MID, 0, 38);
  passTa = lv_textarea_create(passView);
  lv_textarea_set_one_line(passTa, true);
  lv_textarea_set_password_mode(passTa, true);
  lv_textarea_set_placeholder_text(passTa, "Password");
  lv_textarea_set_max_length(passTa, 63);
  lv_obj_set_size(passTa, 300, 44);
  lv_obj_set_style_text_font(passTa, &font_status, 0);
  lv_obj_align(passTa, LV_ALIGN_TOP_MID, 0, 74);
  passKb = lv_keyboard_create(passView);
  lv_obj_set_size(passKb, 330, 240);
  lv_obj_align(passKb, LV_ALIGN_TOP_MID, 0, 130);
  lv_obj_set_style_text_font(passKb, &lv_font_montserrat_16, LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(passKb, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(passKb, 0, 0);
  lv_keyboard_set_textarea(passKb, passTa);
  lv_obj_add_event_cb(passKb, [](lv_event_t *) {
    netJoin(joinSsid, lv_textarea_get_text(passTa));
    lv_textarea_set_text(passTa, "");
    hide(passView);
    hide(scanView);
    uiToast(String("Joining ") + joinSsid);
  }, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(passKb, [](lv_event_t *) { hide(passView); }, LV_EVENT_CANCEL, nullptr);
}

static const char *const MODE_DESC[] = {"Full speed and\nsmoothest animation", "Slower animation, dimmer\nscreen, Wi-Fi naps", "Screen off while timing,\nWi-Fi off. Longest life"};

static void powerPaint() {
  for (int i = 0; i < 3; i++) {
    bool on = settings.powerMode == i;
    lv_obj_set_style_bg_opa(powerBtn[i], on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(powerBtn[i], C(settings.theme.accent), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(powerBtn[i], 0), on && luminance(settings.theme.accent) > 0.62f ? C(settings.theme.bg) : lv_color_white(), 0);
  }
  lv_label_set_text(powerDesc, MODE_DESC[settings.powerMode]);
  if (settings.autoSaver) lv_obj_add_state(powerAuto, LV_STATE_CHECKED);
  else lv_obj_remove_state(powerAuto, LV_STATE_CHECKED);
}

static void buildPowerView() {
  powerView = makeOverlay();
  swipeable(powerView);
  lv_obj_set_style_pad_row(powerView, 8, 0);
  heading(powerView, "Power mode");
  static const char *names[] = {"Normal", "Battery saver", "Ultra low power"};
  for (int i = 0; i < 3; i++) {
    powerBtn[i] = pillButton(powerView, names[i], false, [](lv_event_t *e) {
      settings.powerMode = (uint8_t)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target_obj(e));
      settingsSave();
      powerApply();
      powerPaint();
    }, 250);
    lv_obj_set_height(powerBtn[i], 44);
    lv_obj_set_user_data(powerBtn[i], (void *)(intptr_t)i);
  }
  powerDesc = infoLabel(powerView, "");
  lv_obj_t *row = qsRow(powerView, "Auto saver at 20%");
  powerAuto = qsSwitch(row);
  accentSw[accentSwN++] = powerAuto;
  lv_obj_add_event_cb(powerAuto, [](lv_event_t *) {
    settings.autoSaver = lv_obj_has_state(powerAuto, LV_STATE_CHECKED);
    settingsSave();
    powerApply();
  }, LV_EVENT_VALUE_CHANGED, nullptr);
  pillButton(powerView, "Back", true, [](lv_event_t *) { hide(powerView); }, 140);
}

static lv_obj_t *displayView, *soundView, *settingsView;

static void iconButton(lv_obj_t *parent, const char *symbol, const char *text, lv_obj_t **view) {
  lv_obj_t *b = lv_button_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, 104, 128);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(b, 10, 0);
  lv_obj_add_event_cb(b, [](lv_event_t *e) { reveal(*(lv_obj_t **)lv_event_get_user_data(e)); }, LV_EVENT_CLICKED, view);

  lv_obj_t *circle = lv_obj_create(b);
  lv_obj_remove_style_all(circle);
  lv_obj_remove_flag(circle, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(circle, 88, 88);
  lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(circle, LV_OPA_COVER, 0);
  if (accentN < MAX_ACCENT_BTNS) accentBtn[accentN++] = circle;
  lv_obj_t *icon = lv_label_create(circle);
  lv_obj_set_style_text_font(icon, &lv_font_montserrat_32, 0);
  lv_label_set_text(icon, symbol);
  lv_obj_center(icon);

  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &font_status, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_label_set_text(l, text);
}

static lv_obj_t *makePage(const char *title) {
  lv_obj_t *v = makeOverlay();
  swipeable(v);
  heading(v, title);
  return v;
}

static void backButton(lv_obj_t *page) {
  pillButton(page, "Back", true, [](lv_event_t *e) { hide(lv_obj_get_parent(lv_event_get_current_target_obj(e))); }, 140);
}

static void buildDisplayPage() {
  lv_obj_t *v = displayView = makePage("Display");
  qsRow(v, "Brightness");
  qsBright = qsSlider(v, 5, 255);
  lv_obj_add_event_cb(qsBright, [](lv_event_t *) {
    settings.brightness = lv_slider_get_value(qsBright);
    halSetBrightness(powerBrightness());
  }, LV_EVENT_VALUE_CHANGED, nullptr);

  lv_obj_t *row = qsRow(v, "Battery as %");
  qsBatPct = qsSwitch(row);
  lv_obj_add_event_cb(qsBatPct, [](lv_event_t *) {
    settings.batteryPercent = lv_obj_has_state(qsBatPct, LV_STATE_CHECKED);
    uiRefreshStatus();
  }, LV_EVENT_VALUE_CHANGED, nullptr);

  backButton(v);
}

static void buildSoundPage() {
  lv_obj_t *v = soundView = makePage("Sound");
  lv_obj_t *row = qsRow(v, "Alarm sound");
  qsSound = qsSwitch(row);
  lv_obj_add_event_cb(qsSound, [](lv_event_t *) { settings.sound = lv_obj_has_state(qsSound, LV_STATE_CHECKED); },
                      LV_EVENT_VALUE_CHANGED, nullptr);

  qsRow(v, "Volume");
  qsVol = qsSlider(v, 0, 100);
  lv_obj_add_event_cb(qsVol, [](lv_event_t *) { settings.volume = lv_slider_get_value(qsVol); }, LV_EVENT_VALUE_CHANGED, nullptr);

  lv_obj_add_event_cb(qsVol, [](lv_event_t *) { audioStartAlarm(1, settings.volume); }, LV_EVENT_RELEASED, nullptr);

  backButton(v);
}

static void buildSettingsPage() {
  lv_obj_t *v = settingsView = makePage("Settings");
  lv_obj_t *row = qsRow(v, "Child lock");
  qsLock = qsSwitch(row);
  lv_obj_add_event_cb(qsLock, [](lv_event_t *) {
    bool on = lv_obj_has_state(qsLock, LV_STATE_CHECKED);
    if (on && settings.pin.length() != 4) {
      lv_obj_remove_state(qsLock, LV_STATE_CHECKED);
      pinShow(PinMode::SetNew, [] { lv_obj_add_state(qsLock, LV_STATE_CHECKED); });
      return;
    }
    settings.childLock = on;
    if (on) adultUntil = millis() + ADULT_MS;
    updateRunControls();
  }, LV_EVENT_VALUE_CHANGED, nullptr);

  lv_obj_t *btns = buttonRow(v, 330);
  pillButton(btns, "Wi-Fi", false, netOpen, 110);
  pillButton(btns, "Power", false, [](lv_event_t *) {
    powerPaint();
    reveal(powerView);
  }, 110);
  backButton(v);
}

static void buildQuickSettings() {
  qs = lv_obj_create(lv_layer_top());
  overlays[overlayN++] = qs;
  lv_obj_remove_style_all(qs);
  lv_obj_set_size(qs, LCD_W, LCD_H);
  lv_obj_set_style_bg_opa(qs, LV_OPA_COVER, 0);
  lv_obj_add_flag(qs, (lv_obj_flag_t)(LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_flex_flow(qs, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(qs, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(qs, 10, 0);
  swipeable(qs);

  lv_obj_t *icons = buttonRow(qs, 360);
  lv_obj_set_height(icons, 128);
  iconButton(icons, LV_SYMBOL_EYE_OPEN, "Display", &displayView);
  iconButton(icons, LV_SYMBOL_VOLUME_MAX, "Sound", &soundView);
  iconButton(icons, LV_SYMBOL_SETTINGS, "Settings", &settingsView);
}

static lv_obj_t *sbBat;

static void buildStatusBar() {
  lv_obj_t *top = lv_layer_top();
  sbar = lv_obj_create(top);
  lv_obj_remove_style_all(sbar);
  lv_obj_set_size(sbar, 200, 54);
  lv_obj_align(sbar, LV_ALIGN_TOP_MID, 0, 14);
  lv_obj_set_flex_flow(sbar, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(sbar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(sbar, 0, 0);
  lv_obj_set_style_text_color(sbar, lv_color_white(), 0);
  lv_obj_add_flag(sbar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(sbar, sbarClicked, LV_EVENT_CLICKED, nullptr);
  swipeable(sbar);

  lv_obj_t *row = lv_obj_create(sbar);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_SIZE_CONTENT, 26);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, 8, 0);
  lv_obj_set_style_text_font(row, &font_status, 0);

  sbWifi = lv_label_create(row);
  lv_obj_set_style_text_font(sbWifi, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_opa(sbWifi, LV_OPA_70, 0);
  lv_label_set_text(sbWifi, LV_SYMBOL_WIFI);

  sbTime = lv_label_create(row);

  sbBat = lv_obj_create(row);
  lv_obj_remove_style_all(sbBat);
  lv_obj_remove_flag(sbBat, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(sbBat, 29, 14);
  sbBatBody = lv_obj_create(sbBat);
  lv_obj_remove_style_all(sbBatBody);
  lv_obj_set_size(sbBatBody, 26, 14);
  lv_obj_set_style_border_width(sbBatBody, 1, 0);
  lv_obj_set_style_border_color(sbBatBody, lv_color_white(), 0);
  lv_obj_set_style_border_opa(sbBatBody, LV_OPA_70, 0);
  lv_obj_set_style_radius(sbBatBody, 4, 0);
  sbBatFill = lv_obj_create(sbBatBody);
  lv_obj_remove_style_all(sbBatFill);
  lv_obj_set_style_bg_opa(sbBatFill, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(sbBatFill, lv_color_white(), 0);
  lv_obj_set_style_radius(sbBatFill, 2, 0);
  lv_obj_set_pos(sbBatFill, 2, 2);
  lv_obj_set_size(sbBatFill, 10, 10);
  lv_obj_t *nub = lv_obj_create(sbBat);
  lv_obj_remove_style_all(nub);
  lv_obj_set_style_bg_opa(nub, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(nub, lv_color_white(), 0);
  lv_obj_set_style_radius(nub, 1, 0);
  lv_obj_set_size(nub, 2, 6);
  lv_obj_set_pos(nub, 27, 4);
  sbCharge = lv_label_create(sbBat);
  lv_obj_set_style_text_font(sbCharge, &lv_font_montserrat_16, 0);
  lv_label_set_text(sbCharge, LV_SYMBOL_CHARGE);
  lv_obj_set_style_transform_scale(sbCharge, 160, 0);
  lv_obj_align(sbCharge, LV_ALIGN_CENTER, -1, -1);

  sbBatPct = lv_label_create(row);
  lv_obj_set_style_text_opa(sbBatPct, LV_OPA_80, 0);

  sbDate = lv_label_create(sbar);
  lv_obj_set_style_text_font(sbDate, &font_small, 0);
  lv_obj_set_style_text_opa(sbDate, LV_OPA_60, 0);
}

static void show(lv_obj_t *o, bool on) {
  if (on) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void uiRefreshStatus() {
  time_t now = time(nullptr);
  struct tm lt;
  localtime_r(&now, &lt);
  char buf[24];
  if (netTimeValid()) {
    if (settings.clock24h) {
      snprintf(buf, sizeof(buf), "%02d:%02d", lt.tm_hour, lt.tm_min);
    } else {
      int h = lt.tm_hour % 12;
      snprintf(buf, sizeof(buf), "%d:%02d %s", h ? h : 12, lt.tm_min, lt.tm_hour < 12 ? "am" : "pm");
    }
    if (strcmp(lv_label_get_text(sbTime), buf)) lv_label_set_text(sbTime, buf);
    static const char *wd[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char *mo[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    snprintf(buf, sizeof(buf), "%s %d %s", wd[lt.tm_wday], lt.tm_mday, mo[lt.tm_mon]);
    if (strcmp(lv_label_get_text(sbDate), buf)) lv_label_set_text(sbDate, buf);
  } else {
    lv_label_set_text(sbTime, "--:--");
    lv_label_set_text(sbDate, "");
  }
  show(sbWifi, netConnected());

  static Battery bat{-1, false, false};
  static bool lastStyle;
  if (millis() - lastBattery > 5000 || lastBattery == 0 || lastStyle != settings.batteryPercent) {
    lastBattery = millis() | 1;
    lastStyle = settings.batteryPercent;
    bat = halBattery();
    bool has = bat.percent >= 0;
    show(sbBat, has && !settings.batteryPercent);
    show(sbBatPct, has && settings.batteryPercent);
    if (has) {
      snprintf(buf, sizeof(buf), bat.charging ? "%d%% +" : "%d%%", bat.percent);
      lv_label_set_text(sbBatPct, buf);
      lv_obj_set_width(sbBatFill, max(1, 20 * bat.percent / 100));
      lv_obj_set_style_bg_color(sbBatFill, bat.percent <= 15 && !bat.charging ? lv_color_hex(0xFF453A) : lv_color_white(), 0);
    }
    show(sbCharge, bat.charging);
  }
}

static void buildToast() {
  toast = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(toast);
  lv_obj_set_style_bg_color(toast, lv_color_hex(0x202020), 0);
  lv_obj_set_style_bg_opa(toast, LV_OPA_90, 0);
  lv_obj_set_style_radius(toast, 18, 0);
  lv_obj_set_style_pad_hor(toast, 18, 0);
  lv_obj_set_style_pad_ver(toast, 10, 0);
  lv_obj_set_size(toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_align(toast, LV_ALIGN_TOP_MID, 0, 76);
  lv_obj_add_flag(toast, (lv_obj_flag_t)(LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_add_event_cb(toast, [](lv_event_t *) { lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN); }, LV_EVENT_CLICKED, nullptr);
  toastLbl = lv_label_create(toast);
  lv_obj_set_style_text_font(toastLbl, &font_small, 0);
  lv_obj_set_style_text_color(toastLbl, lv_color_white(), 0);
  lv_obj_set_style_text_align(toastLbl, LV_TEXT_ALIGN_CENTER, 0);
}

void uiToast(const String &text, uint32_t ms) {
  lv_label_set_text(toastLbl, text.c_str());
  lv_obj_remove_flag(toast, LV_OBJ_FLAG_HIDDEN);
  toastUntil = millis() + ms;
}

static void fmtPreset(uint16_t s, char *num, size_t n, const char **unit) {
  if (s < 60) {
    snprintf(num, n, "%u", s);
    *unit = "s";
  } else if (s % 60 == 0) {
    snprintf(num, n, "%u", s / 60);
    *unit = "m";
  } else {
    snprintf(num, n, "%u:%02u", s / 60, s % 60);
    *unit = "m";
  }
}

static const uint32_t MAX_SECS = 23 * 3600 + 59 * 60 + 59;

static uint32_t rollerSeconds() {
  uint32_t h = showHours ? lv_roller_get_selected(rollHr) : 0;
  return h * 3600 + lv_roller_get_selected(rollMin) * 60 + lv_roller_get_selected(rollSec);
}

static void layoutWheels() {
  const int y = 74;
  if (showHours) {
    lv_obj_remove_flag(rollHr, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(hrLbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(colon2Lbl, LV_OBJ_FLAG_HIDDEN);
    for (lv_obj_t *r : {rollHr, rollMin, rollSec}) lv_obj_set_width(r, 84);
    lv_obj_align(rollHr, LV_ALIGN_TOP_MID, -98, y);
    lv_obj_align(rollMin, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_align(rollSec, LV_ALIGN_TOP_MID, 98, y);
    lv_obj_align(colon2Lbl, LV_ALIGN_TOP_MID, -49, y + 52);
    lv_obj_align(colonLbl, LV_ALIGN_TOP_MID, 49, y + 52);
    lv_label_set_text(hrBtnLbl, "-hr");
  } else {
    lv_obj_add_flag(rollHr, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(hrLbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(colon2Lbl, LV_OBJ_FLAG_HIDDEN);
    lv_roller_set_selected(rollHr, 0, LV_ANIM_OFF);
    for (lv_obj_t *r : {rollMin, rollSec}) lv_obj_set_width(r, 110);
    lv_obj_align(rollMin, LV_ALIGN_TOP_MID, -68, y);
    lv_obj_align(rollSec, LV_ALIGN_TOP_MID, 68, y);
    lv_obj_align(colonLbl, LV_ALIGN_TOP_MID, 0, y + 52);
    lv_label_set_text(hrBtnLbl, "+hr");
  }
  lv_obj_update_layout(scrPick);
  lv_obj_align_to(hrLbl, rollHr, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
  lv_obj_align_to(minLbl, rollMin, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
  lv_obj_align_to(secLbl, rollSec, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
}

static void setRollers(uint32_t secs) {
  secs = min(secs, MAX_SECS);
  bool needHours = secs >= 3600;
  if (needHours && !showHours) {
    showHours = needHours;
    layoutWheels();
  }
  if (showHours) lv_roller_set_selected(rollHr, secs / 3600, LV_ANIM_OFF);
  lv_roller_set_selected(rollMin, secs / 60 % 60, LV_ANIM_OFF);
  lv_roller_set_selected(rollSec, secs % 60, LV_ANIM_OFF);
}

static void hoursToggled(lv_event_t *) {
  showHours = !showHours;
  layoutWheels();
  settings.lastSeconds = rollerSeconds();
}

static void rollerChanged(lv_event_t *) {
  settings.lastSeconds = rollerSeconds();
}

static void startClicked(lv_event_t *) {
  uint32_t s = rollerSeconds();
  if (s == 0) {
    lv_roller_set_selected(rollMin, 1, LV_ANIM_ON);
    return;
  }
  click();
  settingsSave();
  uiStartTimer(s);
}

static void presetClicked(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  click();
  uiStartTimer(settings.presets[i]);
}

static lv_obj_t *makeRoller(lv_obj_t *parent, const char *opts, int x) {
  lv_obj_t *r = lv_roller_create(parent);
  lv_roller_set_options(r, opts, LV_ROLLER_MODE_INFINITE);
  lv_obj_set_style_text_font(r, &font_roller, 0);
  lv_obj_set_style_text_line_space(r, 24, 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(r, 0, 0);
  lv_obj_set_style_text_color(r, lv_color_white(), 0);
  lv_obj_set_style_text_opa(r, LV_OPA_30, 0);
  lv_obj_set_style_text_align(r, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, LV_PART_SELECTED);
  lv_obj_set_style_text_color(r, lv_color_white(), LV_PART_SELECTED);
  lv_obj_set_style_text_opa(r, LV_OPA_COVER, LV_PART_SELECTED);
  lv_obj_set_style_text_font(r, &font_roller, LV_PART_SELECTED);
  lv_obj_set_style_anim_duration(r, 220, 0);
  lv_obj_set_width(r, 110);
  lv_obj_set_height(r, 176);
  lv_obj_align(r, LV_ALIGN_TOP_MID, x, 74);
  lv_obj_add_event_cb(r, rollerChanged, LV_EVENT_VALUE_CHANGED, nullptr);
  return r;
}

static lv_obj_t *makeFade(lv_obj_t *roller, bool top) {
  lv_obj_t *f = lv_obj_create(roller);
  lv_obj_remove_style_all(f);
  lv_obj_remove_flag(f, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(f, (lv_obj_flag_t)(LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_FLOATING));
  lv_obj_set_size(f, lv_pct(100), 56);
  lv_obj_align(f, top ? LV_ALIGN_TOP_MID : LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_grad_dir(f, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_main_opa(f, top ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_grad_opa(f, top ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  return f;
}

static lv_obj_t *smallLabel(lv_obj_t *parent, const char *txt) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, &font_small, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_obj_set_style_text_opa(l, LV_OPA_50, 0);
  lv_label_set_text(l, txt);
  return l;
}

static void buildPicker() {
  scrPick = lv_obj_create(nullptr);
  swipeable(scrPick);

  static String hrOpts, sixtyOpts;
  for (int i = 0; i < 24; i++) hrOpts += (i ? "\n" : "") + String(i < 10 ? "0" : "") + String(i);
  for (int i = 0; i < 60; i++) sixtyOpts += (i ? "\n" : "") + String(i < 10 ? "0" : "") + String(i);
  rollHr = makeRoller(scrPick, hrOpts.c_str(), -98);
  rollMin = makeRoller(scrPick, sixtyOpts.c_str(), -68);
  rollSec = makeRoller(scrPick, sixtyOpts.c_str(), 68);
  lv_obj_t *rolls[3] = {rollHr, rollMin, rollSec};
  for (int i = 0; i < 3; i++) {
    fades[i * 2] = makeFade(rolls[i], true);
    fades[i * 2 + 1] = makeFade(rolls[i], false);
  }
  for (lv_obj_t **c : {&colonLbl, &colon2Lbl}) {
    *c = lv_label_create(scrPick);
    lv_obj_set_style_text_font(*c, &font_roller, 0);
    lv_obj_set_style_text_color(*c, lv_color_white(), 0);
    lv_label_set_text(*c, ":");
  }

  hrLbl = smallLabel(scrPick, "hr");
  minLbl = smallLabel(scrPick, "min");
  secLbl = smallLabel(scrPick, "sec");

  hrBtn = lv_button_create(scrPick);
  lv_obj_remove_style_all(hrBtn);
  lv_obj_set_size(hrBtn, 50, 34);
  lv_obj_align(hrBtn, LV_ALIGN_TOP_MID, -186, 145);
  lv_obj_set_style_radius(hrBtn, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(hrBtn, LV_OPA_20, 0);
  lv_obj_set_style_bg_opa(hrBtn, LV_OPA_40, LV_STATE_PRESSED);
  lv_obj_set_style_border_width(hrBtn, 1, 0);
  lv_obj_set_style_border_opa(hrBtn, LV_OPA_40, 0);
  lv_obj_set_ext_click_area(hrBtn, 12);
  lv_obj_add_event_cb(hrBtn, hoursToggled, LV_EVENT_CLICKED, nullptr);
  hrBtnLbl = lv_label_create(hrBtn);
  lv_obj_set_style_text_font(hrBtnLbl, &font_small, 0);
  lv_obj_set_style_text_color(hrBtnLbl, lv_color_white(), 0);
  lv_obj_center(hrBtnLbl);

  lv_obj_t *row = lv_obj_create(scrPick);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, 340, 58);
  lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 284);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, 12, 0);
  for (int i = 0; i < 4; i++) {
    lv_obj_t *b = lv_button_create(row);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 72, 56);
    lv_obj_set_style_radius(b, 18, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_20, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_40, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_opa(b, LV_OPA_40, 0);
    lv_obj_set_style_transform_scale(b, 240, LV_STATE_PRESSED);
    lv_obj_set_style_transform_pivot_x(b, 36, 0);
    lv_obj_set_style_transform_pivot_y(b, 28, 0);
    lv_obj_add_event_cb(b, presetClicked, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 1, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &font_btn, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_t *u = lv_label_create(b);
    lv_obj_set_style_text_font(u, &font_small, 0);
    lv_obj_set_style_text_color(u, lv_color_white(), 0);
    lv_obj_set_style_text_opa(u, LV_OPA_60, 0);
    lv_obj_set_style_translate_y(u, 4, 0);
    presetBtn[i] = b;
    presetLbl[i] = l;
    presetUnit[i] = u;
  }

  startBtn = lv_button_create(scrPick);
  lv_obj_remove_style_all(startBtn);
  lv_obj_set_size(startBtn, 214, 64);
  lv_obj_align(startBtn, LV_ALIGN_TOP_MID, 0, 354);
  lv_obj_set_style_radius(startBtn, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(startBtn, LV_OPA_COVER, 0);
  lv_obj_set_style_transform_scale(startBtn, 240, LV_STATE_PRESSED);
  lv_obj_set_style_transform_pivot_x(startBtn, 107, 0);
  lv_obj_set_style_transform_pivot_y(startBtn, 32, 0);
  lv_obj_add_event_cb(startBtn, startClicked, LV_EVENT_CLICKED, nullptr);
  startLbl = lv_label_create(startBtn);
  lv_obj_set_style_text_font(startLbl, &font_start, 0);
  lv_label_set_text(startLbl, "Start");
  lv_obj_center(startLbl);

  layoutWheels();
  setRollers(settings.lastSeconds);
}

void uiApplyPresets() {
  for (int i = 0; i < 4; i++) {
    char num[8];
    const char *unit;
    fmtPreset(settings.presets[i], num, sizeof(num), &unit);
    lv_label_set_text(presetLbl[i], num);
    lv_label_set_text(presetUnit[i], unit);
  }
}

static void pauseClicked(lv_event_t *) { uiPauseToggle(); }
static void stopClicked(lv_event_t *) { uiStop(); }
static void runScreenClicked(lv_event_t *) {
  if (state == TimerState::Done) uiStop();
}

static lv_obj_t *roundButton(lv_obj_t *parent, int x) {
  lv_obj_t *b = lv_button_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, 70, 70);
  lv_obj_align(b, LV_ALIGN_CENTER, x, 136);
  lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(b, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_10, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_30, LV_STATE_PRESSED);
  lv_obj_set_style_border_color(b, lv_color_white(), 0);
  lv_obj_set_style_border_width(b, 2, 0);
  lv_obj_set_style_border_opa(b, LV_OPA_70, 0);
  lv_obj_set_ext_click_area(b, 12);
  return b;
}

static lv_obj_t *bar(lv_obj_t *parent, int x) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, 3, 22);
  lv_obj_set_style_radius(o, 2, 0);
  lv_obj_set_style_bg_color(o, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_align(o, LV_ALIGN_CENTER, x, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}

static void buildRun() {
  scrRun = lv_obj_create(nullptr);
  swipeable(scrRun);
  lv_obj_add_flag(scrRun, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(scrRun, runScreenClicked, LV_EVENT_CLICKED, nullptr);
  liquidCreate(scrRun);
  alertWash = lv_obj_create(scrRun);
  lv_obj_remove_style_all(alertWash);
  lv_obj_set_size(alertWash, LCD_W, LCD_H);
  lv_obj_set_style_bg_color(alertWash, lv_color_hex(0xFF2A2A), 0);
  lv_obj_set_style_bg_opa(alertWash, LV_OPA_COVER, 0);
  lv_obj_set_style_opa(alertWash, LV_OPA_TRANSP, 0);
  lv_obj_remove_flag(alertWash, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(alertWash, LV_OBJ_FLAG_HIDDEN);

  digitBox = lv_obj_create(scrRun);
  lv_obj_remove_style_all(digitBox);
  lv_obj_remove_flag(digitBox, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(digitBox, 400, 150);
  lv_obj_align(digitBox, LV_ALIGN_CENTER, 0, -18);
  for (int i = 0; i < 8; i++) {
    lv_obj_t *l = lv_label_create(digitBox);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    digit[i] = l;
  }
  digitMode = -1;
  setDigits(0);

  subLbl = lv_label_create(scrRun);
  lv_obj_set_style_text_font(subLbl, &font_status, 0);
  lv_obj_set_style_text_color(subLbl, lv_color_white(), 0);
  lv_obj_set_style_text_opa(subLbl, LV_OPA_70, 0);
  lv_obj_align(subLbl, LV_ALIGN_CENTER, 0, 62);

  pauseBtn = roundButton(scrRun, -52);
  lv_obj_add_event_cb(pauseBtn, pauseClicked, LV_EVENT_CLICKED, nullptr);
  iconPause = lv_obj_create(pauseBtn);
  lv_obj_remove_style_all(iconPause);
  lv_obj_set_size(iconPause, 30, 30);
  lv_obj_center(iconPause);
  lv_obj_remove_flag(iconPause, LV_OBJ_FLAG_CLICKABLE);
  bar(iconPause, -6);
  bar(iconPause, 6);
  static lv_point_precise_t tri[] = {{2, 1}, {20, 12}, {2, 23}, {2, 1}};
  iconPlay = lv_line_create(pauseBtn);
  lv_line_set_points(iconPlay, tri, 4);
  lv_obj_set_style_line_width(iconPlay, 3, 0);
  lv_obj_set_style_line_rounded(iconPlay, true, 0);
  lv_obj_set_style_line_color(iconPlay, lv_color_white(), 0);
  lv_obj_align(iconPlay, LV_ALIGN_CENTER, 3, 0);
  lv_obj_add_flag(iconPlay, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(iconPlay, LV_OBJ_FLAG_CLICKABLE);

  stopBtn = roundButton(scrRun, 52);
  lv_obj_add_event_cb(stopBtn, stopClicked, LV_EVENT_CLICKED, nullptr);
  iconStop = lv_obj_create(stopBtn);
  lv_obj_remove_style_all(iconStop);
  lv_obj_set_size(iconStop, 22, 22);
  lv_obj_set_style_radius(iconStop, 4, 0);
  lv_obj_set_style_border_width(iconStop, 3, 0);
  lv_obj_set_style_border_color(iconStop, lv_color_white(), 0);
  lv_obj_center(iconStop);
  lv_obj_remove_flag(iconStop, LV_OBJ_FLAG_CLICKABLE);
  buildLockButton();
}

static void buildLockButton() {
  lockBtn = roundButton(scrRun, 0);
  lv_obj_add_flag(lockBtn, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *shackle = lv_obj_create(lockBtn);
  lv_obj_remove_style_all(shackle);
  lv_obj_set_size(shackle, 14, 16);
  lv_obj_set_style_radius(shackle, 7, 0);
  lv_obj_set_style_border_width(shackle, 2, 0);
  lv_obj_set_style_border_color(shackle, lv_color_white(), 0);
  lv_obj_align(shackle, LV_ALIGN_CENTER, 0, -8);
  lv_obj_t *body = lv_obj_create(lockBtn);
  lv_obj_remove_style_all(body);
  lv_obj_set_size(body, 24, 18);
  lv_obj_set_style_radius(body, 4, 0);
  lv_obj_set_style_bg_color(body, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(body, LV_OPA_40, 0);
  lv_obj_set_style_border_width(body, 2, 0);
  lv_obj_set_style_border_color(body, lv_color_white(), 0);
  lv_obj_align(body, LV_ALIGN_CENTER, 0, 5);
  for (lv_obj_t *o : {shackle, body}) lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(lockBtn, [](lv_event_t *) { uiToast("Hold to unlock", 1500); }, LV_EVENT_SHORT_CLICKED, nullptr);
  lv_obj_add_event_cb(lockBtn, [](lv_event_t *) { pinShow(PinMode::Verify, nullptr); }, LV_EVENT_LONG_PRESSED, nullptr);
}

static void updateRunControls() {
  if (!lockBtn) return;
  bool locked = runLocked();
  bool done = state == TimerState::Done;
  if (locked) {
    lv_obj_add_flag(pauseBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(stopBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(lockBtn, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(lockBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(stopBtn, LV_OBJ_FLAG_HIDDEN);
    if (done) lv_obj_add_flag(pauseBtn, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(pauseBtn, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(stopBtn, LV_ALIGN_CENTER, done ? 0 : 52, 136);
  }
}

void uiApplyLock() { updateRunControls(); }

static void setDigits(uint32_t secs) {
  uint32_t h = secs / 3600, m = secs / 60 % 60, s = secs % 60;
  int mode = h == 0 ? 0 : h < 10 ? 1 : 2;
  char d[9];
  if (mode == 0) snprintf(d, sizeof(d), "%02lu:%02lu", (unsigned long)m, (unsigned long)s);
  else snprintf(d, sizeof(d), "%lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)s);
  int n = strlen(d);
  if (mode != digitMode) {
    digitMode = mode;
    bool big = mode == 0;
    int dw = big ? 76 : 52, cw = big ? 36 : 24, colonY = big ? -8 : -5;
    int total = 0;
    for (int i = 0; i < n; i++) total += d[i] == ':' ? cw : dw;
    int x = (400 - total) / 2;
    for (int i = 0; i < 8; i++) {
      lv_obj_t *l = digit[i];
      if (i >= n) {
        lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
        continue;
      }
      lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
      int w = d[i] == ':' ? cw : dw;
      lv_obj_set_style_text_font(l, big ? &font_time : &font_time_sm, 0);
      lv_obj_set_width(l, w);
      lv_obj_align(l, LV_ALIGN_LEFT_MID, x, d[i] == ':' ? colonY : 0);
      x += w;
    }
  }
  for (int i = 0; i < n; i++) {
    char t[2] = {d[i], 0};
    lv_label_set_text(digit[i], t);
  }
}

static void setEndsLabel() {
  if (state == TimerState::Paused) {
    lv_label_set_text(subLbl, "Paused");
    return;
  }
  if (!netTimeValid()) {
    lv_label_set_text(subLbl, "");
    return;
  }
  time_t end = time(nullptr) + (remainMs + 999) / 1000;
  struct tm lt;
  localtime_r(&end, &lt);
  char b[24];
  if (settings.clock24h) snprintf(b, sizeof(b), "ends %02d:%02d", lt.tm_hour, lt.tm_min);
  else {
    int h = lt.tm_hour % 12;
    snprintf(b, sizeof(b), "ends %d:%02d %s", h ? h : 12, lt.tm_min, lt.tm_hour < 12 ? "am" : "pm");
  }
  lv_label_set_text(subLbl, b);
}

static void setPauseIcon(bool paused) {
  if (paused) {
    lv_obj_add_flag(iconPause, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(iconPlay, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_remove_flag(iconPause, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(iconPlay, LV_OBJ_FLAG_HIDDEN);
  }
}

void uiStartTimer(uint32_t seconds) {
  if (seconds == 0) return;
  seconds = min(seconds, MAX_SECS);
  if (settings.lastSeconds != seconds) {
    settings.lastSeconds = seconds;
    settingsSave();
  }
  audioStopAlarm();
  stopFlash();
  totalMs = remainMs = seconds * 1000;
  endAt = millis() + totalMs;
  state = TimerState::Running;
  lastShownSec = UINT32_MAX;
  liquidReset();
  setPauseIcon(false);
  unlockedRun = false;
  updateRunControls();
  setDigits(seconds);
  setEndsLabel();
  lv_screen_load_anim(scrRun, LV_SCR_LOAD_ANIM_FADE_IN, 250, 0, false);
  lastFrame = millis();
}

void uiPauseToggle() {
  if (state == TimerState::Running) {
    remainMs = endAt > millis() ? endAt - millis() : 0;
    state = TimerState::Paused;
    setPauseIcon(true);
  } else if (state == TimerState::Paused) {
    endAt = millis() + remainMs;
    state = TimerState::Running;
    setPauseIcon(false);
  } else {
    return;
  }
  click();
  setEndsLabel();
}

void uiStop() {
  if (state == TimerState::Idle) return;
  audioStopAlarm();
  stopFlash();
  state = TimerState::Idle;
  setRollers(settings.lastSeconds);
  lv_screen_load_anim(scrPick, LV_SCR_LOAD_ANIM_FADE_IN, 250, 0, false);
}

static void finish() {
  halScreen(true);
  uiActivity();
  state = TimerState::Done;
  remainMs = 0;
  setDigits(0);
  lv_label_set_text(subLbl, "Time's up");
  updateRunControls();
  if (settings.sound) audioStartAlarm(settings.alarmSecs, settings.volume);
  flashStart = millis();
  flashUntil = flashStart + settings.alarmSecs * 1000UL;
  lv_obj_set_style_opa(alertWash, LV_OPA_TRANSP, 0);
  lv_obj_remove_flag(alertWash, LV_OBJ_FLAG_HIDDEN);
}

TimerState uiTimerState() { return state; }
uint32_t uiRemaining() {
  if (state == TimerState::Running) return ((endAt > millis() ? endAt - millis() : 0) + 999) / 1000;
  return (remainMs + 999) / 1000;
}
uint32_t uiTotal() { return totalMs / 1000; }

void uiApplyScene() { liquidSetScene(settings.floater, settings.swimmer); }

void uiApplyTheme() {
  const Theme &t = settings.theme;
  lv_obj_set_style_bg_color(scrPick, C(t.bg), 0);
  lv_obj_set_style_bg_color(scrRun, C(t.bg), 0);
  for (auto f : fades) {
    lv_obj_set_style_bg_color(f, C(t.bg), 0);
    lv_obj_set_style_bg_grad_color(f, C(t.bg), 0);
  }
  for (int i = 0; i < 4; i++) {
    lv_obj_set_style_bg_color(presetBtn[i], C(t.accent), 0);
    lv_obj_set_style_border_color(presetBtn[i], C(t.accent), 0);
  }
  lv_obj_set_style_bg_color(hrBtn, C(t.accent), 0);
  lv_obj_set_style_border_color(hrBtn, C(t.accent), 0);
  lv_obj_set_style_bg_color(startBtn, C(t.accent), 0);
  lv_obj_set_style_bg_color(startBtn, C(t.accent), LV_STATE_PRESSED);
  lv_obj_set_style_text_color(startLbl, luminance(t.accent) > 0.62f ? C(t.bg) : lv_color_white(), 0);
  lv_obj_set_style_text_color(sbCharge, C(t.bg), 0);
  liquidSetColors(t.bg, powerColour(t.liquid));
  for (int i = 0; i < overlayN; i++) lv_obj_set_style_bg_color(overlays[i], C(t.bg), 0);
  lv_obj_set_style_bg_color(pinView, C(t.bg), 0);
  for (int i = 0; i < accentN; i++) {
    lv_obj_set_style_bg_color(accentBtn[i], C(t.accent), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(accentBtn[i], 0), luminance(t.accent) > 0.62f ? C(t.bg) : lv_color_white(), 0);
  }
  lv_obj_set_style_bg_color(passKb, lv_color_hex(0x30343C), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(passKb, C(t.accent), LV_PART_ITEMS | LV_STATE_CHECKED);
  for (lv_obj_t *o : {qsVol, qsBright}) {
    lv_obj_set_style_bg_color(o, C(t.accent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(o, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_color(o, lv_color_hex(0x30343C), LV_PART_MAIN);
  }
  for (lv_obj_t *o : {qsSound, qsBatPct, qsLock}) lv_obj_set_style_bg_color(o, C(t.accent), LV_PART_INDICATOR | LV_STATE_CHECKED);
  for (int i = 0; i < accentSwN; i++) lv_obj_set_style_bg_color(accentSw[i], C(t.accent), LV_PART_INDICATOR | LV_STATE_CHECKED);
}

void uiInit() {
  lv_theme_t *th = lv_theme_default_init(lv_display_get_default(), lv_color_hex(0x3FA9FF), lv_color_hex(0x3FA9FF), true, &font_status);
  lv_display_set_theme(lv_display_get_default(), th);
  buildPicker();
  buildRun();
  buildQuickSettings();
  buildDisplayPage();
  buildSoundPage();
  buildSettingsPage();
  buildNetworkView();
  buildPowerView();
  buildPinPad();
  buildStatusBar();
  buildToast();
  uiApplyPresets();
  uiApplyTheme();
  uiApplyScene();
  uiRefreshStatus();
  lv_screen_load(scrPick);
}

static void handleButtons() {
  HalButton b = halPollButtons();
  if (b == HalButton::None) return;
  lv_display_trigger_activity(nullptr);
  if (b == HalButton::Wake) {
    halScreen(true);
    return;
  }
  if (b == HalButton::PwrShort) {
    halScreen(!halScreenOn());
    return;
  }
  if (!halScreenOn()) {
    halScreen(true);
    return;
  }
  if (runLocked()) return;
  if (b == HalButton::BootShort) {
    switch (state) {
      case TimerState::Idle: {
        uint32_t s = rollerSeconds();
        if (s) {
          settingsSave();
          uiStartTimer(s);
        }
        break;
      }
      case TimerState::Running:
      case TimerState::Paused: uiPauseToggle(); break;
      case TimerState::Done: uiStop(); break;
    }
  } else if (b == HalButton::BootLong) {
    uiStop();
  }
}

static uint32_t screenOffAt, lastNetView;

void uiActivity() { lv_display_trigger_activity(nullptr); }

static void managePower(uint32_t now) {
  bool timerActive = state == TimerState::Running || state == TimerState::Paused;
  if (flashUntil || audioAlarmPlaying()) uiActivity();
  uint32_t idle = lv_display_get_inactive_time(nullptr);
  powerTick(halScreenOn(), halScreenOn() && state != TimerState::Idle, idle);

  if (!halScreenOn()) {
    if (!screenOffAt) screenOffAt = now;
    uint16_t sleepS = powerSleepSecs();
    if (!timerActive && sleepS && now - screenOffAt >= sleepS * 1000UL) {
      otaConfirm();
      settingsSave();
      halDeepSleep();
    }
    return;
  }
  screenOffAt = 0;

  uint16_t dimS = powerDimSecs(), offS = powerOffSecs(), runOff = powerProfile().runOffSecs;
  halDim(dimS && idle >= dimS * 1000UL);
  bool idleOff = !timerActive && offS && idle >= max<uint32_t>(offS, dimS) * 1000UL;
  bool runningOff = state == TimerState::Running && runOff && idle >= runOff * 1000UL;
  if (idleOff || runningOff) {
    halScreen(false);
    screenOffAt = now;
  }
}

uint32_t uiNextEventMs() {
  if (state != TimerState::Running) return UINT32_MAX;
  uint32_t now = millis();
  return endAt > now ? endAt - now : 0;
}

void uiTick() {
  uint32_t now = millis();
  handleButtons();
  managePower(now);
  if (halScreenOn() && now - lastStatus >= 3000) {
    lastStatus = now;
    uiRefreshStatus();
  }
  if (halScreenOn() && !lv_obj_has_flag(netView, LV_OBJ_FLAG_HIDDEN) && now - lastNetView >= 1000) {
    lastNetView = now;
    lv_label_set_text(netInfo, netInfoText().c_str());
  }
  if (scanning) {
    int n = netScanPoll(scanItems, 12);
    if (n >= 0) {
      scanning = false;
      scanFill(n);
    }
  }
  if (toastUntil && (int32_t)(now - toastUntil) > 0) {
    toastUntil = 0;
    lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
  }
  if (state == TimerState::Idle) return;

  if (flashUntil) {
    if ((int32_t)(now - flashUntil) > 0) {
      stopFlash();
    } else {
      float ph = sinf(PI * (float)((now - flashStart) % PULSE_MS) / PULSE_MS);
      lv_obj_set_style_opa(alertWash, (lv_opa_t)(PULSE_MAX * ph * ph), 0);
    }
  }

  if (state == TimerState::Running) {
    remainMs = endAt > now ? endAt - now : 0;
    uint32_t sec = (remainMs + 999) / 1000;
    if (sec != lastShownSec) {
      lastShownSec = sec;
      setDigits(sec);
      if (sec % 10 == 0) setEndsLabel();
    }
    if (remainMs == 0) finish();
  }
  if (!halScreenOn() || overlayOpen()) {
    lastFrame = now;
    return;
  }
  bool alerting = flashUntil || audioAlarmPlaying();
  bool calm = state == TimerState::Paused || (state == TimerState::Done && !alerting);
  uint32_t frameMs = powerProfile().frameMs;
  if (state == TimerState::Paused) frameMs *= 2;
  else if (calm) frameMs = max<uint32_t>(frameMs * 3, 100);
  if (now - lastFrame >= frameMs) {
    float dt = (now - lastFrame) / 1000.0f;
    lastFrame = now;
    float level = state == TimerState::Done ? 1.0f : 1.0f - (float)remainMs / totalMs;
    liquidStep(level, dt, calm);
  }
}
