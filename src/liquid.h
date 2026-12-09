#pragma once
#include <lvgl.h>

lv_obj_t *liquidCreate(lv_obj_t *parent);
void liquidSetColors(uint32_t bg, uint32_t liquid);
void liquidReset();

void liquidStep(float level, float dtSec, bool calm);
void liquidSetScene(uint8_t floaterId, uint8_t swimmerId);
void liquidSetBubbles(uint8_t maxBubbles);
