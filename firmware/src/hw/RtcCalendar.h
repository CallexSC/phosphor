#pragma once
#include <stdint.h>

// PCF85063 registers 0..10. Legacy offset helpers only classify old metadata.
namespace rtcCalendar {
inline int64_t seconds(int y,int m,int d,int h,int min,int s)
{
  constexpr int before[] = {0,31,59,90,120,151,181,212,243,273,304,334};
  constexpr int length[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (y < 2024 || y > 2099 || m < 1 || m > 12 || d < 1 ||
      d > length[m-1]+(m==2 && y%4==0) || h < 0 || h > 23 ||
      min < 0 || min > 59 || s < 0 || s > 59) return -1;
  int days = (y-1970)*365 + (y-1969)/4 + before[m-1]+d-1 + (m>2 && y%4==0);
  return ((int64_t(days)*24+h)*60+min)*60+s;
}
inline int bcd(uint8_t v)
{
  return (v&15)>9 || (v>>4)>9 ? -1 : (v>>4)*10+(v&15);
}
inline int64_t decode(const uint8_t *r)
{
  if ((r[0]&0x32) || (r[4]&0x80)) return -1;  // STOP, soft reset, 12h or oscillator stop
  return seconds(2000+bcd(r[10]),bcd(r[9]),bcd(r[7]),bcd(r[6]),bcd(r[5]),bcd(r[4]));
}
constexpr uint8_t utcV2 = 0x5a;
inline bool supported(int64_t utc) { return utc >= 1704067200LL && utc < 4102444800LL; }
inline int64_t retained(const uint8_t *r, uint8_t marker = utcV2)
{
  int64_t utc = decode(r);
  return supported(utc) && r[3] == marker && r[8] == (utc/86400 + 4 + 3)%7 ? utc : -1;
}

template<class Read, class Write>
bool persist(int64_t utc, uint8_t *calendar, Read read, Write write)
{
  if (!supported(utc)) return false;
  uint8_t r[11]{}, mark[] = {3, 0};
  if (!write(mark, 2) || !read(r) || r[3] || !write(calendar, 8)) return false;
  auto verified = [&](uint8_t code) {
    if (!read(r)) return false;
    int64_t actual = retained(r, code);
    return actual == utc || actual == utc+1;
  };
  if (!verified(0)) return false;
  mark[1] = utcV2;
  return write(mark, 2) && verified(utcV2);
}

inline int offset(uint8_t tag)
{
  return tag >= 128 && tag <= 232 ? (int(tag)-176)*900 : 86400;
}
inline uint8_t tag(int offset)
{
  return offset >= -43200 && offset <= 50400 && offset%900 == 0 ? 176+offset/900 : 0;
}
}
