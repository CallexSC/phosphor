#pragma once
#include <stdint.h>

namespace startup {
// Style 2 now maps to Classic with its option flags. Bit 4 extends the style independently of flags.
enum Style : uint8_t { Classic, System, None = 3, Crash, Cereal };
constexpr uint8_t Static = 4, Anonymous = 8;
constexpr uint8_t checked(uint8_t raw)
{
  if (raw < 16) return (raw & 3) == 2 ? raw & 12 : raw;
  return raw < 32 && !(raw & 2) ? raw : 0;
}
constexpr Style style(uint8_t raw) { return Style((checked(raw) & 3) + ((checked(raw) & 16) >> 2)); }
constexpr bool movie(uint8_t raw) { return style(raw) >= Crash; }
constexpr bool custom(uint8_t raw) { return movie(raw) || style(raw) == System; }
uint8_t next(uint8_t raw);
bool available(uint8_t raw);
bool unchanged();
uint32_t interval();
struct Counts {
  uint32_t allocated, released, failed, invalid;
};
Counts counts();
void begin(uint8_t raw, bool preview);
bool cancel();
void tick(bool interrupted);
bool active();
void draw();
}
