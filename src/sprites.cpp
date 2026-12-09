#include "sprites.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef ARDUINO
#include <esp_heap_caps.h>
static void *bigAlloc(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
  return p ? p : malloc(n);
}
#else
static void *bigAlloc(size_t n) { return malloc(n); }
#endif

const char *const FLOATER_NAMES[] = {"None", "Rubber duck", "Rubber dinghy", "Pirate ship", "Message in a bottle",
                                     "Row boat", "Sailing yacht", "Surfboard", "Big ship", "Flamingo ring"};
const int FLOATER_COUNT = 10;
const char *const SWIMMER_NAMES[] = {"None", "Fish", "Shark", "Submarine", "Jellyfish"};
const int SWIMMER_COUNT = 5;

namespace {
constexpr int SS = 3;

struct Px { float r, g, b, a; };

struct Painter {
  int w, h, W, H;
  Px *c;
  float clx0, cly0, clx1, cly1;

  Painter(int w_, int h_) : w(w_), h(h_), W(w_ * SS), H(h_ * SS) {
    c = (Px *)bigAlloc(sizeof(Px) * W * H);
    if (c) memset(c, 0, sizeof(Px) * W * H);
    noClip();
  }
  ~Painter() { free(c); }
  void noClip() { clx0 = cly0 = -1e9f; clx1 = cly1 = 1e9f; }
  void clip(float x0, float y0, float x1, float y1) { clx0 = x0; cly0 = y0; clx1 = x1; cly1 = y1; }

  template <class F>
  void fill(float x0, float y0, float x1, float y1, uint32_t col, int alpha, bool erase, F inside) {
    if (!c) return;
    x0 = fmaxf(x0, clx0); y0 = fmaxf(y0, cly0); x1 = fminf(x1, clx1); y1 = fminf(y1, cly1);
    int ix0 = fmaxf(0, floorf(x0 * SS)), iy0 = fmaxf(0, floorf(y0 * SS));
    int ix1 = fminf(W - 1, ceilf(x1 * SS)), iy1 = fminf(H - 1, ceilf(y1 * SS));
    float r = (col >> 16) & 255, g = (col >> 8) & 255, b = col & 255, sa = alpha / 255.0f;
    for (int y = iy0; y <= iy1; y++)
      for (int x = ix0; x <= ix1; x++) {
        float px = (x + 0.5f) / SS, py = (y + 0.5f) / SS;
        if (px < clx0 || px > clx1 || py < cly0 || py > cly1 || !inside(px, py)) continue;
        Px &d = c[y * W + x];
        if (erase) { d.a = 0; continue; }
        float oa = sa + d.a * (1 - sa);
        if (oa <= 0) continue;
        d.r = (r * sa + d.r * d.a * (1 - sa)) / oa;
        d.g = (g * sa + d.g * d.a * (1 - sa)) / oa;
        d.b = (b * sa + d.b * d.a * (1 - sa)) / oa;
        d.a = oa;
      }
  }

