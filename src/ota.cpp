#include "ota.h"
#include "ui.h"
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <lvgl.h>

// Keeps a freshly installed image on probation until otaConfirm(), so one that crashes is rolled back.
extern "C" bool verifyRollbackLater() { return true; }

static const char *CODE_HEADER = "X-Update-Code";
static WebServer *web;
static String code;
static int status;  // 0 no file, 100 receiving, 200 installed, 4xx/5xx failed
static String error;

const String &otaCode() { return code; }

void otaConfirm() {
  static bool confirmed;
  if (confirmed) return;
  confirmed = true;
  esp_ota_mark_app_valid_cancel_rollback();
}

static void loadCode() {
  static const char ALPHABET[] = "abcdefghjkmnpqrstuvwxyz23456789";
  Preferences prefs;
  prefs.begin("ltimer", false);
  code = prefs.getString("otacode", "");
  if (code.length() != 8) {
    code = "";
    for (int i = 0; i < 8; i++) code += ALPHABET[esp_random() % (sizeof(ALPHABET) - 1)];
    prefs.putString("otacode", code);
  }
  prefs.end();
}

static void fail(int httpStatus, const char *why) {
  status = httpStatus;
  error = why;
  Update.abort();
  Serial.printf("Update failed: %s\n", why);
  uiToast("Update failed");
}

static void onUpload() {
  // A non-multipart POST also lands here, with no upload object to read.
  if (!web->header("Content-Type").startsWith("multipart/")) return;
  HTTPUpload &up = web->upload();
  if (up.status == UPLOAD_FILE_START) {
    status = 100;
    if (web->header(CODE_HEADER) != code) return fail(403, "wrong update code");
    TimerState t = uiTimerState();
    if (t == TimerState::Running || t == TimerState::Paused) return fail(409, "stop the timer first");
    Serial.println("Update started");
    uiActivity();
    uiToast("Updating...", 120000);
    lv_refr_now(nullptr);
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) fail(500, Update.errorString());
  } else if (status != 100) {
    return;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) fail(500, Update.errorString());
  } else if (up.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) return fail(400, Update.errorString());
    status = 200;
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    fail(400, "upload interrupted");
  }
}

static void onDone() {
  int result = status;
  status = 0;
  if (result != 200) {
    web->send(result >= 400 ? result : 400, "text/plain", result >= 400 ? error : String("no complete firmware file"));
    return;
  }
  Serial.println("Update installed, restarting");
  web->send(200, "text/plain", "Updated. Restarting.");
  delay(500);
  ESP.restart();
}

void otaInit(WebServer &server) {
  web = &server;
  loadCode();
  static const char *headers[] = {CODE_HEADER, "Content-Type"};
  server.collectHeaders(headers, 2);
  server.on("/api/update", HTTP_POST, onDone, onUpload);
}
