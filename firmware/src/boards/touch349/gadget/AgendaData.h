#pragma once
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <esp_crc.h>

namespace agenda {
constexpr int capacity = 16;
struct Item {
  char when[17];  // YYYY-MM-DDTHH:MM, Central European civil time
  char title[39];
};
struct Book {
  uint32_t version, generation, count;
  Item rows[capacity];
  uint32_t crc;
};
static_assert(sizeof(Book) == 912);

inline int days(int year, int month, int day)
{
  static constexpr int start[] = {0,31,59,90,120,151,181,212,243,273,304,334};
  return (year-1970)*365 + (year-1969)/4 + start[month-1] + day-1 +
         (month > 2 && year%4 == 0);
}

// Current EU rule. Exclude both missing and repeated civil hours, so a
// string sort is also an instant sort. No process-global TZ changes.
inline int64_t instant(const char *s)
{
  for (int i = 0; i < 16; ++i) {
    char sep = i == 4 || i == 7 ? '-' : i == 10 ? 'T' : i == 13 ? ':' : 0;
    if (sep ? s[i] != sep : s[i] < '0' || s[i] > '9') return -1;
  }
  auto pair = [s](int i) { return 10*(s[i]-'0') + s[i+1]-'0'; };
  int y = pair(0)*100 + pair(2), m = pair(5), d = pair(8), h = pair(11), mm = pair(14);
  if (s[16] || y < 2026 || y > 2099 || m < 1 || m > 12 || d < 1 || h > 23 || mm > 59) return -1;
  int today = days(y,m,d);
  if (today >= (m == 12 ? days(y+1,1,1) : days(y,m+1,1))) return -1;
  auto sunday = [y](int month) {
    int last = days(y,month,31);
    return last - (last+4)%7;
  };
  int spring = sunday(3), autumn = sunday(10);
  if ((today == spring || today == autumn) && h == 2) return -1;
  bool summer = (today > spring || (today == spring && h >= 3)) &&
                (today < autumn || (today == autumn && h < 2));
  return ((int64_t(today)*24 + h - (summer ? 2 : 1))*60 + mm)*60;
}

// A build-seeded local RTC is not a UTC reference. Keep every row
// accessible until SNTP has established an instant on this boot.
inline unsigned firstVisible(const Book &book, int64_t now)
{
  unsigned i = 0;
  while (i < book.count && instant(book.rows[i].when) + 60 <= now) ++i;
  return i;
}

inline bool valid(const Item &item)
{
  if (instant(item.when) < 0 || !item.title[0] || item.title[38]) return false;
  bool visible = false;
  for (const char *p = item.title; *p; ++p) {
    if (*p < 32 || *p > 126) return false;
    visible |= *p != ' ';
  }
  return visible;
}

inline uint32_t checksum(const Book &b)
{
  return esp_crc32_le(0, reinterpret_cast<const uint8_t *>(&b), sizeof(b)-4);
}

enum class Read { Missing, Invalid, Fault, Good };
inline Read load(const char *path, Book &b)
{
  FILE *f = fopen(path, "rb");
  if (!f) return errno == ENOENT ? Read::Missing : Read::Fault;
  // The leading version word is independent of the schema's size and CRC.
  size_t n = fread(&b.version, 1, sizeof(b.version), f);
  if (n == sizeof(b.version) && b.version != 1) {
    fclose(f);
    return Read::Fault;
  }
  if (n == sizeof(b.version)) {
    n += fread(reinterpret_cast<uint8_t *>(&b) + sizeof(b.version), 1, sizeof(b)-sizeof(b.version), f);
  }
  bool extra = fgetc(f) != EOF;
  bool failed = ferror(f);
  if (fclose(f) || failed) return Read::Fault;
  if (n != sizeof(b) || extra || b.crc != checksum(b)) return Read::Invalid;
  if (!b.generation || b.count > capacity) return Read::Invalid;
  for (unsigned i = 0; i < b.count; ++i) {
    if (!valid(b.rows[i]) || (i && strcmp(b.rows[i-1].when, b.rows[i].when) > 0)) return Read::Invalid;
  }
  return Read::Good;
}

struct Store {
  Book current, next, verify;
  int active = -1;
  bool opened = false, recovered = false, needsConsent = false;
  static const char *path(int i) { return i ? "/fs/agenda.b" : "/fs/agenda.a"; }

  bool open()
  {
    opened = recovered = needsConsent = false;
    active = -1;
    Read a = load(path(0), current), b = load(path(1), next);
    if (a == Read::Fault || b == Read::Fault) return false;
    if (a == Read::Missing && b == Read::Missing) { current = {}; opened = true; return true; }
    if (a != Read::Good && b != Read::Good) return false;
    if (a == Read::Good && b == Read::Good && current.generation == next.generation) return false;
    active = b == Read::Good && (a != Read::Good || next.generation > current.generation);
    if (active) current = next;
    // Even a lone generation one may predate a deletion. Never expose
    // that copy on screen or to the editor without physical consent.
    recovered = a != Read::Good || b != Read::Good;
    needsConsent = recovered;
    opened = true;
    return true;
  }

  bool publishBook(const Book &book, int dest)
  {
    constexpr const char *tmp = "/fs/agenda.tmp";
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(&book, 1, sizeof(book), f) == sizeof(book) && !fflush(f) && !fsync(fileno(f));
    if (fclose(f) || !ok || load(tmp, verify) != Read::Good || memcmp(&book, &verify, sizeof(book))) return false;
    return rename(tmp, path(dest)) == 0;
  }

  // index == count appends. A null replacement deletes.
  bool change(unsigned index, const Item *replacement)
  {
    if (!opened || needsConsent || index > current.count || (index == current.count && (!replacement || index >= capacity)) ||
        (replacement && !valid(*replacement)) || current.generation == UINT32_MAX) return false;
    // Keep an empty baseline so both slots exist after the first save.
    if (active < 0) {
      next = {};
      next.version = next.generation = 1;
      next.crc = checksum(next);
      if (!publishBook(next, 0)) return false;
      current = next;
      active = 0;
    }
    next = current;
    if (index < next.count) {
      --next.count;
      for (unsigned i = index; i < next.count; ++i) next.rows[i] = next.rows[i+1];
      next.rows[next.count] = {};
    }
    if (replacement) {
      unsigned i = next.count++;
      while (i && strcmp(next.rows[i-1].when, replacement->when) > 0) {
        next.rows[i] = next.rows[i-1];
        --i;
      }
      next.rows[i] = *replacement;
    }
    next.version = 1;
    ++next.generation;
    next.crc = checksum(next);
    int dest = active == 0 ? 1 : 0;
    if (!publishBook(next, dest)) return false;
    active = dest;
    current = next;
    recovered = false;
    return true;
  }
};
}
