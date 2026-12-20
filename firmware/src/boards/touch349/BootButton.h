#pragma once
#include <stdint.h>

// Accept a release only after a stable high. Never fire a destructive
// hold on a release sample, or let a completed hold also produce a tap.
struct BootButton {
  enum Event { None, Tap, Hold };
  uint32_t start = 0, up = 0;
  bool active = false, releasing = false, held = false;

  Event poll(bool down, uint32_t now)
  {
    if (releasing && now-up >= 30) {
      bool tap = !held && up-start >= 20;
      active = releasing = held = false;
      if (down) { active = true; start = now; }
      return tap ? Tap : None;
    }
    if (down) {
      if (!active) { active = true; start = now; }
      releasing = false;
      if (!held && now-start >= 5000) {
        held = true;
        return Hold;
      }
    } else if (active && !releasing) {
      releasing = true;
      up = now;
    }
    return None;
  }
};
