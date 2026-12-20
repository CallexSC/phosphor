#pragma once

#include <stdint.h>

// Sampled GPIO0. Measure clicks at the first high, validate after stable release.
struct BootButton {
  enum Event { None, Tap, Double, Hold };
  uint32_t start = 0, up = 0, firstUp = 0;
  int context = -1;
  bool active = false, releasing = false, consumed = false, waiting = false;
  bool quiet = false;

  Event poll(bool down, uint32_t now, int current, bool alert = false)
  {
    if (context != current) {
      context = current;
      waiting = false;
      if (active && (!alert || releasing)) consumed = true;
    }
    Event result = None;
    if (releasing && now-up >= 30) {
      if (!consumed && up-start >= 20) {
        if (alert) result = Tap;
        else if (up-start >= 3000) result = Hold;
        else if (waiting) result = Double;
        else { waiting = true; firstUp = up; }
        if (result) waiting = false;
      }
      if (consumed && quiet) firstUp = up;
      active = releasing = consumed = false;
    }
    if (!active && now-firstUp > 300) {
      quiet = false;
      if (waiting) { waiting = false; result = Tap; }
    }
    if (down) {
      if (!active) {
        active = true;
        start = now;
        consumed = quiet;
      }
      releasing = false;
      if (!consumed && now-start >= (alert ? 20u : 3000u)) {
        consumed = true;
        waiting = false;
        quiet = alert;
        return alert ? Tap : Hold;
      }
    } else if (active && !releasing) {
      releasing = true;
      up = now;
    }
    if (result && alert) { quiet = true; firstUp = now; }
    return result;
  }
};
