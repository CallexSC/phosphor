#pragma once
#include <Preferences.h>

// Display task only. A failed begin leaves the handle closed. Callers
// populate their caches exactly once on the successful transition.
struct RetryPrefs : Preferences {
  uint32_t failedAt = 0;
  bool ready = false, failed = false;

  bool open(const char *name) {
    if (ready) return true;
    if (failed && millis() - failedAt < 5000) return false;
    ready = begin(name, false);
    failed = !ready;
    if (failed) failedAt = millis();
    return ready;
  }
};
