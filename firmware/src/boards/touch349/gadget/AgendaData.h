#pragma once
#include "StorageRevision.h"
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <esp_crc.h>
#include "../../../hw/CivilTime.h"

namespace agenda {
constexpr int capacity = 16;
struct Item {
  char when[17];  // YYYY-MM-DDTHH:MM, device-local civil time
  char title[39];
};
struct Book {
  uint32_t version, generation, count;
  Item rows[capacity];
  uint32_t crc;
};
static_assert(sizeof(Book) == 912);

// On-disk validation must never depend on the current timezone.
inline int64_t instant(const char *s, bool calendarOnly = false)
{
  for (int i = 0; i < 16; ++i) {
    char sep = i == 4 || i == 7 ? '-' : i == 10 ? 'T' : i == 13 ? ':' : 0;
    if (sep ? s[i] != sep : s[i] < '0' || s[i] > '9') return -1;
  }
  auto pair = [s](int i) { return 10*(s[i]-'0') + s[i+1]-'0'; };
  int y = pair(0)*100 + pair(2), m = pair(5), d = pair(8), h = pair(11), mm = pair(14);
  if (s[16] || y < 2026 || y > 2099 || m < 1 || m > 12 || d < 1 || h > 23 || mm > 59) return -1;
  if (calendarOnly) return rtcCalendar::seconds(y,m,d,h,mm,0);
  auto choices = civil::resolve(y,m,d,h,mm);
  return choices.count == 1 ? choices.utc[0] : -1;
}

// A changed zone may place a previously valid entry in a gap or fold.
// Keep all rows accessible until the conflict has been resolved.
inline unsigned firstVisible(const Book &book, int64_t now, bool *conflict = nullptr)
{
  unsigned first = 0;
  if (conflict) *conflict = false;
  for (unsigned i=0; i<book.count; ++i) {
    auto utc = instant(book.rows[i].when);
    if (utc < 0) {
      if (conflict) *conflict = true;
      return 0;
    }
    if (utc+60 <= now) ++first;
  }
  return first;
}

inline bool valid(const Item &item)
{
  if (instant(item.when, true) < 0 || !item.title[0] || item.title[38]) return false;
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
    storageRevision::Write change;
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
        (replacement && (!valid(*replacement) || instant(replacement->when)<0)) || current.generation == UINT32_MAX) return false;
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
