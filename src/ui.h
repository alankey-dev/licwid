#pragma once
#include <Arduino.h>

enum class TimerState { Idle, Running, Paused, Done };

void uiInit();
void uiTick();
void uiActivity();

void uiApplyTheme();
void uiApplyPresets();
void uiApplyLock();
void uiApplyScene();
uint32_t uiNextEventMs();
void uiRefreshStatus();
void uiToast(const String &text, uint32_t ms = 5000);

void uiStartTimer(uint32_t seconds);
void uiPauseToggle();
void uiStop();

TimerState uiTimerState();
uint32_t uiRemaining();
uint32_t uiTotal();
