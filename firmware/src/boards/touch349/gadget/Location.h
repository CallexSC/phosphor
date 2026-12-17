#pragma once
#include <stdlib.h>
#include <math.h>

namespace location {
inline bool number(const char *s, float limit, float &out)
{
  if (!s || !*s) return false;
  const char *p = s;
  if (*p == '-' || *p == '+') ++p;
  bool digit = false, dot = false;
  for (; *p; ++p) {
    if (*p >= '0' && *p <= '9') digit = true;
    else if (!dot && *p == '.') dot = true;
    else return false;
  }
  if (!digit || p-s > 20) return false;
  double value = strtod(s, nullptr);
  if (!isfinite(value) || fabs(value) > limit) return false;
  out = float(value);
  return true;
}
}
