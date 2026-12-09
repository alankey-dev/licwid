#include "liquid.h"
#include "board.h"
#include "sprites.h"
#include <Arduino.h>
#include <esp_heap_caps.h>

static constexpr int W = LCD_W, H = LCD_H;
static constexpr int MAX_BUBBLES = 12;
static int bubbleCap = MAX_BUBBLES;

static lv_obj_t *canvas;
static uint16_t *fb;
static uint16_t colBg, colBack, colHi, grad[H];
static uint32_t rgbLiquid;
static float t, amp = 14, speed = 1, shownLevel;
static int prevTop = H, prevBot = H - 1;
static int16_t yFront[W], yBack[W];

struct Bubble {
  float x, y, r, vy, phase;
  bool alive;
  bool drawn;
  int16_t bx0, by0, bx1, by1;
};
static Bubble bubbles[MAX_BUBBLES];

struct Actor {
  Sprite sp;
  bool swimmer;
  int id;
  float x, vx, ang, phase, depth;
  bool drawn;
  int16_t bx0, by0, bx1, by1;
};
static Actor floater{{}, false, 0}, swimmerA{{}, true, 0};
static const float SWIM_SPEED[] = {0, 34, 26, 20, 7};


static float sinLut[1024];
static inline float fsin(float x) {
  int i = (int)(x * (1024.0f / (2 * PI))) & 1023;
  return sinLut[i];
}