  void rect(float x0, float y0, float x1, float y1, uint32_t col, int a = 255) {
    fill(x0, y0, x1, y1, col, a, false, [&](float, float) { return true; });
  }
  void rrect(float x0, float y0, float x1, float y1, float r, uint32_t col, int a = 255, bool erase = false) {
    fill(x0, y0, x1, y1, col, a, erase, [&](float x, float y) {
      float qx = fmaxf(x0 + r - x, x - (x1 - r)), qy = fmaxf(y0 + r - y, y - (y1 - r));
      if (qx <= 0 || qy <= 0) return true;
      return qx * qx + qy * qy <= r * r;
    });
  }
  void ellipse(float cx, float cy, float rx, float ry, uint32_t col, int a = 255, bool erase = false) {
    fill(cx - rx, cy - ry, cx + rx, cy + ry, col, a, erase, [&](float x, float y) {
      float dx = (x - cx) / rx, dy = (y - cy) / ry;
      return dx * dx + dy * dy <= 1;
    });
  }
  void circle(float cx, float cy, float r, uint32_t col, int a = 255) { ellipse(cx, cy, r, r, col, a); }
  void poly(const float *p, int n, uint32_t col, int a = 255) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < n; i++) {
      x0 = fminf(x0, p[2 * i]); x1 = fmaxf(x1, p[2 * i]);
      y0 = fminf(y0, p[2 * i + 1]); y1 = fmaxf(y1, p[2 * i + 1]);
    }
    fill(x0, y0, x1, y1, col, a, false, [&](float x, float y) {
      bool in = false;
      for (int i = 0, j = n - 1; i < n; j = i++) {
        float xi = p[2 * i], yi = p[2 * i + 1], xj = p[2 * j], yj = p[2 * j + 1];
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
      }
      return in;
    });
  }
  void line(float ax, float ay, float bx, float by, float t, uint32_t col, int a = 255) {
    float hr = t * 0.5f;
    fill(fminf(ax, bx) - hr, fminf(ay, by) - hr, fmaxf(ax, bx) + hr, fmaxf(ay, by) + hr, col, a, false,
         [&](float x, float y) {
           float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
           float u = l2 > 0 ? fmaxf(0, fminf(1, ((x - ax) * dx + (y - ay) * dy) / l2)) : 0;
           float ex = ax + u * dx - x, ey = ay + u * dy - y;
           return ex * ex + ey * ey <= hr * hr;
         });
  }
  void path(const float *p, int n, float t, uint32_t col, int a = 255) {
    for (int i = 0; i + 1 < n; i++) line(p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3], t, col, a);
    for (int i = 0; i < n; i++) circle(p[2 * i], p[2 * i + 1], t * 0.5f, col, a);
  }

  void resolve(Sprite &s) {
    s.w = w; s.h = h;
    s.rgb = (uint16_t *)bigAlloc(w * h * 2);
    s.a = (uint8_t *)bigAlloc(w * h);
    if (!s.rgb || !s.a || !c) { spriteFree(s); return; }
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        float A = 0, R = 0, G = 0, B = 0;
        for (int sy = 0; sy < SS; sy++)
          for (int sx = 0; sx < SS; sx++) {
            const Px &p = c[(y * SS + sy) * W + x * SS + sx];
            A += p.a; R += p.r * p.a; G += p.g * p.a; B += p.b * p.a;
          }
        int i = y * w + x;
        if (A <= 0) { s.a[i] = 0; s.rgb[i] = 0; continue; }
        s.a[i] = (uint8_t)(A / (SS * SS) * 255 + 0.5f);
        uint8_t r = R / A, g = G / A, b = B / A;
        s.rgb[i] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
      }
  }
};

#define PTS(...) (const float[]){__VA_ARGS__}

void duck(Painter &p) {
  p.poly(PTS(50, 28, 62, 19, 56, 38), 3, 0xF2BE16);
  p.ellipse(30, 36, 25, 14, 0xF7C81E);
  p.ellipse(33, 36, 12, 7, 0xE3A80E);
  p.ellipse(24, 29, 6, 2, 0xFFEB8A);
  p.circle(19, 19, 12, 0xF7C81E);
  p.ellipse(13, 13, 5, 2.5f, 0xFFEB8A, 200);
  p.poly(PTS(8, 17, 0, 20, 8, 24), 3, 0xFF7F1A);
  p.circle(16, 15, 1.9f, 0x1B1B1B);
}

void dinghy(Painter &p) {
  p.rrect(6, 16, 74, 36, 9, 0xE8621A);
  p.rrect(6, 28, 74, 36, 4, 0xB84A10);
  p.circle(10, 15, 9, 0xF0702A);
  p.circle(70, 15, 9, 0xF0702A);
  p.rrect(18, 12, 62, 19, 3, 0x5A5F68);
  p.ellipse(8, 11, 3, 2, 0xFFB27A, 200);
  p.ellipse(68, 11, 3, 2, 0xFFB27A, 200);
  p.line(40, 6, 60, 24, 2.2f, 0x8A5A2B);
  p.ellipse(61, 26, 5, 2.5f, 0x8A5A2B);
}

