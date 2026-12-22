#pragma once
#include "../../../hw/adc_bsp.h"

namespace brightness {
struct Policy {
  uint32_t seen = 0;
  int night = -1;
  int recovered = 0;
  bool low = false, manual = false, warmed = false;

  void update(const BatterySample &s, uint32_t now, float volts, bool rising) {
    warmed |= now > 30000;
    if (!warmed || !s.sequence || s.sequence == seen) return;
    seen = s.sequence;
    if (!low) {
      low = s.valid && !rising && volts >= 3.2f && s.pct >= 0 && s.pct < 20;
    } else {
      recovered = s.valid && s.pct >= 22 ? recovered + 1 : 0;
      if (recovered >= 3) {
        recovered = 0;
        low = manual = false;
      }
    }
  }

  int adjustment(int requested, bool user) {
    if (user && low && requested > 10) manual = true;
    return cap();
  }

  int cap() const {
    return low && !manual && (night < 0 || night > 10) ? 10 : night;
  }
  int effective(int configured, bool on) const {
    int limit = cap();
    return !on ? 0 : limit >= 0 && limit < configured ? limit : configured;
  }
};
inline Policy policy;
}
