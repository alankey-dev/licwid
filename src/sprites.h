#pragma once
#include <stdint.h>

// Pre-rendered, anti-aliased scene objects drawn into the liquid. Sprites are built
// from simple shapes on demand (only the selected ones are kept in memory).
struct Sprite {
  int w = 0, h = 0;
  float ax = 0, ay = 0;     // anchor: waterline for floaters, centre for swimmers
  bool facesRight = false;  // default heading of the artwork
  uint16_t *rgb = nullptr;  // RGB565
  uint8_t *a = nullptr;     // coverage 0..255
};

extern const char *const FLOATER_NAMES[];
extern const int FLOATER_COUNT;  // includes "None" at index 0
extern const char *const SWIMMER_NAMES[];
extern const int SWIMMER_COUNT;

bool spriteBuild(Sprite &s, bool swimmer, int id);
void spriteFree(Sprite &s);
