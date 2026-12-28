#pragma once
#include <stdint.h>
#include <math.h>
// Shake detection: three jolts within one second (tuned in HelloShakeQR). No hardware code, so it also runs on the PC.
enum ShakeResult { SHAKE_NONE, SHAKE_JOLT, SHAKE_START, SHAKE_MORE };
class ShakeDetector {
  static constexpr float THRESHOLD_G = 1.2f;  // deviation from 1 g that counts as a jolt
  static const int JOLTS_NEEDED = 3;
  static const uint32_t WINDOW_MS = 1000, DEBOUNCE_MS = 80;
  int jolts = 0;
  bool shaking = false;
  uint32_t windowStart = 0, lastJolt = 0;
public:
  ShakeResult update(float x, float y, float z, uint32_t now) {
    if (now - lastJolt > WINDOW_MS) shaking = false;             // still for a second: this shake is over
    if (jolts && now - windowStart > WINDOW_MS) jolts = 0;
    if (fabsf(sqrtf(x * x + y * y + z * z) - 1.f) <= THRESHOLD_G || now - lastJolt <= DEBOUNCE_MS) return SHAKE_NONE;
    lastJolt = now;
    if (shaking) return SHAKE_MORE;
    if (!jolts++) windowStart = now;
    if (jolts < JOLTS_NEEDED) return jolts == 1 ? SHAKE_JOLT : SHAKE_NONE;
    jolts = 0;
    shaking = true;
    return SHAKE_START;
  }
};
