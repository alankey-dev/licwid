// Host preview: g++ -std=c++17 -O1 -Isrc tools/sprite_sheet.cpp src/sprites.cpp -o sheet && ./sheet > sheet.ppm
#include "sprites.h"
#include <stdio.h>
#include <vector>
int main() {
  const int CW = 150, CH = 110, COLS = 5, ROWS = 3;
  std::vector<unsigned char> img(CW * COLS * CH * ROWS * 3);
  for (size_t i = 0; i < img.size(); i += 3) { img[i] = 20; img[i + 1] = 60; img[i + 2] = 110; }
  int idx = 0;
  for (int sw = 0; sw < 2; sw++)
    for (int id = 1; id < (sw ? SWIMMER_COUNT : FLOATER_COUNT); id++, idx++) {
      Sprite s;
      if (!spriteBuild(s, sw, id)) continue;
      int ox = (idx % COLS) * CW + 8, oy = (idx / COLS) * CH + 8;
      for (int y = 0; y < s.h; y++)
        for (int x = 0; x < s.w; x++) {
          int i = y * s.w + x; float a = s.a[i] / 255.0f; uint16_t c = s.rgb[i];
          unsigned char r = (c >> 8) & 0xF8, g = (c >> 3) & 0xFC, b = (c << 3) & 0xF8;
          size_t o = ((oy + y) * CW * COLS + ox + x) * 3;
          img[o] = img[o] * (1 - a) + r * a; img[o + 1] = img[o + 1] * (1 - a) + g * a; img[o + 2] = img[o + 2] * (1 - a) + b * a;
          if (!sw && y == (int)s.ay) { img[(oy + y) * CW * COLS * 3 + (ox + x) * 3] |= 0; }
        }
      spriteFree(s);
    }
  printf("P6\n%d %d\n255\n", CW * COLS, CH * ROWS);
  fwrite(img.data(), 1, img.size(), stdout);
}
