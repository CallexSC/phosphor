#pragma once
#include <stdint.h>

namespace startup {
// Low two bits select a style. Opt-out flags leave the default byte zero.
enum Style : uint8_t { Classic, System, Kidd, None };
constexpr uint8_t Static = 4, Anonymous = 8;
constexpr uint8_t checked(uint8_t raw) { return raw < 16 ? raw : 0; }
constexpr Style style(uint8_t raw) { return Style(checked(raw) & 3); }
constexpr bool custom(uint8_t raw) { return style(raw) == System || style(raw) == Kidd; }
constexpr uint32_t duration = 2200;
constexpr bool expired(uint32_t now, uint32_t start) { return now-start >= duration; }
enum class Phase { Scan, Flag, Deck, Welcome };
constexpr Phase phase(uint8_t raw, uint32_t ms)
{
  return raw & Static ? Phase::Deck : ms < 220 ? Phase::Scan : ms < 800 ? Phase::Flag :
         ms < 1500 || (raw & Anonymous) ? Phase::Deck : Phase::Welcome;
}
void begin(uint8_t raw, bool preview);
bool cancel();
void tick(bool interrupted);
bool active();
void draw();
}
