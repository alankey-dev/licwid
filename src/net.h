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