static inline uint16_t to565(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}
static uint32_t mixRgb(uint32_t a, uint32_t b, float k) {
  auto ch = [&](int s) {
    float va = (a >> s) & 0xFF, vb = (b >> s) & 0xFF;
    return (uint32_t)(va + (vb - va) * k) << s;
  };
  return ch(16) | ch(8) | ch(0);
}
static inline uint16_t blend565(uint16_t d, uint16_t s, uint8_t a) {
  uint32_t dd = (d | ((uint32_t)d << 16)) & 0x07E0F81F;
  uint32_t ss = (s | ((uint32_t)s << 16)) & 0x07E0F81F;
  uint32_t r = ((((ss - dd) * a) >> 5) + dd) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

void liquidSetColors(uint32_t bg, uint32_t liquid) {
  rgbLiquid = liquid;
  colBg = to565(bg);
  colBack = to565(mixRgb(mixRgb(liquid, 0xFFFFFF, 0.25f), bg, 0.45f));
  colHi = to565(mixRgb(liquid, 0xFFFFFF, 0.45f));
  uint32_t deep = mixRgb(liquid, 0x000000, 0.55f);
  for (int y = 0; y < H; y++) grad[y] = to565(mixRgb(liquid, deep, (float)y / H));
  if (fb) {
    for (int i = 0; i < W * H; i++) fb[i] = colBg;
    prevTop = 0;
    prevBot = H - 1;
    for (auto &b : bubbles) b.drawn = false;
    floater.drawn = swimmerA.drawn = false;
    lv_obj_invalidate(canvas);
  }
}

static void spawn(Bubble &b, bool anywhere, int surfaceY) {
  b.r = 2.5f + random(0, 1000) / 1000.0f * random(2, 10);
  b.x = random(40, W - 40);
  int lo = max(surfaceY + 10, 0);
  b.y = anywhere && lo < H ? random(lo, H) : H + b.r + random(0, 60);
  b.vy = 25 + random(0, 55) + b.r * 4;
  b.phase = random(0, 628) / 100.0f;
  b.alive = true;
}

void liquidReset() {
  t = 0;
  shownLevel = 0;
  amp = 14;
  speed = 1;
  for (auto &b : bubbles) b.alive = b.drawn = false;
  floater.drawn = swimmerA.drawn = false;
  if (fb) {
    for (int i = 0; i < W * H; i++) fb[i] = colBg;
    prevTop = H;
    prevBot = H - 1;
    lv_obj_invalidate(canvas);
  }
}

static void drawCb(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_draw_buf_t *db = layer->draw_buf;
  if (!db || db->header.cf != LV_COLOR_FORMAT_RGB565) return;
  const lv_area_t &c = layer->_clip_area;
  lv_area_t clip = {max<int32_t>(c.x1, 0), max<int32_t>(c.y1, 0), min<int32_t>(c.x2, W - 1), min<int32_t>(c.y2, H - 1)};
  if (clip.x1 > clip.x2 || clip.y1 > clip.y2) return;
  int32_t w = lv_area_get_width(&clip);
  uint32_t stride = db->header.stride;
  for (int32_t y = clip.y1; y <= clip.y2; y++) {
    uint8_t *dst = db->data + (y - layer->buf_area.y1) * stride + (clip.x1 - layer->buf_area.x1) * 2;
    memcpy(dst, fb + y * W + clip.x1, w * 2);
  }
}

lv_obj_t *liquidCreate(lv_obj_t *parent) {
  for (int i = 0; i < 1024; i++) sinLut[i] = sinf(i * 2 * PI / 1024);
  fb = (uint16_t *)heap_caps_malloc(W * H * 2, MALLOC_CAP_SPIRAM);
  canvas = lv_obj_create(parent);
  lv_obj_remove_style_all(canvas);
  lv_obj_set_size(canvas, W, H);
  lv_obj_set_pos(canvas, 0, 0);
  lv_obj_add_event_cb(canvas, drawCb, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_remove_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
  return canvas;
}

static void invalidate(int x0, int y0, int x1, int y1) {
  lv_area_t a = {x0, y0, x1, y1};
  lv_obj_invalidate_area(canvas, &a);
}

static void eraseBubble(Bubble &b, int bandTop, int bandBot) {
  if (!b.drawn) return;
  for (int y = b.by0; y <= b.by1; y++) {
    if (y >= bandTop && y <= bandBot) continue;
    uint16_t *row = fb + y * W, g = grad[y];
    for (int x = b.bx0; x <= b.bx1; x++) row[x] = g;
  }
}

static void drawBubble(Bubble &b) {
  float r = b.r;
  int x0 = max(0, (int)(b.x - r - 1)), x1 = min(W - 1, (int)(b.x + r + 1));
  int y0 = max(0, (int)(b.y - r - 1)), y1 = min(H - 1, (int)(b.y + r + 1));
  int ox0 = b.bx0, oy0 = b.by0, ox1 = b.bx1, oy1 = b.by1;
  bool had = b.drawn;
  b.bx0 = x0; b.by0 = y0; b.bx1 = x1; b.by1 = y1;
  b.drawn = y0 <= y1;
  if (had) invalidate(min(x0, ox0), min(y0, oy0), max(x1, ox1), max(y1, oy1));
  else if (b.drawn) invalidate(x0, y0, x1, y1);
  float hx = b.x - r * 0.38f, hy = b.y - r * 0.38f, hr = max(0.8f, r * 0.28f);
  for (int y = y0; y <= y1; y++) {
    uint16_t *row = fb + y * W;
    for (int x = x0; x <= x1; x++) {
      if (y < yFront[x] + 2) continue;
      float dx = x + 0.5f - b.x, dy = y + 0.5f - b.y;
      float d2 = dx * dx + dy * dy;
      if (d2 > (r + 0.5f) * (r + 0.5f)) continue;
      float d = sqrtf(d2);
      float edge = min(1.0f, r + 0.5f - d);
      float rim = max(0.0f, 1.0f - fabsf(d - (r - 0.9f)) / 1.1f);
      float a = (0.10f + 0.45f * rim) * edge;
      float hd = sqrtf((x + 0.5f - hx) * (x + 0.5f - hx) + (y + 0.5f - hy) * (y + 0.5f - hy));
      if (r > 2.5f && hd < hr + 0.5f) a = max(a, 0.6f * min(1.0f, hr + 0.5f - hd));
      row[x] = blend565(row[x], 0xFFFF, (uint8_t)(a * 32));
    }
  }
}


static inline void paintPx(uint16_t *row, int x, int y) {
  int yf = yFront[x];
  if (y < yBack[x] && y < yf) row[x] = colBg;
  else if (y < yf) row[x] = colBack;
  else if (y < yf + 2) row[x] = colHi;
  else row[x] = grad[y];
}

static void restoreActor(Actor &a) {
  if (!a.drawn) return;
  for (int y = max(0, (int)a.by0); y <= min(H - 1, (int)a.by1); y++) {
    uint16_t *row = fb + y * W;
    for (int x = max(0, (int)a.bx0); x <= min(W - 1, (int)a.bx1); x++) paintPx(row, x, y);
  }
}

static void resetActor(Actor &a) {
  a.x = W / 2 + random(-60, 60);
  a.vx = (random(0, 2) ? 1 : -1) * (a.swimmer ? SWIM_SPEED[a.id] : 14.0f);
  a.ang = 0;
  a.phase = random(0, 628) / 100.0f;
  a.drawn = false;
}

void liquidSetScene(uint8_t floaterId, uint8_t swimmerId) {
  Actor *list[2] = {&floater, &swimmerA};
  uint8_t ids[2] = {floaterId, swimmerId};
  for (int i = 0; i < 2; i++) {
    Actor &a = *list[i];
    if (a.id == ids[i] && (ids[i] == 0 || a.sp.rgb)) continue;
    if (fb) {
      restoreActor(a);
      if (a.drawn) invalidate(a.bx0, a.by0, a.bx1, a.by1);
    }
    spriteFree(a.sp);
    a.id = ids[i];
    if (a.id) spriteBuild(a.sp, a.swimmer, a.id);
    resetActor(a);
  }
}

void liquidSetBubbles(uint8_t maxBubbles) { bubbleCap = min<int>(maxBubbles, MAX_BUBBLES); }

static void drawActor(Actor &a, float cx, float cy, float ang, bool flip, float sx, float sy, float alphaMul, bool above) {
  const Sprite &sp = a.sp;
  float c = cosf(ang), s = sinf(ang);
  float off = fabsf(sp.ax - sp.w * 0.5f) * sx;
  float ext = hypotf(sp.w * sx, sp.h * sy) * 0.5f + 2 + max(off, fabsf(sp.ay - sp.h * 0.5f) * sy);
  int x0 = max(0, (int)(cx - ext)), x1 = min(W - 1, (int)(cx + ext));
  int y0 = max(0, (int)(cy - ext)), y1 = min(H - 1, (int)(cy + ext));
  int ox0 = a.bx0, oy0 = a.by0, ox1 = a.bx1, oy1 = a.by1;
  bool had = a.drawn;
  a.bx0 = x0; a.by0 = y0; a.bx1 = x1; a.by1 = y1;
  a.drawn = true;
  if (had) invalidate(min(x0, ox0), min(y0, oy0), max(x1, ox1), max(y1, oy1));
  else invalidate(x0, y0, x1, y1);
  for (int y = y0; y <= y1; y++) {
    uint16_t *row = fb + y * W;
    for (int x = x0; x <= x1; x++) {
      int yf = yFront[x];
      if (above ? y >= yf : y < yf + 2) continue;
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      float lx = (c * dx + s * dy) / sx, ly = (-s * dx + c * dy) / sy;
      if (flip) lx = -lx;
      int u = (int)floorf(sp.ax + lx), v = (int)floorf(sp.ay + ly);
      if (u < 0 || v < 0 || u >= sp.w || v >= sp.h) continue;
      int i = v * sp.w + u;
      int al = (int)(sp.a[i] * alphaMul);
      if (al < 12) continue;
      row[x] = blend565(row[x], sp.rgb[i], (uint8_t)((al + 4) >> 3));
    }
  }
}

static void stepFloater(float dt, bool calm) {
  Actor &a = floater;
  if (!a.id || !a.sp.rgb) return;
  float hw = a.sp.w * 0.32f;
  a.x += a.vx * dt * (calm ? 0.3f : 1.0f);
  a.phase += dt;
  int xi = constrain((int)a.x, (int)hw + 1, W - (int)hw - 2);
  float ym = yFront[xi], yl = yFront[xi - (int)hw], yr = yFront[xi + (int)hw];
  float surf = 0.5f * ym + 0.25f * (yl + yr);
  float dy = surf - H / 2, chord = sqrtf(max(0.0f, (float)(H / 2) * (H / 2) - dy * dy));
  float lim = max(10.0f, chord - a.sp.w * 0.42f);
  if (a.x > W / 2 + lim) { a.x = W / 2 + lim; a.vx = -fabsf(a.vx); }
  if (a.x < W / 2 - lim) { a.x = W / 2 - lim; a.vx = fabsf(a.vx); }
  float target = constrain(atan2f(yr - yl, 2 * hw), -0.5f, 0.5f);
  a.ang += (target - a.ang) * min(1.0f, dt * 6);
  if (surf < 24 || surf > H - 10) {
    restoreActor(a);
    if (a.drawn) { invalidate(a.bx0, a.by0, a.bx1, a.by1); a.drawn = false; }
    return;
  }
  bool flip = (a.vx > 0) != a.sp.facesRight;
  drawActor(a, a.x, surf, a.ang, flip, 1, 1, 1, true);
}

static void stepSwimmer(float dt, bool calm) {
  Actor &a = swimmerA;
  if (!a.id || !a.sp.rgb) return;
  a.x += a.vx * dt * (calm ? 0.4f : 1.0f);
  a.phase += dt * (a.id == 4 ? 2.2f : 1.0f);
  int xi = constrain((int)a.x, 1, W - 2);
  float surf = yFront[xi];
  float bob = a.id == 4 ? 16 * fsin(a.phase * 0.5f) : 9 * fsin(a.phase * 0.8f);
  float cy = surf + a.sp.h * 0.5f + 16 + (a.id == 4 ? 26 : 22) + bob;
  float dy = cy - H / 2, chord = sqrtf(max(0.0f, (float)(H / 2) * (H / 2) - dy * dy));
  float lim = max(10.0f, chord - a.sp.w * 0.55f);
  if (a.x > W / 2 + lim) { a.x = W / 2 + lim; a.vx = -fabsf(a.vx); }
  if (a.x < W / 2 - lim) { a.x = W / 2 - lim; a.vx = fabsf(a.vx); }
  float fade = constrain((H - 8 - (cy + a.sp.h * 0.5f)) / 30.0f, 0.0f, 1.0f);
  if (fade <= 0) {
    restoreActor(a);
    if (a.drawn) { invalidate(a.bx0, a.by0, a.bx1, a.by1); a.drawn = false; }
    return;
  }
  bool flip = a.id == 4 ? false : (a.vx > 0) != a.sp.facesRight;
  float ang = a.id == 4 ? 0.12f * fsin(a.phase * 0.5f) : 0.12f * fsin(a.phase * 0.8f + 1.5f);
  if (a.id != 4 && flip) ang = -ang;
  float sy = a.id == 4 ? 1.0f + 0.09f * fsin(a.phase * 3.0f) : 1.0f;
  drawActor(a, a.x, cy, ang, flip, a.id == 4 ? 1.0f / sy : 1.0f, sy, fade * 0.92f, false);
}

uint32_t liquidUs;
void liquidStep(float level, float dt, bool calm) {
  if (!fb) return;
  uint32_t t0 = micros();
  dt = min(dt, 0.1f);

  shownLevel += (level - shownLevel) * min(1.0f, dt * 3.0f);
  float targetAmp = calm ? 4.0f : 13.0f, targetSpeed = calm ? 0.25f : 1.0f;
  amp += (targetAmp - amp) * min(1.0f, dt * 1.5f);
  speed += (targetSpeed - speed) * min(1.0f, dt * 1.5f);
  t += dt * speed;

  float lv = 0.04f + 0.96f * shownLevel;
  float base = H + amp - lv * (H + 2 * amp + 6);
  int top = H;
  for (int x = 0; x < W; x++) {
    float fx = x * 0.0135f;
    float f = base + amp * (0.62f * fsin(fx * 1.0f + t * 1.7f) + 0.38f * fsin(fx * 2.3f - t * 1.15f + 50));
    float b = base - 5 + amp * (0.6f * fsin(fx * 0.85f - t * 1.35f + 52.1f) + 0.4f * fsin(fx * 1.9f + t * 0.95f + 0.7f));
    yFront[x] = (int16_t)f;
    yBack[x] = (int16_t)b;
    top = min(top, (int)min(f, b));
  }
  top = max(0, top - 2);
  int bot = 0;
  for (int x = 0; x < W; x++) bot = max(bot, (int)max(yFront[x], yBack[x]));
  bot = constrain(bot + 3, -1, H - 1);
  int from = min(top, prevTop), to = max(bot, prevBot);
  prevTop = top;
  prevBot = bot;

  for (auto &b : bubbles) eraseBubble(b, from, to);

  for (int y = from; y <= to; y++) {
    uint16_t *row = fb + y * W;
    uint16_t g = grad[y];
    for (int x = 0; x < W; x++) {
      int yf = yFront[x];
      if (y < yBack[x] && y < yf) row[x] = colBg;
      else if (y < yf) row[x] = colBack;
      else if (y < yf + 2) row[x] = colHi;
      else row[x] = g;
    }
  }
  if (from <= to) invalidate(0, from, W - 1, to);
  restoreActor(swimmerA);
  restoreActor(floater);
  stepSwimmer(dt, calm);

  int surfaceY = (int)base;
  int want = surfaceY >= H ? 0 : (int)(bubbleCap * min(1.0f, (H - surfaceY) / 260.0f + 0.25f));
  int alive = 0;
  for (auto &b : bubbles) alive += b.alive;
  for (auto &b : bubbles) {
    if (!b.alive) {
      if (b.drawn) {
        invalidate(b.bx0, b.by0, b.bx1, b.by1);
        b.drawn = false;
      }
      if (alive < want && random(0, 100) < (calm ? 2 : 12)) {
        spawn(b, false, surfaceY);
        alive++;
      }
      continue;
    }
    b.y -= b.vy * dt * (calm ? 0.35f : 1.0f);
    b.phase += dt * 3.0f;
    b.x += fsin(b.phase) * 12.0f * dt;
    int xi = constrain((int)b.x, 0, W - 1);
    if (b.y - b.r < yFront[xi] + 3) {
      b.alive = false;
      if (b.drawn) {
        invalidate(b.bx0, b.by0, b.bx1, b.by1);
        b.drawn = false;
      }
      continue;
    }
    if (b.y - b.r < H) drawBubble(b);
  }
  stepFloater(dt, calm);
  liquidUs += micros() - t0;
}
