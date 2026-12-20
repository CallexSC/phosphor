#pragma once
#include <stdint.h>
#include "../BootButton.h"

namespace displayAccess {
constexpr uint16_t delays[] = {30,60,120,300,600,900,1800};
struct Options {
  bool automatic = false, button = true;
  uint8_t delayIndex = 3;

  uint32_t encode() const { return 0x1300u | (delayIndex << 2) | (button << 1) | uint32_t(automatic); }
  static Options decode(uint32_t value)
  {
    if ((value & ~31u) != 0x1300u || (value & 31u) >= 28) return {};
    return {bool(value & 1), bool(value & 2), uint8_t((value >> 2) & 7)};
  }
};

enum Context { Normal, Dark, Locked, Level, Alert, Starting };
enum Action { Nothing, Sleep, Wake, Unlock, Adjust, Dismiss, Acknowledge };

struct Control {
  Options options;
  bool locked = false, level = false, dragging = false, adjusting = false;
  bool alerting = false, restoreDark = false;
  uint32_t activity = 0, released = 0;
  int start = 0, offset = 0, preview = 0;

  void cancel()
  {
    dragging = adjusting = false;
    offset = 0;
  }

  Context context(bool lit, bool alert, bool starting) const
  {
    return alert ? Alert : !lit ? Dark : locked ? Locked : level ? Level : starting ? Starting : Normal;
  }

  Action button(BootButton::Event e, Context c) const
  {
    if (!e) return Nothing;
    if (c == Alert) return Acknowledge;
    if (e == BootButton::Double)
      return c == Dark || c == Locked ? (options.button ? Unlock : c == Dark ? Wake : Nothing) : Nothing;
    if (c == Dark) return Wake;
    if (e == BootButton::Hold) return c == Normal ? Adjust : Nothing;
    return c == Level ? Dismiss : Sleep;
  }

  bool due(uint32_t now) const
  {
    return !locked && options.automatic && now-activity >= 1000u*delays[options.delayIndex];
  }

  int position(uint32_t now) const
  {
    uint32_t dt = now-released;
    return dragging ? offset : dt >= 180 ? 0 : offset*int(180-dt)/180;
  }

  bool slide(bool down, bool first, int x, int y, uint32_t now)
  {
    if (first) {
      dragging = x >= 18 && x <= 128 && y >= 67 && y <= 139;
      start = x;
      offset = 0;
    }
    if (!dragging) return false;
    if (down && y >= 51 && y <= 151 && x >= start-25) {
      offset = x > start+490 ? 490 : x < start ? 0 : x-start;
      return false;
    }
    dragging = false;
    released = now;
    return !down && offset >= 415;
  }
};
inline Control ui;
} // namespace displayAccess
