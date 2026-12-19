#pragma once

#include <stdint.h>
#include "../../../core/state.h"

namespace saver {
// Stable wire bits, independent of Mode ordinals, page visibility and list order.
struct Scene { uint8_t id; Mode page; };
constexpr Scene scenes[] = {
  {1, Mode::Aquarium}, {2, Mode::Snow}, {4, Mode::Fire}, {8, Mode::Sea},
  {16, Mode::Wave}, {32, Mode::Lava}, {64, Mode::Weather}
};
constexpr uint8_t all = 127;
constexpr uint8_t minutes[] = {1, 2, 5, 10, 15, 30, 60};
constexpr uint16_t seconds[] = {15, 30, 60, 120, 300, 600};
enum Kind : uint8_t { Single, Random, Cycle };

struct Config {
  bool enabled = false, selected = false;
  Kind kind = Single;
  uint8_t idle = 2, interval = 2, single = 2, mask = all;

  uint32_t encode() const {
    return 0x51000000u | (uint32_t(mask) << 17) | (uint32_t(single) << 10) |
           (interval << 7) | (idle << 4) | (kind << 2) | (selected << 1) | uint32_t(enabled);
  }
  static Config decode(uint32_t v) {
    Config c;
    c.enabled = v & 1;
    c.selected = v & 2;
    c.kind = Kind((v >> 2) & 3);
    c.idle = (v >> 4) & 7;
    c.interval = (v >> 7) & 7;
    c.single = (v >> 10) & 127;
    c.mask = (v >> 17) & 127;
    if (v != c.encode() || !c.mask || !c.single || (c.single & (c.single - 1)) ||
        c.kind > Cycle || c.idle >= sizeof(minutes) || c.interval >= sizeof(seconds)/sizeof(seconds[0])) return {};
    return c;
  }
};

inline Mode page(uint8_t id) {
  for (auto s : scenes) if (s.id == id) return s.page;
  return Mode::Clock;
}

struct Engine {
  Config config;
  uint32_t idleSince = 0, sceneSince = 0;
  uint8_t current = 0, previousRandom = 0;
  bool blocked = true;

  bool stop(uint32_t now) {
    idleSince = now;
    bool changed = current != 0;
    current = 0;
    return changed;
  }

  void start(uint32_t now, uint32_t entropy) {
    blocked = false;
    sceneSince = now;
    current = config.single;
    if (config.kind == Single) return;
    uint8_t pool = config.selected ? config.mask : all;
    if (config.kind == Random && (pool & ~previousRandom)) pool &= ~previousRandom;
    unsigned count = 0;
    for (auto s : scenes) if (pool & s.id) ++count;
    unsigned pick = config.kind == Random ? entropy % count : 0;
    for (auto s : scenes) {
      if ((pool & s.id) && pick-- == 0) {
        current = s.id;
        if (config.kind == Random) previousRandom = current;
        return;
      }
    }
  }

  bool tick(uint32_t now, bool inhibit, uint32_t (*entropy)()) {
    if (inhibit || blocked) {
      blocked = inhibit;
      return stop(now);
    }
    if (!current) {
      if (!config.enabled || now - idleSince < minutes[config.idle] * 60000u) return false;
      start(now, config.kind == Random ? entropy() : 0);
      return true;
    }
    if (config.kind != Cycle || now - sceneSince < seconds[config.interval] * 1000u) return false;
    sceneSince = now;
    uint8_t pool = config.selected ? config.mask : all;
    uint8_t next = 0;
    bool after = false;
    for (auto s : scenes) {
      if ((pool & s.id) && (!next || after)) {
        next = s.id;
        if (after) break;
      }
      if (s.id == current) after = true;
    }
    if (next == current) return false;
    current = next;
    return true;
  }
};
extern Engine engine;
}

const char *SaverName(uint8_t id);
void SaverPreview();
