#pragma once
#include <WebServer.h>

void otaInit(WebServer &server);
void otaConfirm();
const String &otaCode();
