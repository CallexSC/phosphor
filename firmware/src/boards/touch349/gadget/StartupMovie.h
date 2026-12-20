#pragma once
#include <stdint.h>
#include <string.h>
#include <esp_crc.h>

// PLZ1: 48-byte little-endian header including 16 RGB565 colours, then
// (offset, bytes, milliseconds, delta) records, LZW streams and a CRC32.
namespace startup {
namespace moviefile {
constexpr unsigned pixels = 640 * 172;
inline uint16_t u16(const uint8_t *p) { return p[0] | (p[1] << 8); }
inline uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t(u16(p+2)) << 16); }

struct Dictionary {
  uint16_t length[4096], prefix[4096];
  uint8_t suffix[4096];
};

// The validation pass needs only phrase lengths. Rendering unwinds phrases
// backwards directly into the canvas, leaving transparent delta pixels intact.
inline bool expand(const uint8_t *src, unsigned size, bool delta, const uint16_t *palette,
                   Dictionary &d, uint16_t *dst)
{
  unsigned pos = 0, pending = 0, bits = 0, next = 32, width = 5, previous = 0;
  uint8_t first = 0;
  while (pos < pixels) {
    while (bits < width) {
      if (!size) return false;
      pending |= unsigned(*src++) << bits;
      --size;
      bits += 8;
    }
    const unsigned code = pending & ((1u << width) - 1);
    pending >>= width;
    bits -= width;
    const bool initial = width == 5;
    if ((code < 32 && code > (delta ? 16u : 15u)) || code > next) return false;
    unsigned n = 1;
    if (!initial) {
      // A reference to the phrase being added means previous + its first symbol.
      d.length[next] = previous < 32 ? 2 : d.length[previous] + 1;
      if (code >= 32) n = d.length[code];
    }
    if (n > pixels - pos) return false;
    pos += n;
    if (dst) {
      if (!initial) {
        d.prefix[next] = previous;
        d.suffix[next] = first;
      }
      unsigned k = code, at = pos;
      while (k >= 32) {
        const unsigned color = d.suffix[k];
        --at;
        if (color != 16) dst[at] = palette[color];
        k = d.prefix[k];
      }
      first = k;
      if (first != 16) dst[at-1] = palette[first];
      if (!initial) d.suffix[next] = first;
    }
    previous = code;
    if (initial) width = 6;
    else if (++next == 4096) { next = 32; width = 5; }
    else if (next == (1u << width)) ++width;
  }
  return !size && !pending;
}

struct Movie {
  const uint8_t *data;
  uint32_t size;
  const uint8_t *entry(unsigned i) const { return data + 48 + i*12; }
  unsigned count() const { return u16(data+8); }
  unsigned still() const { return u16(data+10); }
  unsigned duration() const { return u32(data+12); }
  bool delta(unsigned i) const { return u16(entry(i)+10) != 0; }

  bool valid(Dictionary &d) const {
    if (!data || size < 64 || size > 524288 || memcmp(data,"PLZ1",4) ||
        u16(data+4) != 640 || u16(data+6) != 172 || count() > 128 ||
        still() >= count() || duration() > 60000 ||
        esp_crc32_le(0,data,size-4) != u32(data+size-4)) return false;
    unsigned offset = 48 + count()*12, total = 0, depth = 0;
    if (offset > size-4) return false;
    for (unsigned i = 0; i < count(); ++i) {
      const auto *e = entry(i);
      unsigned bytes = u32(e+4), ms = u16(e+8), flag = u16(e+10);
      if (u32(e) != offset || bytes > size-4-offset || !ms || ms > 5000 ||
          flag > 1 || (!i && flag)) return false;
      depth = flag ? depth+1 : 0;
      if (depth > 3 || !expand(data+offset, bytes, flag, nullptr, d, nullptr)) return false;
      offset += bytes;
      total += ms;
    }
    return offset == size-4 && total == duration();
  }

  unsigned frameAt(unsigned ms) const {
    for (unsigned i = 0; i < count(); ++i) {
      unsigned delay = u16(entry(i)+8);
      if (ms < delay) return i;
      ms -= delay;
    }
    return count();
  }

  bool draw(unsigned target, int previous, Dictionary &d, uint16_t *dst) const {
    if (!dst || target >= count()) return false;
    unsigned start = target;
    while (start && delta(start) && int(start)-1 != previous) --start;
    uint16_t colors[16];
    memcpy(colors, data+16, sizeof(colors));
    for (unsigned i = start; i <= target; ++i) {
      const auto *e = entry(i);
      if (!expand(data+u32(e), u32(e+4), delta(i), colors, d, dst)) return false;
    }
    return true;
  }
};
}
}
