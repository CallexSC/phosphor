#pragma once
#include <time.h>
#include "RtcCalendar.h"

namespace civil {
struct Choices {
  int count = 0;
  time_t utc[2]{};
};

// Probe both sides of the transition. Round-trip each candidate instead
// of allowing mktime to normalize a skipped hour or pick an overlap.
inline Choices resolve(int y,int m,int d,int hour,int minute)
{
  Choices out;
  int64_t wall = rtcCalendar::seconds(y,m,d,hour,minute,0);
  if (wall < 0) return out;
  for (int side = -1; side <= 1; side += 2) {
    time_t probe = wall + side*86400;
    struct tm t{};
    if (!localtime_r(&probe, &t)) continue;
    struct tm base{};
    if (!gmtime_r(&probe, &base)) continue;
    int delta = (t.tm_hour*60 + t.tm_min - hour*60 - minute)*60;
    if (t.tm_mday != base.tm_mday) delta += delta < 0 ? 86400 : -86400;
    time_t utc = wall - delta;
    if (!rtcCalendar::supported(utc) || !localtime_r(&utc, &t) ||
        t.tm_year+1900 != y || t.tm_mon+1 != m || t.tm_mday != d ||
        t.tm_hour != hour || t.tm_min != minute || (out.count && utc == out.utc[0])) continue;
    out.utc[out.count++] = utc;
  }
  return out;
}
}
