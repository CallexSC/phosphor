#pragma once
#include <stdint.h>
#include <esp_random.h>

namespace radioDancers {
// Stable ui/dancers IDs. Only the display task owns the selection and cache.
enum Style : uint8_t { Classic=0, Men=1, Women=2, Random=3, Slay=4, Cat=5, Count };
inline Style decode(uint32_t value) { return value < Count ? Style(value) : Classic; }
struct Selection {
  Style saved = Classic, pick = Classic;
  uint32_t session = 0;
  bool picked = false;

  void set(Style next) {
    if (saved != next) picked = false;
    saved = next;
  }
  Style active(bool on, uint32_t serial) {
    if (saved != Random) return saved;
    if (!on) return Classic;
    if (!picked || session != serial) {
      session = serial;
      pick = Style(esp_random() % 3);
      picked = true;
    }
    return pick;
  }
};
inline Selection selection;
}
