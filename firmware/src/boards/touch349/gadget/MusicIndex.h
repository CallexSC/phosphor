#pragma once
#include <stdint.h>
#include <string.h>

// Fixed-width little-endian v1. The leaf of the canonical path is the
// display filename. CRC guards accidental damage, never authenticity.
namespace music {
constexpr int Path = 240, Depth = 8, Page = 64, Limit = 10000;
struct Record {
  char path[Path];
  uint32_t size, modified, format, crc;
};
struct Header {
  uint32_t magic, version, bytes, serial, count, checksum, skipped, crc;
};
static_assert(sizeof(Record) == 256 && sizeof(Header) == 32);

inline uint32_t hash(const void *p, size_t n, uint32_t seed = 0)
{
  return esp_crc32_le(seed, static_cast<const uint8_t *>(p), n);
}

inline bool valid(const Header &h, uint64_t length)
{
  return h.magic == 0x31444850 && h.version == 1 && h.bytes == sizeof(Record) &&
         h.serial && h.count <= Limit && h.skipped <= 50000 &&
         length == sizeof(h) + h.count * sizeof(Record) && h.crc == hash(&h, sizeof(h)-4);
}

inline bool segment(const char *s, size_t n)
{
  if (!n || s[0] == '.' || s[n-1] == '.' || s[n-1] == ' ' ||
      (n == 8 && !strncasecmp(s,"Phosphor",8)) ||
      (n == 25 && !strncasecmp(s,"System Volume Information",25)) ||
      (n == 12 && !strncasecmp(s,"$RECYCLE.BIN",12))) return false;
  const auto *p = reinterpret_cast<const unsigned char *>(s);
  while (n) {
    unsigned c = *p++; --n;
    if (c < 128) {
      if (c < 32 || c == 127 || strchr("/\\:\"<>|?*", c)) return false;
      continue;
    }
    if (c < 194 || c > 244) return false;
    size_t tail = c < 224 ? 1 : c < 240 ? 2 : 3;
    if (tail > n || (c == 224 && *p < 160) || (c == 237 && *p >= 160) ||
        (c == 240 && *p < 144) || (c == 244 && *p >= 144)) return false;
    n -= tail;
    while (tail--) if ((*p++ & 192) != 128) return false;
  }
  return true;
}

inline uint32_t codec(const char *name)
{
  const char *ext = strrchr(name, '.');
  if (!ext) return 0;
  return !strcasecmp(ext,".mp3") ? 1 : !strcasecmp(ext,".aac") ? 2 :
         !strcasecmp(ext,".m4a") ? 3 : !strcasecmp(ext,".wav") ? 4 : 0;
}

inline bool valid(const Record &r)
{
  if (!memchr(r.path, 0, Path) || r.path[0] != '/' || !r.format ||
      r.crc != hash(&r, sizeof(r)-4)) return false;
  const char *p = r.path + 1;
  for (int i=0; i<=Depth; ++i) {
    const char *end = strchr(p, '/');
    if (!segment(p, end ? size_t(end-p) : strlen(p))) return false;
    if (!end) return r.format == codec(p);
    p = end + 1;
  }
  return false;
}

inline int compare(const Record &a, const Record &b)
{
  if (!a.format != !b.format) return a.format ? 1 : -1;
  const char *left = strrchr(a.path,'/')+1, *right = strrchr(b.path,'/')+1;
  const char *x = left, *y = right;
  size_t i = strspn(x,"0123456789"), j = strspn(y,"0123456789");
  if (i && j) {
    while (i && *x == '0') { ++x; --i; }
    while (j && *y == '0') { ++y; --j; }
    if (i != j) return i < j ? -1 : 1;
    int result = memcmp(x,y,i);
    if (result) return result;
  }
  // Use the leaf for both numeric and lexical comparisons. Mixing leaf
  // numbers with full-path lexical ordering can create a cycle.
  int result = strcasecmp(left,right);
  return result ? result : strcmp(a.path,b.path);
}
}
