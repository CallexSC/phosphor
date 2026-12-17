#pragma once
#include <math.h>

// Adapted from Melih Koray, phosphor e6e1ffe. AP3032 feedback cuts out
// near duty 165/256. Reserve 256 for off and leave tolerance at the dim end.
constexpr int BRIGHTNESS_MIN_PCT = 5;
inline int backlightDuty(int pct)
{
  if (pct <= 0) return 256;
  if (pct >= 100) return 0;
  float t = (pct < BRIGHTNESS_MIN_PCT ? 0 : pct - BRIGHTNESS_MIN_PCT) / 95.0f;
  return lroundf(150 * (1 - powf(t, 1.7f)));
}
