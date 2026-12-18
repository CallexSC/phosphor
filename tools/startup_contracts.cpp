// Exercise the real startup renderer and settings handlers against bounded peripherals.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#define BOARD_TOUCH349
#define FW_VERSION "host-test"
enum class Mode { Clock, Settings };
struct { Mode mode; bool dirty; std::string name; } state;
uint32_t now;
uint32_t millis() { return now; }
bool hardware;
constexpr int ESP_OK=0, MALLOC_CAP_INTERNAL=1, MALLOC_CAP_8BIT=2;
int esp_flash_get_physical_size(void*,uint32_t *p) { *p=16777216; return hardware ? ESP_OK : -1; }
unsigned heap_caps_get_total_size(int) { return 200*1024; }
unsigned heap_caps_get_free_size(int) { return 100*1024; }
struct {
  unsigned getPsramSize() { return hardware ? 8388608 : 0; }
  const char *getChipModel() { return "TEST"; }
  unsigned getChipCores() { return 2; }
  unsigned getCpuFreqMHz() { return 123; }
} ESP;
namespace vfd {
constexpr int W=640, LIT=1, DIM=2, GHOST=3, BG=0;
using Ink=int;
constexpr Ink LIT_INK=1, DIM_INK=2, HOT_INK=3;
std::string screen;
void clear() { screen.clear(); }
int textWidth(const char*s,int p) { return int(strlen(s))*6*p; }
void rect(int x,int y,int w,int h,int) { assert(x>=0 && y>=0 && x+w<=640 && y+h<=172); }
void text(const char*s,int x,int y,int p,Ink ink) {
  rect(x,y,textWidth(s,p),7*p,ink);
  screen+=s;
}
}
void openPrefs() {}
struct {
  uint8_t saved;
  bool fail;
  uint8_t getUChar(const char*,int) { return saved; }
  int putUChar(const char*,uint8_t v) { if(fail)return 0; saved=v; return 1; }
} prefs;
// PRODUCTION
bool saw(const char *s) { return vfd::screen.find(s)!=std::string::npos; }
int main() {
  using namespace startup;
  for (int i=0;i<256;++i) {
    prefs.saved=i;
    assert(SettingsUi_Startup()==(i<16 ? i : 0));
  }
  startupTap(12); assert(SettingsUi_Startup()==System);
  startupTap(60); startupTap(100); assert(SettingsUi_Startup()==(System|Static|Anonymous));
  prefs.fail=true; startupTap(12); assert(startupError && style(startupOptions)==System);
  prefs.fail=false; startupTap(12); assert(style(SettingsUi_Startup())==Kidd);
  state.mode=Mode::Settings;
  startupTap(145); assert(active()); draw(); assert(saw("INFORMATION IS FREE"));
  assert(cancel() && !cancel());
  begin(Kidd,true);begin(255,true);assert(!active());
  startupTap(12); assert(style(SettingsUi_Startup())==None);
  startupTap(12); assert(style(SettingsUi_Startup())==Classic);
  state.mode=Mode::Clock;
  state.name=std::string(64,'x');
  for(int value=0;value<16;++value) {
    now=UINT32_MAX-400;
    begin(value,false);
    assert(active()==custom(value));
    if(!active())continue;
    auto start=now;
    for(unsigned t=0;t<duration;t+=50) {
      now=start+t;tick(false);assert(active());draw();
      if(value & Anonymous)assert(!saw("xxx"));
    }
    if(!(value & Anonymous))assert(saw("xxx..."));
    now=start+duration;tick(false);assert(!active());
  }
  state.name.clear();
  begin(System|Static,false);draw();assert(saw("N/A") && !saw("WELCOME"));
  hardware=true;begin(System|Static,false);draw();
  assert(saw("16384 KiB") && saw("8192 KiB") && saw("123 MHz") && saw(FW_VERSION));
  tick(true);assert(!active());
  begin(Kidd,false);state.mode=Mode::Settings;tick(false);assert(!active());
  puts("Startup timing, text bounds, optional memory, skip, preview and settings passed.");
}
