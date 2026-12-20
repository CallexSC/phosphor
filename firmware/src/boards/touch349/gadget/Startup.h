#pragma once
#include <stdint.h>

namespace startup {
// Preserve all 16 legacy bytes. Bit 4 extends the style independently of flags.
enum Style : uint8_t { Classic, System, Kidd, None, Crash, Cereal };
constexpr uint8_t Static = 4, Anonymous = 8;
constexpr uint8_t checked(uint8_t raw) { return raw < 16 || (raw < 32 && !(raw & 2)) ? raw : 0; }
constexpr Style style(uint8_t raw) { return Style((checked(raw) & 3) + ((checked(raw) & 16) >> 2)); }
constexpr bool movie(uint8_t raw) { return style(raw) >= Crash; }
constexpr bool custom(uint8_t raw) { return movie(raw) || style(raw) == System || style(raw) == Kidd; }
uint8_t next(uint8_t raw);
bool available(uint8_t raw);
uint32_t interval();
constexpr uint32_t scanEnd = 2000;
constexpr uint32_t duration(uint8_t raw) {
  if (movie(raw) && !(raw & Static)) return style(raw) == Crash ? 4330 : 2080;
  return style(raw) == Kidd && !(raw & Static) ? scanEnd + 3000 : 2200;
}
enum class Phase { Scan, Deck, Welcome };
constexpr Phase phase(uint8_t raw, uint32_t ms)
{
  return raw & Static ? Phase::Deck : ms < scanEnd ? Phase::Scan : Phase::Welcome;
}
void begin(uint8_t raw, bool preview);
bool cancel();
void tick(bool interrupted);
bool active();
void draw();
}
