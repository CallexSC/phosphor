// Offline SDK adapters for the production SNTP hook and loop owner.
#include <ctime>
namespace clockTest {
struct timeval { time_t tv_sec; long tv_usec; };
time_t wall = 0, rtc = -1;
int64_t elapsed = 0;
bool failRTC = false, failNVS = false;
time_t time(void *) { return wall; }
int settimeofday(timeval *tv, void *) { wall = tv->tv_sec; return 0; }
int64_t esp_timer_get_time() { return elapsed; }
struct { bool dirty; } state;
struct {
  uint32_t value = 0;
  uint32_t getUInt(const char *, uint32_t) { return value; }
  int putUInt(const char *, uint32_t n) { if (failNVS) return 0; value=n; return 4; }
} prefs;
struct Board {
  bool saveClock(time_t t) { if (failRTC) return false; rtc=t; return true; }
} device;
Board &board() { return device; }
int64_t Rtc_Read() { return rtc; }
enum class DiagEvent { TimeSync, RtcFail };
void Diag_Event(DiagEvent) {}
// CLOCK
void run()
{
  rtc=1767225600;
  boot();
  assert(!Clock_Usable());
  assert(Clock_Manual(rtc) && !Net_ClockSynced() && retained);
  source=Source::Unset;
  boot();
  assert(source==Source::RTC && Clock_Usable());
  timeval bad{0,0}, ahead{1806195600,0}, back{1767225600,0};
  sntp_sync_time(&bad);
  syncTime();
  assert(wall==rtc && source==Source::RTC);
  sntp_sync_time(&ahead);
  elapsed=2000000;
  syncTime();
  assert(Net_ClockSynced() && wall==1806195602 && rtc==wall);
  failRTC=true;
  sntp_sync_time(&back);
  syncTime();
  assert(Net_ClockSynced() && wall==1767225600 && !retained && !prefs.value);
  failRTC=false;
  failNVS=true;
  assert(Clock_Manual(wall) && !retained);
  failNVS=false;
  assert(Clock_Manual(wall) && retained);
  assert(Clock_Forget());
  sntp_sync_time(&ahead);
  syncTime();
  assert(!Clock_Usable() && !prefs.value);
}
}