void pirate(Painter &p) {
  p.rect(30, 6, 33, 60, 0x6B4423);
  p.rect(60, 16, 63, 60, 0x6B4423);
  p.poly(PTS(12, 14, 50, 14, 47, 44, 15, 44), 4, 0x2B2B33);
  p.poly(PTS(47, 24, 78, 24, 75, 50, 50, 50), 4, 0x34343E);
  p.circle(31, 26, 5.5f, 0xF2F2F2);
  p.rect(28.5f, 30, 33.5f, 33, 0xF2F2F2);
  p.circle(29, 25.5f, 1.3f, 0x2B2B33);
  p.circle(33, 25.5f, 1.3f, 0x2B2B33);
  p.line(26, 37, 36, 41, 1.6f, 0xF2F2F2);
  p.line(36, 37, 26, 41, 1.6f, 0xF2F2F2);
  p.poly(PTS(34, 6, 48, 10, 34, 14), 3, 0xD7332B);
  p.poly(PTS(4, 56, 94, 56, 96, 44, 80, 44, 80, 56), 5, 0x7A4E2B);
  p.poly(PTS(4, 56, 94, 56, 84, 78, 16, 78), 4, 0x5A3A22);
  p.rect(4, 54, 96, 58, 0x8C5A30);
  for (int i = 0; i < 4; i++) p.circle(26 + i * 12, 65, 2.2f, 0xE0B040);
  p.rect(84, 48, 92, 53, 0xE0B040);
  p.line(8, 55, 0, 49, 2.5f, 0x6B4423);
}

void bottle(Painter &p) {
  p.rrect(6, 8, 50, 31, 10, 0x4DBF7E, 175);
  p.rrect(48, 14, 63, 25, 4, 0x4DBF7E, 185);
  p.rrect(61, 12, 67, 27, 2, 0x2E8F58, 220);
  p.rrect(66, 14, 72, 25, 2, 0xC98E55);
  p.rrect(13, 14, 42, 26, 5, 0xF2E3B5);
  p.ellipse(14, 20, 3, 6, 0xDCC88F);
  p.rect(26, 14, 29, 26, 0xC8372D);
  p.line(16, 17, 24, 17, 1.2f, 0x9A8A5E);
  p.line(32, 22, 40, 22, 1.2f, 0x9A8A5E);
  p.line(12, 11, 44, 11, 2.2f, 0xFFFFFF, 130);
}

void rowboat(Painter &p) {
  p.poly(PTS(2, 16, 14, 22, 76, 22, 88, 16, 80, 40, 12, 40), 6, 0xA8693A);
  p.poly(PTS(2, 16, 14, 22, 76, 22, 88, 16, 87, 20, 76, 26, 14, 26, 3, 20), 8, 0xCF9358);
  p.rect(14, 29, 76, 31, 0xF2EEE4);
  p.rect(36, 24, 52, 28, 0x6E4222);
  p.line(26, 6, 54, 28, 2.4f, 0xD8B070);
  p.ellipse(58, 31, 6, 2.5f, 0xD8B070);
  p.circle(47, 20, 2.6f, 0x3A3A3A);
}

void yacht(Painter &p) {
  p.rect(41, 8, 43.5f, 70, 0x9AA3AE);
  p.poly(PTS(39, 12, 39, 64, 10, 64), 3, 0xFFFFFF);
  p.poly(PTS(45, 18, 45, 64, 76, 64), 3, 0xE3EEF8);
  p.line(10, 65, 43, 65, 2, 0x9AA3AE);
  p.poly(PTS(42, 8, 54, 11, 42, 14), 3, 0xD7332B);
  p.poly(PTS(4, 70, 80, 70, 86, 66, 78, 86, 14, 86), 5, 0xF4F6F8);
  p.poly(PTS(7, 74, 82, 74, 81, 78, 9, 78), 4, 0x1F5FA8);
  p.rrect(34, 62, 60, 70, 3, 0xDCE4EC);
  for (int i = 0; i < 3; i++) p.rrect(38 + i * 7, 64.5f, 42 + i * 7, 68, 1, 0x2D5E8F);
}

