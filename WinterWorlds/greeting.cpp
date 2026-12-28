#ifdef __GNUC__
#pragma GCC optimize("O2")
#endif
#include "greeting.h"
#include <math.h>
#include <stdlib.h>
extern "C" const uint8_t greetMask[];         // per style: lettering, then its shadow
namespace greeting {
static const int W = 400, H = 124, X0 = 33, Y0 = 283, YEAR_ROW = 78;
static const float LENGTH = 7.f, FADE = .7f;
static uint32_t begun = 0;
static bool on = false;
static int look = 0;

static inline void blend(uint16_t* fb, int x, int y, uint16_t c, int a) {
  if (a <= 0 || (x - 233) * (x - 233) + (y - 233) * (y - 233) > 46000) return;  // stay inside the glass
  if (a > 32) a = 32;
  uint16_t& v = fb[y * 466 + x];
  v = ((((v & 0xf81f) * (32 - a) + (c & 0xf81f) * a) >> 5) & 0xf81f) | ((((v & 0x7e0) * (32 - a) + (c & 0x7e0) * a) >> 5) & 0x7e0);
}
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float seconds(uint32_t now) { return int32_t(now - begun) * .001f; }

bool active(uint32_t now) {
  if (on && seconds(now) >= LENGTH) on = false;
  return on;
}
bool start(uint32_t at, int style) {
  if (on) return false;
  on = true; begun = at; look = style & 3;
  return true;
}
void stop() { on = false; }

static float noise(int k) { const float v = sinf(k * 12.9898f) * 43758.547f; return v - floorf(v); }
static void dot(uint16_t* fb, float x, float y, int size, uint16_t c, int a) {
  for (int j = -size; j <= size; j++)
    for (int h = -size; h <= size; h++) {
      const int q = h * h + j * j;
      if (q <= size * size) blend(fb, int(x) + h, int(y) + j, c, q ? a * 3 / (3 + q) : a * 3 / 2);
    }
}
// Snow crystals that open, turn slowly and melt.
static void crystals(uint16_t* fb, float t) {
  static const int16_t at[8][2] = {{112, 125}, {350, 115}, {233, 58}, {78, 190}, {386, 185}, {165, 78}, {305, 74}, {118, 135}};
  static const uint16_t colors[3] = {0xffff, 0xaf9f, 0x6e7f};
  for (int k = 0; k < 8; k++) {
    const float age = t - .15f - k * .62f;
    if (age < 0 || age > 2.2f) continue;
    const float size = (30 + 12 * (k % 3)) * (1 - expf(-3.4f * age)), turn = k + age * .35f * (k & 1 ? 1 : -1);
    const int a = int(30 * clamp01((2.2f - age) / .9f));
    for (int arm = 0; arm < 6; arm++) {
      const float ca = cosf(turn + arm * 1.0472f), sa = sinf(turn + arm * 1.0472f);
      for (float r = 2; r < size; r += 1.5f) dot(fb, at[k][0] + ca * r, at[k][1] + sa * r, 1, colors[k % 3], a);
      for (int b = 1; b < 4; b++) {  // side twigs, shorter towards the tip
        const float r0 = size * (.22f + b * .2f), len = size * (.34f - b * .07f);
        for (int side = -1; side <= 1; side += 2) {
          const float cb = cosf(turn + arm * 1.0472f + side * 1.0472f), sb = sinf(turn + arm * 1.0472f + side * 1.0472f);
          for (float r = 1; r < len; r += 1.5f) dot(fb, at[k][0] + ca * r0 + cb * r, at[k][1] + sa * r0 + sb * r, 1, colors[(k + 1) % 3], a * 3 / 4);
        }
      }
      if (age < 1.2f) dot(fb, at[k][0] + ca * size * (1 + age * .5f), at[k][1] + sa * size * (1 + age * .5f), 2, 0xffff, int(a * (1 - age / 1.2f)));
    }
  }
}
// Paper confetti: tumbling flecks that rain from the top.
static void confetti(uint16_t* fb, float t) {
  static const uint16_t colors[6] = {0xfaac, 0xfea8, 0x5e9f, 0x97f0, 0xfd46, 0xc49f};
  const float out = clamp01((LENGTH - t) / FADE);
  for (int k = 0; k < 110; k++) {
    const float age = t - noise(k) * 3.6f;
    if (age < 0) continue;
    const float y = 18 + age * (62 + 55 * noise(k + 200)), x = 40 + 386 * noise(k + 400) + 14 * sinf(age * 2.4f + k);
    if (y > 440) continue;
    const float flip = cosf(age * (5 + 4 * noise(k + 600)) + k), slant = sinf(age * 2 + k) * .6f;
    const int w = 4, h = 1 + int(3 * fabsf(flip));
    const uint16_t c = flip > .82f ? 0xffff : colors[k % 6];  // a glint when it faces the light
    for (int j = -h; j <= h; j++)
      for (int i = -w; i <= w; i++) blend(fb, int(x) + i, int(y + j + i * slant), c, int(29 * out));
  }
}
// Shooting stars with long golden tails, among twinkling ones.
static void shootingStars(uint16_t* fb, float t) {
  const float out = clamp01((LENGTH - t) / FADE);
  for (int k = 0; k < 26; k++) {
    const float u = .5f + .5f * sinf(t * (2 + 3 * noise(k)) + k * 2.1f);
    const int x = int(50 + 366 * noise(k + 40)), y = int(35 + 150 * noise(k + 80)), a = int(60 * u * u * u * out * clamp01(t));
    for (int r = -5; r <= 5; r++) { blend(fb, x + r, y, 0xfff4, a / (abs(r) + 1)); blend(fb, x, y + r, 0xfff4, a / (abs(r) + 1)); }
  }
  for (int k = 0; k < 9; k++) {
    const float age = t - .2f - k * .66f;
    if (age < 0 || age > 1.25f) continue;
    const float dir = k & 1 ? -1 : 1, x0 = 233 + dir * (15 + 70 * noise(k + 7)), y0 = 38 + 75 * noise(k + 20), fade = clamp01((1.25f - age) / .45f);
    for (int s = 0; s < 46; s++) {
      const float u = age - s * .009f;
      if (u < 0) break;
      const float x = x0 + dir * 165 * u, y = y0 + 75 * u + 28 * u * u;
      const int a = int(44 * fade * (1 - s / 46.f));
      dot(fb, x, y, s < 3 ? 4 : s < 14 ? 3 : 2, s < 5 ? 0xffff : s < 20 ? 0xff31 : 0xfd06, a);
    }
  }
}
void sparkle(uint16_t* fb, uint32_t now) {
  if (!active(now)) return;
  if (look == 0) return crystals(fb, seconds(now));
  if (look == 2) return confetti(fb, seconds(now));
  if (look == 3) return shootingStars(fb, seconds(now));
  static const int16_t at[9][2] = {{118, 118}, {345, 105}, {233, 62}, {90, 165}, {372, 160}, {160, 72}, {310, 66}, {120, 125}, {350, 120}};
  static const uint16_t colors[4] = {0xfea8, 0xfb0d, 0x5e9f, 0x97f0};
  const float t = seconds(now);
  for (int k = 0; k < 9; k++) {
    const float age = t - .2f - k * .58f;
    if (age < 0 || age > 1.5f) continue;
    const float fade = clamp01((1.5f - age) / .7f);  // full brightness, then a quick fade
    for (int i = 0; i < 30; i++) {
      const float ang = i * .20944f + k, speed = 46 + 30 * ((i * 7 + k * 3) % 5) * .25f;
      for (int tail = 0; tail < 4; tail++) {
        const float u = age - tail * .045f;
        if (u < 0) break;
        const float r = speed * (1 - expf(-2.6f * u));
        const int x = int(at[k][0] + r * cosf(ang)), y = int(at[k][1] + r * sinf(ang) + 17 * u * u);
        const int a = int(32 * fade * (1 - tail * .23f));
        const uint16_t c = age < .16f ? 0xffff : colors[(k + (i & 1) * 2) % 4];
        const int size = tail ? 2 : 3;  // bright round head, thinner tail
        for (int j = -size; j <= size; j++)
          for (int h = -size; h <= size; h++) {
            const int q = h * h + j * j;
            if (q <= size * size) blend(fb, x + h, y + j, c, q == 0 ? a * 3 / 2 : a * 3 / (3 + q));
          }
      }
    }
  }
}
void message(uint16_t* fb, uint32_t now) {
  if (!active(now)) return;
  const float t = seconds(now);
  if (t <= 0) return;
  static const uint16_t ink[4][2] = {{0xe7ff, 0x8f1f}, {0xfea8, 0xff9a}, {0xffff, 0xff9a}, {0xfef2, 0xfea8}};  // color of each line
  static const uint16_t party[6] = {0xfaac, 0xfe48, 0x97f0, 0x6e9f, 0xfd46, 0xd55f};
  const float out = clamp01((LENGTH - t) / FADE), edge = t / 1.2f * (W + 60), shine = fmodf(t * 170, 620) - 60;
  static int16_t first[W], second[W];         // strength of each column, 0..256
  static int8_t lift[W];                      // how far each column is moved down
  for (int x = 0; x < W; x++) {
    float a = 1, b = clamp01((t - 1.1f) / .5f), dy = 0;
    if (look == 0) a = clamp01((edge - x) / 60);                        // written from left to right
    if (look == 1) {                                                    // opens from the center
      a = clamp01((t / 1.1f * 240 - abs(x - W / 2)) / 40);
      b = clamp01(((t - 1) / 1.1f * 240 - abs(x - W / 2)) / 40);
    }
    if (look == 2) {                                                    // drops in, bounces, then sways
      const float u = t - x * .0016f;
      a = clamp01(u / .15f);
      if (u > 0) dy = -70 * expf(-3.2f * u) * fabsf(cosf(6.5f * u)) + 3 * sinf(t * 3.5f - x * .025f) * clamp01(t - 1.5f);
    }
    first[x] = int(256 * out * a); second[x] = int(256 * out * b); lift[x] = int8_t(dy);
  }
  const int formed = look == 3 ? int(t / 1.5f * 300) : 999, formed2 = look == 3 ? int((t - 1) / 1.5f * 300) : 999;
  const uint8_t* mask = greetMask + look * 2 * W * H;
  for (int y = 0; y < H; y++) {
    const bool row2 = y >= YEAR_ROW;
    const uint8_t* letters = mask + y * W;
    const int glint = int(shine) - y / 2;
    for (int x = 0; x < W; x++) {
      const int m = letters[x], s = letters[W * H + x];
      int show = row2 ? second[x] : first[x];
      if (!(s | m) || !show) continue;
      uint16_t c = look == 2 && !row2 ? party[((x + int(t * 40)) / 42) % 6] : ink[look][row2];
      if (look == 3) {                                                  // gathers from golden sparkles
        const uint32_t grain = ((x >> 1) * 73856093u ^ (y >> 1) * 19349663u) * 2654435761u >> 24;
        const int left = (row2 ? formed2 : formed) - int(grain);
        if (left <= 0) continue;
        if (left < 40) c = 0xffff;
      }
      if (x > glint - 22 && x < glint + 22) c = 0xffff;
      const int a = (m * show * 32 + 32768) >> 16, py = Y0 + y + (row2 ? 0 : lift[x]);
      if (a < 32) blend(fb, X0 + x, py, 0x0004, (s * show * 23) >> 16);
      if (a) blend(fb, X0 + x, py, c, a);
    }
  }
}
}
