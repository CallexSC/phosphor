#pragma once
#include <Arduino.h>

// Main loop only. Keep the same unsigned time domain for every Play callback.
namespace gameTime {
inline uint32_t excluded, stoppedAt, generation;
inline bool paused;
inline void display(bool on) {
  if (on == !paused) return;
  uint32_t t = millis();
  if (on) {
    excluded += t - stoppedAt;
    ++generation;
  } else stoppedAt = t;
  paused = !on;
}
inline uint32_t now() {
  return (paused ? stoppedAt : millis()) - excluded;
}
}