void surfboard(Painter &p) {
  p.ellipse(45, 18, 44, 7, 0xFFF1D2);
  p.clip(14, 0, 34, 40);
  p.ellipse(45, 18, 44, 7, 0xFF6F5E);
  p.clip(52, 0, 64, 40);
  p.ellipse(45, 18, 44, 7, 0x22B8C4);
  p.noClip();
  p.line(10, 18, 80, 18, 1.2f, 0xFFFFFF, 140);
  p.ellipse(34, 15, 20, 1.6f, 0xFFFFFF, 150);
  p.poly(PTS(10, 22, 6, 31, 18, 23), 3, 0x39414C);
}

void bigship(Painter &p) {
  p.rect(60, 4, 62, 18, 0x9AA3AE);
  p.rrect(46, 10, 58, 28, 2, 0xD6382B);
  p.rect(46, 12, 58, 15, 0x1B1B1B);
  p.rrect(62, 18, 86, 28, 3, 0xFFFFFF);
  p.rrect(34, 26, 96, 40, 3, 0xFFFFFF);
  p.rrect(20, 38, 108, 52, 3, 0xF4F6F8);
  for (int i = 0; i < 15; i++) p.circle(26 + i * 5.6f, 45, 1.5f, 0x2D3E57);
  for (int i = 0; i < 9; i++) p.circle(40 + i * 6.4f, 33, 1.3f, 0x2D3E57);
  p.rect(66, 22, 84, 24.5f, 0x2D3E57);
  p.poly(PTS(2, 50, 128, 50, 130, 44, 118, 70, 12, 70), 5, 0x1F2F4A);
  p.poly(PTS(5, 56, 126, 56, 123, 61, 8, 61), 4, 0xC9372C);
}

void flamingo(Painter &p) {
  p.ellipse(40, 54, 36, 13, 0xF2689C);
  p.ellipse(40, 52, 26, 8, 0xB83E74);
  p.ellipse(40, 53, 22, 5.5f, 0, 255, true);
  p.ellipse(40, 46, 30, 3.5f, 0xFFA6C6, 190);
  p.line(10, 56, 70, 56, 2, 0xFFFFFF, 90);
  const float neck[] = {58, 46, 66, 34, 64, 22, 54, 15};
  p.path(neck, 4, 7, 0xF2689C);
  p.circle(52, 14, 7, 0xF7789F);
  p.poly(PTS(46, 10, 36, 15, 47, 18), 3, 0x2B2B33);
  p.poly(PTS(46, 10, 41, 12.5f, 46, 14), 3, 0xFFC0A0);
  p.circle(52, 11.5f, 1.4f, 0x1B1B1B);
  p.ellipse(70, 40, 5, 8, 0xE0508A);
}

void fish(Painter &p) {
  p.poly(PTS(38, 17, 55, 4, 53, 17, 55, 30), 4, 0xE5551B);
  p.poly(PTS(20, 8, 30, 0, 36, 9), 3, 0xE5551B);
  p.poly(PTS(24, 26, 32, 33, 36, 25), 3, 0xE5551B);
  p.ellipse(24, 17, 21, 11, 0xFF8C2E);
  p.clip(20, 0, 24, 40);
  p.ellipse(24, 17, 21, 11, 0xFFFFFF, 225);
  p.clip(30, 0, 33.5f, 40);
  p.ellipse(24, 17, 21, 11, 0xFFFFFF, 225);
  p.noClip();
  p.ellipse(18, 22, 12, 3.5f, 0xFFC27A, 170);
  p.circle(10, 14, 3.2f, 0xFFFFFF);
  p.circle(9.5f, 14, 1.7f, 0x1B1B1B);
  p.line(3.5f, 20, 7, 21, 1.2f, 0xB63A10);
}

void shark(Painter &p) {
  p.poly(PTS(98, 27, 118, 4, 112, 28, 119, 49, 98, 31), 5, 0x5E7188);
  p.poly(PTS(46, 33, 58, 47, 64, 33), 3, 0x5E7188);
  p.poly(PTS(50, 18, 64, 0, 72, 18), 3, 0x5E7188);
  p.ellipse(56, 28, 48, 13, 0x72879D);
  p.clip(0, 29.5f, 130, 60);
  p.ellipse(56, 28, 48, 13, 0xEDF2F6);
  p.noClip();
  p.circle(21, 24, 2.3f, 0x111820);
  for (int i = 0; i < 3; i++) p.line(31 + i * 3.5f, 24, 31 + i * 3.5f, 31, 1.1f, 0x44566B);
  {
    const float m[] = {12, 31, 22, 34.5f, 30, 33};
    p.path(m, 3, 1.4f, 0x2B3846);
  }
  for (int i = 0; i < 3; i++) {
    const float t[] = {16 + i * 4.5f, 32.5f, 18 + i * 4.5f, 36.5f, 20 + i * 4.5f, 33.5f};
    p.poly(t, 3, 0xFFFFFF);
  }
}

