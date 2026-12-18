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
int ghostBars, litBars, frames;
void clear() {
  screen.clear();
  ghostBars = litBars = 0;
  ++frames;
}
int textWidth(const char*s,int p) { return int(strlen(s))*6*p; }
void rect(int x,int y,int w,int h,int ink) {
  assert(x>=0 && y>=0 && x+w<=640 && y+h<=172);
  if(w==7 && y+h/2==86) {
    ghostBars += ink==GHOST;
    litBars += ink==LIT;
  }
}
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
// Inspect production drawing calls, including the unlit sweep at elapsed zero.
void checkFirstFrame(uint8_t raw, bool preview, uint32_t request, uint32_t wait) {
  using namespace startup;
  state.mode = preview ? Mode::Settings : Mode::Clock;
  now = request;
  begin(raw, preview);
  now += wait;
  tick(false);
  assert(active());
  draw();
  const uint32_t first = now;
  if (raw == Kidd) {
    assert(vfd::ghostBars == 60 && !vfd::litBars && vfd::screen.empty());
    now = first+1; tick(false); draw();
    assert(vfd::litBars == 1 && vfd::ghostBars == 59);
    now = first+220; tick(false); draw();
    assert(saw("K I D D") && !saw("MD-349"));
    now = first+800; tick(false); draw();
    assert(saw("DIGITAL AUDIO SYSTEM"));
    now = first+1500; tick(false); draw();
    assert(saw("WELCOME ABOARD"));
  } else if (raw == System) {
    assert(saw("PHOSPHOR SYSTEM") && saw("123 MHz") && !saw("INTERNAL HEAP") && !saw(FW_VERSION));
    now = first+120; tick(false); draw();
    assert(saw("INTERNAL HEAP") && !saw("PSRAM HEAP"));
  } else if (raw == (Kidd|Static)) {
    assert(saw("DIGITAL AUDIO SYSTEM"));
  } else {
    assert(saw("INTERNAL HEAP") && saw(FW_VERSION));
  }
  now = first+2199; tick(false); assert(active()); draw();
  now = first+2200; tick(false); assert(!active());
}

void checkCancellation() {
  using namespace startup;
  for (bool rendered : {false,true}) {
    for (bool preview : {false,true}) {
      state.mode = preview ? Mode::Settings : Mode::Clock;
      begin(Kidd,preview);
      if (rendered) draw();
      int frames = vfd::frames;
      assert(cancel() && !cancel()); // touch, display-off or shutdown
      draw(); assert(vfd::frames == frames);
      begin(System,preview);
      if (rendered) draw();
      tick(true); // alarm, timer, setup or priority prompt
      assert(!active());
      begin(Kidd,preview);
      if (rendered) draw();
      state.mode = preview ? Mode::Clock : Mode::Settings;
      tick(false); assert(!active());
      checkFirstFrame(Kidd,preview,now,10000);
    }
  }
}

int main() {
  using namespace startup;
  for (unsigned wait : {0u,850u,2300u,10000u}) {
    for (bool preview : {false,true}) {
      for (int raw : {int(Kidd),int(System),Kidd|Static,System|Static})
        checkFirstFrame(raw,preview,17,wait);
    }
  }
  checkFirstFrame(Kidd,false,UINT32_MAX-849,850); // first draw exactly at zero
  checkFirstFrame(Kidd,true,UINT32_MAX-900,850); // wraps during the sweep
  checkCancellation();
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
