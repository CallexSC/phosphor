#pragma once
namespace touchKeys {
constexpr char keys[][34] = {
  "qwertyuiop-""asdfghjkl_.""zxcvbnm@,?!",
  "QWERTYUIOP-""ASDFGHJKL_.""ZXCVBNM@,?!",
  "1234567890.""!@#$%^&*()-""=+_[]{}<>:;",
  "~\x60|\\/'\"?,:;""[]{}()<>^%&""!@#$*_-+=.,"
};

inline char at(int layout, int x, int y)
{
  if (x < 1 || x >= 639 || y < 32 || y >= 134) return 0;
  return keys[layout][(y - 32) / 34 * 11 + (x - 1) / 58];
}
}
