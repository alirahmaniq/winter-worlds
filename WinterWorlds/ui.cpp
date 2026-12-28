#ifdef __GNUC__
#pragma GCC optimize("O2")
#endif
#include "ui.h"
#include <math.h>
namespace ui {
static const int NOTE_X = 233, NOTE_Y = 421, NOTE_TOUCH = 40;
static const uint32_t HOLD_MS = 2000, FADE_MS = 400;
static const uint16_t ACCENT[4] = {0x67bf, 0xfd65, 0xfb98, 0x4fd1};
static uint32_t shownAt = 0;
static bool active = false;
static volatile bool seen = false;

static float cover(float d) { return d <= -.5f ? 1.f : d >= .5f ? 0.f : .5f - d; }  // antialiased edge
static void blend(uint16_t* fb, int x, int y, uint16_t c, float alpha) {
  const int a = int(alpha * 32.f + .5f);
  if (a <= 0 || (unsigned)x >= 466 || (unsigned)y >= 466) return;
  uint16_t& v = fb[y * 466 + x];
  v = ((((v & 0xf81f) * (32 - a) + (c & 0xf81f) * a) >> 5) & 0xf81f) | ((((v & 0x7e0) * (32 - a) + (c & 0x7e0) * a) >> 5) & 0x7e0);
}
static void disc(uint16_t* fb, float cx, float cy, float r, uint16_t c, float alpha) {
  for (int y = int(cy - r - 1); y <= int(cy + r + 1); y++)
    for (int x = int(cx - r - 1); x <= int(cx + r + 1); x++)
      blend(fb, x, y, c, alpha * cover(hypotf(x - cx, y - cy) - r));
}
static void line(uint16_t* fb, float x0, float y0, float x1, float y1, float w, uint16_t c, float alpha) {
  const float dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy, r = w * .5f;
  for (int y = int(fminf(y0, y1) - r - 1); y <= int(fmaxf(y0, y1) + r + 1); y++)
    for (int x = int(fminf(x0, x1) - r - 1); x <= int(fmaxf(x0, x1) + r + 1); x++) {
      const float t = fminf(1.f, fmaxf(0.f, ((x - x0) * dx + (y - y0) * dy) / len));
      blend(fb, x, y, c, alpha * cover(hypotf(x - x0 - t * dx, y - y0 - t * dy) - r));
    }
}
void show(uint32_t now) { shownAt = now; active = true; seen = true; }
bool visible() { return seen; }
bool onNote(int x, int y) {
  const int dx = x - NOTE_X, dy = y - NOTE_Y;
  return dx * dx + dy * dy <= NOTE_TOUCH * NOTE_TOUCH;
}
void draw(uint16_t* fb, int page, bool playing, uint32_t now) {
  if (!active) return;
  const uint32_t age = now - shownAt;
  if (age >= HOLD_MS + FADE_MS) { active = false; seen = false; return; }
  const float a = age <= HOLD_MS ? 1.f : 1.f - float(age - HOLD_MS) / FADE_MS;
  for (int i = 0; i < 4; i++) {
    const float ang = (i - 1.5f) * .155f, x = 233 + 206 * cosf(ang), y = 233 + 206 * sinf(ang);
    const bool on = i == page;
    disc(fb, x, y, on ? 11.f : 7.5f, 0x0000, a * .45f);  // dark halo keeps the dot readable on snow
    disc(fb, x, y, on ? 7.f : 4.5f, on ? ACCENT[page] : 0xffff, a * (on ? 1.f : .9f));
  }
  const uint16_t c = playing ? ACCENT[page] : 0xbdf7;
  disc(fb, NOTE_X, NOTE_Y, 19, 0x0000, a * .6f);
  disc(fb, NOTE_X - 4, NOTE_Y + 6, 4.6f, c, a);
  line(fb, NOTE_X - .5f, NOTE_Y + 5, NOTE_X - .5f, NOTE_Y - 10, 2.2f, c, a);
  line(fb, NOTE_X - .5f, NOTE_Y - 9, NOTE_X + 7, NOTE_Y - 4, 3.2f, c, a);
  if (!playing) line(fb, NOTE_X - 11, NOTE_Y - 11, NOTE_X + 11, NOTE_Y + 11, 2.6f, 0xf9e7, a);
}
}
