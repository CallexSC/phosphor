#pragma once
#include "../../../hw/adc_bsp.h"

namespace brightness {
struct Policy {
  uint32_t seen = 0;
  int night = -1;
  int recovered = 0;
  bool low = false, manual = false, warmed = false;

  bool nightManual = false;

  void schedule(int limit) {
    if (limit < 0) nightManual = false;
    night = limit;
  }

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
    if (user && night >= 0) nightManual = true;
    if (user && low && requested > 10) manual = true;
    return cap();
  }

  int cap() const {
    int limit = nightManual ? -1 : night;
    return low && !manual && (limit < 0 || limit > 10) ? 10 : limit;
  }
  int effective(int configured, bool on) const {
    int limit = cap();
    return !on ? 0 : limit >= 0 && limit < configured ? limit : configured;
  }
};
inline Policy policy;
}
