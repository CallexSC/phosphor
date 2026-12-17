#pragma once
#include <stdint.h>

// Melih Koray, phosphor 436cf95 and fe58310. Count hold-up from
// release too, even when PWR remained down for more than two seconds.
struct WakeGuard {
  bool off = false;
  uint32_t since = 0;
  void shutdown(uint32_t now) { off = true; since = now; }
  bool touchAllowed(bool pressed, uint32_t now) const {
    return !pressed && (!off || uint32_t(now - since) >= 2000);
  }
};
