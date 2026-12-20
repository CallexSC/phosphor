// Exercise the real startup renderer and settings handlers against bounded peripherals.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>
#include <fstream>
#include <vector>
#define BOARD_TOUCH349
#define FW_VERSION "host-test"
enum class Mode { Clock, Settings };
struct Name : std::string {
  using std::string::operator=;
  bool reserve(size_t n) { std::string::reserve(n); return true; }
};
struct { Mode mode; bool dirty; Name name; } state;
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
constexpr int H=172;
uint16_t pixels[640*172];
uint16_t *canvas() { return pixels; }
constexpr int W=640, LIT=1, DIM=2, GHOST=3, BG=0;
using Ink=int;
constexpr Ink LIT_INK=1, DIM_INK=2, HOT_INK=3;
std::string screen;
int ghostBars, litBars, frames;
void clear() {
  memset(pixels,0,sizeof(pixels));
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
  bool fail, badRead;
  std::string stored;
  size_t putString(const char *key,const char *value) {
    assert(!strcmp(key,"name"));
    if(fail)return 0;
    stored=value; return stored.size();
  }
  std::string getString(const char *key,const char*) {
    assert(!strcmp(key,"name")); return badRead ? "" : stored;
  }
  uint8_t getUChar(const char*,int) { return saved; }
  int putUChar(const char*,uint8_t v) { if(fail)return 0; saved=v; return 1; }
} prefs;
// CRC
bool failAllocation;
void *ps_malloc(size_t n) { return failAllocation ? nullptr : malloc(n); }
namespace assets {
bool missing;
bool ok() { return !missing; }
std::vector<uint8_t> data[2];
const uint8_t *find(const char *name,uint32_t *size) {
  if(missing)return nullptr;
  auto &bytes=data[!strcmp(name,"cereal")];
  if(bytes.empty()) {
    std::ifstream input(name,std::ios::binary|std::ios::ate);
    assert(input);
    bytes.resize(size_t(input.tellg()));
    input.seekg(0);
    input.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
  }
  *size=uint32_t(bytes.size());
  return bytes.data();
}
}
// PRODUCTION
void movies() {
  using namespace startup;
  for(uint8_t raw : {16,17}) {
    assert(available(raw));
    auto &data=assets::data[raw-16];
    const auto good=data;
    failAllocation=true;assert(!available(raw));begin(raw,false);assert(!active());
    failAllocation=false;
    for(int test=0;test<16;test++) {
      data=good;
      switch(test) {
        case 0:data.resize(11);break;
        case 1:data.pop_back();break;
        case 2:data[16]^=1;break;
        case 3:data[0]^=1;break;
        case 4:data[4]^=1;break;
        case 5:data[8]=129;break;
        case 6:data[10]=255;break;
        case 7:data[12]^=1;break;
        case 8:data[48]^=1;break;
        case 9:memset(data.data()+52,255,4);break;
        case 10:memset(data.data()+56,0,2);break;
        case 11:data[58]=1;break;
        case 12:data[moviefile::u32(data.data()+48)]|=31;break;
        case 13:data[60]^=1;break;
        case 14:data[70]=2;break;
        case 15:memset(data.data()+52,0,4);break;
      }
      if(test>=3) {
        auto crc=esp_crc32_le(0,data.data(),data.size()-4);
        memcpy(data.data()+data.size()-4,&crc,4);
      }
      assert(!available(raw) && !available(raw|Static));
      begin(raw,true);assert(!active() && !workspace);
    }
    data=good;
    // A valid timing and still change must drive playback without code changes.
    data[56]+=10;
    data[68]-=10;
    data[10]=1;
    auto crc=esp_crc32_le(0,data.data(),data.size()-4);
    memcpy(data.data()+data.size()-4,&crc,4);
    state.mode=Mode::Clock;
    begin(raw,false);draw();now+=89;tick(false);assert(unchanged());
    ++now;tick(false);draw();assert(rendered==1);
    begin(raw|Static,false);draw();assert(rendered==1);cancel();
    data=good;
    std::vector<uint32_t> hashes;
    for(bool preview : {false,true}) {
      state.mode=preview ? Mode::Settings : Mode::Clock;
      now=UINT32_MAX-10050;
      begin(raw,preview);now+=10000;tick(false);assert(active());draw();
      assert(!interval());
      unsigned count=raw==16 ? 52 : 25;
      for(unsigned i=0;i<count;++i) {
        char name[16];
        snprintf(name,sizeof(name),"%s%02u",raw==16?"crash":"cereal",i);
        assert(active() && rendered==int(i) && unchanged());
        auto hash=esp_crc32_le(0,reinterpret_cast<uint8_t*>(vfd::pixels),sizeof(vfd::pixels));
        if(!preview)hashes.push_back(hash);
        else assert(hashes[i]==hash);
        if(!preview && std::getenv("PHOSPHOR_TEST_GIFS"))
          std::ofstream(std::string(name)+".raw",std::ios::binary).write(
            reinterpret_cast<char*>(vfd::pixels),sizeof(vfd::pixels));
        now+=(i%3==1?89:79);
        state.dirty=false;tick(false);assert(active() && !state.dirty);
        ++now;tick(false);assert(state.dirty && !unchanged());draw();
      }
      assert(!active());
      begin(raw,preview);assert(cancel());
      begin(raw,preview);tick(true);assert(!active());
      begin(raw,preview);draw();now+=500;draw();begin(raw,preview);draw();
      assert(rendered==0);
      unsigned elapsed=0;
      for(unsigned i=1;i<count;++i) {
        elapsed+=(i%3==2 ? 90 : 80);
        if(i%5 && i!=count-1)continue;
        now=started+elapsed;tick(false);draw();
        assert(rendered==int(i) && hashes[i]==esp_crc32_le(0,reinterpret_cast<uint8_t*>(vfd::pixels),sizeof(vfd::pixels)));
      }
      tick(true);assert(!active());
      begin(raw|Static,preview);draw();now+=2199;tick(false);assert(active());
      assert(rendered==int(count/2) && unchanged());
      assert(hashes[count/2]==esp_crc32_le(0,reinterpret_cast<uint8_t*>(vfd::pixels),sizeof(vfd::pixels)));
      ++now;tick(false);assert(!active() && !workspace);
      assets::missing=true;begin(raw,preview);assert(!active());
      assets::missing=false;begin(raw,preview);draw();
      assets::missing=true;now+=80;draw();assert(!active());assets::missing=false;
      assert(!workspace);
    }
  }
}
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
    now = first+1000; tick(false); draw(); assert(vfd::litBars == 30);
    now = first+1999; tick(false); draw(); assert(vfd::litBars == 60);
    for (unsigned t : {2000u,4999u}) {
      now = first+t; tick(false); draw();
      assert(saw("WELCOME ABOARD") && saw("K I D D") && !saw("MD-349") && !saw("DIGITAL AUDIO SYSTEM"));
    }
  } else if (raw == System) {
    assert(saw("PHOSPHOR SYSTEM") && saw("123 MHz") && !saw("INTERNAL HEAP") && !saw(FW_VERSION));
    now = first+120; tick(false); draw();
    assert(saw("INTERNAL HEAP") && !saw("PSRAM HEAP"));
  } else if (raw == (Kidd|Static)) {
    assert(saw("DIGITAL AUDIO SYSTEM"));
  } else {
    assert(saw("INTERNAL HEAP") && saw(FW_VERSION));
  }
  unsigned end = raw == Kidd ? 5000 : 2200;
  now = first+end-1; tick(false); assert(active()); draw();
  now = first+end; tick(false); assert(!active());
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
  state.name="old";
  assert(Net_SaveName(" ---!!") && state.name=="old");
  prefs.fail=true;
  assert(Net_SaveName("new") && state.name=="old");
  prefs.fail=false; prefs.badRead=true;
  assert(Net_SaveName("new") && state.name=="old");
  prefs.badRead=false;
  strcpy(proposal,"pending");
  proposedAt=UINT32_MAX-400;
  now=proposedAt+119999; assert(*Net_NameProposal());
  now++; assert(!*Net_NameProposal());
  assert(!Net_SaveName(" -Desk_  --42! ") && prefs.stored=="desk-42" && state.name=="desk-42");
  state.mode=Mode::Settings;
  begin(Kidd,true); draw(); now+=2000; draw(); assert(saw("desk-42")); cancel();
  assert(!Net_SaveName("abcdefghijklmnopqrstuvwxyz0123456789") && state.name.size()==31);
  for (unsigned wait : {0u,850u,2300u,10000u}) {
    for (bool preview : {false,true}) {
      for (int raw : {int(Kidd),int(System),Kidd|Static,System|Static})
        checkFirstFrame(raw,preview,17,wait);
    }
  }
  checkFirstFrame(Kidd,false,UINT32_MAX-849,850); // first draw exactly at zero
  checkFirstFrame(Kidd,true,UINT32_MAX-900,850); // wraps during the sweep
  checkCancellation();
  for (unsigned t : {1999u,2000u,4999u}) {
    state.mode=Mode::Clock;
    begin(Kidd|Anonymous,false); draw(); now+=t; tick(false); assert(active()); draw();
    if(t>=2000) assert(saw("K I D D") && !saw("WELCOME"));
    tick(true); assert(!active());
  }
  for (int i=0;i<256;++i) {
    prefs.saved=i;
    assert(SettingsUi_Startup()==(i<16 || (i<32 && i%4<2) ? i : 0));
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
  for(auto choice : {Crash,Cereal}) {
    startupTap(12);assert(style(SettingsUi_Startup())==choice);
    startupTap(60);startupTap(100);assert((SettingsUi_Startup()&12)==Anonymous);
    startupTap(145);assert(active());draw();assert(cancel());
    startupTap(60);
  }
  startupTap(12); assert(style(SettingsUi_Startup())==Classic);
  assets::missing=true;assert(next(None)==Classic);
  prefs.saved=16|Static|Anonymous;
  SettingsUi_Startup();startupTap(145);
  assert(!active() && style(startupOptions)==Classic && prefs.saved==(16|Static|Anonymous));
  assets::missing=false;
  movies();
  state.mode=Mode::Clock;
  state.name=std::string(64,'x');
  for(int value=0;value<16;++value) {
    now=UINT32_MAX-400;
    begin(value,false);
    assert(active()==custom(value));
    if(!active())continue;
    auto start=now;
    for(unsigned t=0;t<duration(value);t+=50) {
      now=start+t;tick(false);assert(active());draw();
      if(value & Anonymous)assert(!saw("xxx"));
    }
    if(!(value & Anonymous))assert(saw("xxx..."));
    now=start+duration(value);tick(false);assert(!active());
  }
  state.name.clear();
  begin(System|Static,false);draw();assert(saw("N/A") && !saw("WELCOME"));
  hardware=true;begin(System|Static,false);draw();
  assert(saw("16384 KiB") && saw("8192 KiB") && saw("123 MHz") && saw(FW_VERSION));
  tick(true);assert(!active());
  begin(Kidd,false);state.mode=Mode::Settings;tick(false);assert(!active());
  puts("Startup timing, text bounds, optional memory, skip, preview and settings passed.");
}