void submarine(Painter &p) {
  p.rect(50, 1, 53.5f, 14, 0x7A828C);
  p.rect(43, 1, 53.5f, 4.5f, 0x7A828C);
  p.rrect(38, 11, 62, 26, 5, 0xF2BE16);
  p.poly(PTS(82, 28, 94, 16, 96, 40, 82, 40), 4, 0xD9A50C);
  p.ellipse(48, 36, 41, 15, 0xF7C81E);
  p.ellipse(48, 42, 39, 5, 0xD9A50C, 170);
  p.ellipse(40, 28, 20, 2.5f, 0xFFEB8A, 190);
  for (int i = 0; i < 3; i++) {
    p.circle(30 + i * 16, 36, 5.8f, 0x8A6B00);
    p.circle(30 + i * 16, 36, 4.2f, 0x9AD6F2);
    p.circle(28.8f + i * 16, 34.8f, 1.2f, 0xFFFFFF, 200);
  }
  p.ellipse(91, 36, 3, 11, 0x7A828C);
  p.circle(89, 36, 3, 0x59616B);
}

void jelly(Painter &p) {
  for (int i = 0; i < 5; i++) {
    float x = 11 + i * 7.5f;
    float pts[12];
    for (int k = 0; k < 6; k++) {
      pts[2 * k] = x + sinf(k * 1.15f + i) * 3.2f;
      pts[2 * k + 1] = 27 + k * 8.2f;
    }
    p.path(pts, 6, 1.8f, 0xE8B4F7, 190);
  }
  const float arm[] = {22, 28, 26, 40, 23, 52, 27, 62};
  p.path(arm, 4, 4.5f, 0xC567E0, 210);
  p.clip(0, 0, 60, 24.5f);
  p.ellipse(26, 24, 23, 20, 0xDA8CF2, 215);
  p.noClip();
  p.ellipse(26, 24, 23, 4.5f, 0xB257D0, 225);
  p.ellipse(18, 12, 8, 4.5f, 0xFFFFFF, 120);
  p.circle(34, 14, 1.8f, 0xFFFFFF, 140);
  p.circle(40, 19, 1.3f, 0xFFFFFF, 130);
}

struct Def { int w, h; float ax, ay; bool right; void (*fn)(Painter &); };
const Def FLOATERS[] = {
    {}, {64, 56, 32, 42, false, duck}, {80, 44, 40, 30, true, dinghy}, {100, 80, 50, 72, false, pirate},
    {72, 36, 36, 24, true, bottle}, {90, 44, 45, 34, true, rowboat}, {90, 90, 45, 78, true, yacht},
    {90, 34, 45, 20, true, surfboard}, {132, 72, 66, 63, true, bigship}, {80, 72, 40, 49, false, flamingo}};
const Def SWIMMERS[] = {{}, {58, 34, 29, 17, false, fish}, {122, 52, 61, 26, false, shark},
                        {98, 56, 49, 28, false, submarine}, {52, 72, 26, 36, true, jelly}};
}  // namespace

bool spriteBuild(Sprite &s, bool swimmer, int id) {
  spriteFree(s);
  int n = swimmer ? SWIMMER_COUNT : FLOATER_COUNT;
  if (id <= 0 || id >= n) return false;
  const Def &d = (swimmer ? SWIMMERS : FLOATERS)[id];
  Painter p(d.w, d.h);
  d.fn(p);
  p.resolve(s);
  if (!s.rgb) return false;
  s.ax = d.ax; s.ay = d.ay; s.facesRight = d.right;
  return true;
}

void spriteFree(Sprite &s) {
  free(s.rgb);
  free(s.a);
  s = Sprite();
}
