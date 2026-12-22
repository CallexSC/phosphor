#include <algorithm>
#include <map>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
using std::min;
using std::max;
#define PI 3.14159265f
#define constrain(v,a,b) std::min(std::max((v),(a)),(b))
struct String : std::string {
  using std::string::string;
  String(int v):std::string(std::to_string(v)) {}
  String(std::string v):std::string(v) {}
};
namespace settings { bool turkish; bool tr(){return turkish;} bool fahrenheit(){return false;} }
const char *L(const char *a,const char *b){return settings::tr()?b:a;}
const char *weekdayName(int i){return i?"TUE":"MON";}
int writesBright, brightness_pct_=70, lamp_pct_=-1, applied_pct_=10;
int requestedBrightness(){return lamp_pct_<0?brightness_pct_:lamp_pct_;}
struct Preferences {
  void begin(const char*,bool){}
  void end(){}
  int writes=0;
  bool fail=false;
  uint32_t saved=0;
  bool enabled=false;
  int h=7,m=30;
  void putBool(const char*,bool value){enabled=value;}
  int dancers=0;
  unsigned putUChar(const char* key,int value){
    if(!strcmp(key,"bright")){++writesBright;return 1;}
    if(!strcmp(key,"dancers")){if(fail)return 0; dancers=value;}
    else (!strcmp(key,"al_h")?h:m)=value;
    return 1;
  }
  bool getBool(const char*,bool){return enabled;}
  int getUChar(const char* key,int fallback){
    return !strcmp(key,"al_h")?h:!strcmp(key,"al_m")?m:fallback;
  }
  uint32_t last=0;
  uint32_t getUInt(const char* key,uint32_t){assert(!strcmp(key,"al_last"));return last;}
  unsigned putUInt(const char* key,uint32_t v){
    ++writes;
    if(fail)return 0;
    (!strcmp(key,"al_last")?last:saved)=v;
    return 4;
  }
  bool ready=true;
} prefs;
uint32_t nowMs=1234;
uint32_t millis(){return nowMs;}
uint32_t esp_random(){return 5;}
enum class Phase {Idle,Running,Done};
uint32_t egg_end_ms,egg_done_ms,egg_beep_ms;
constexpr uint32_t EGG_RING_MS=30000;
enum class ToneSource {TimerEnd,Alarm,AlarmToggle};
int tones;
void Radio_Beep(ToneSource source,int,int,int=1,int=0){if(source==ToneSource::Alarm) ++tones;}
Phase phase=Phase::Idle;
bool setup, modal, validTime=true, display_on_=true;
bool Clock_Usable(){return validTime;}
struct DateTime {int year,month,day,hour,minute,second;};
namespace settings {
constexpr int NIGHT_DIM_PCT=15;
int nightMode(){return 0;}
bool scheduled=false;
bool nightWindow(int,int &a,int &b){a=1320;b=420;return scheduled;}
}
int lightPct();
struct Board {
  int dim=-1;
  bool lit=true;
  int brightness(){return brightness_pct_;}
  int requestedBrightness(){return ::requestedBrightness();}
  int effectiveBrightness(){return lit ? lightPct() : 0;}
  int appliedBrightness(){return applied_pct_;}
  int displayOn(){return lit;}
  void setDisplayOn(bool on){display_on_=on;}
  void setDim(int pct){dim=pct;}
  int dimLevel(){return dim;}
};
Board& board(){static Board b;return b;}
bool Net_SetupActive(){return setup;}
bool SettingsUi_Modal(){return modal;}
bool staged;
bool SettingsUi_CanReturn(){return !modal && !staged;}
namespace player {
enum class Action {Open};
enum class Storage {Idle};
int requests, resets;
void request(Action){++requests;}
void resetStorageUI(){++resets;}
bool modal(){return ::modal;}
}
int settingsTaps;
enum class RadioState {Off,Playing};
bool stream=true,localPlaying;
int plays,stops;
RadioState Radio_State(){return stream?RadioState::Playing:RadioState::Off;}
bool Radio_On(){return stream;}
int Radio_Station(){return 0;}
void Radio_Play(int){++plays;localPlaying=false;}
void Radio_Stop(){++stops;}
void Radio_SetVolume(int v){assert(v==30);}
void Radio_RampVolume(int ms){assert(ms==60000);}
bool pageInRing(int){return true;}
int SettingsUi_CycleMin(){return 1;}
int leaks, stirs, lastGesture, touch_travel_;
void Snowglobe_Stir(float){++stirs;}
void resetPanel(){}
bool touching_, skip_contact_, long_sent_, down_used_, appContact_;
int touch_x0_,touch_y0_,touch_x_,touch_y_;
uint32_t touch_down_ms_;
constexpr int LONG_PRESS_MS=650,SWIPE_MIN_PX=50,VSWIPE_MIN_PX=34;
void Apps_Touch(bool,int,int){++leaks;}
bool consumeDown;
constexpr int LOW=0,PWR_PIN=1;
constexpr int BOOT_PIN=0,BUTTON_DEBOUNCE_MS=30,POWER_OFF_HOLD_MS=3000;
bool pwr_armed_=true,pwr_held_;
int pressed=-1,shutdowns;
int digitalRead(int pin){return pressed!=pin;}
void powerOff(){++shutdowns;}
struct FakeWake {void shutdown(uint32_t){} bool off=false;bool touchAllowed(bool,uint32_t){return true;}} wake_;
void deliberateWake(){display_on_=true;}

// Deterministic ESP32 and storage inputs for the production sampler.
#define CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER 1
#define CONFIG_FREERTOS_SMP 0
constexpr int ESP_OK=0, MALLOC_CAP_INTERNAL=1, MALLOC_CAP_SPIRAM=2, MALLOC_CAP_8BIT=4, MALLOC_CAP_DMA=8;
bool invalidHeap;
namespace diagnostics { int reads; }
struct {
  const char *getChipModel(){return "ESP32-S3";}
  int getChipRevision(){return 2;}
  int getCpuFreqMHz(){return 240;}
} ESP;
int esp_reset_reason(){++diagnostics::reads;return 1;}
uint64_t esp_timer_get_time(){++diagnostics::reads;return uint64_t(nowMs)*1000;}
uint32_t ulTaskGetIdleRunTimeCounterForCore(int i){return nowMs*(i?880u:710u);}
float temperatureRead(){return 42.5f;}
struct multi_heap_info_t {uint32_t total_free_bytes, minimum_free_bytes, largest_free_block;};
int faultyPool, fault;
void heap_caps_get_info(multi_heap_info_t *out,uint32_t caps){
  ++diagnostics::reads;
  assert(caps==5 || caps==6 || caps==9);
  if(caps==faultyPool && fault>0){
    *out={100,50,75};
    if(fault==1)out->total_free_bytes=UINT32_MAX;
    if(fault==2)out->minimum_free_bytes=101;
    if(fault==3)out->largest_free_block=101;
    return;
  }
  if(invalidHeap){*out={UINT32_MAX,0,0};return;}
  if(caps==9){*out={31000,14000,8192};return;}
  *out=caps==5 ? multi_heap_info_t{101200,79000,45056}:multi_heap_info_t{7241728,6955000,6815744};
}
uint32_t heap_caps_get_total_size(uint32_t caps){return caps==faultyPool && !fault?0:caps==5?197600:caps==9?80000:8388608;}
bool esp_psram_is_initialized(){return true;}
uint32_t esp_psram_get_size(){return 8388608;}
int esp_flash_get_physical_size(void*,uint32_t *n){*n=16777216;return ESP_OK;}
struct esp_partition_pos_t {uint32_t address,size;};
struct esp_image_metadata_t {uint32_t image_len;};
struct Partition {uint32_t address,size; const char *label;};
const Partition *esp_ota_get_running_partition(){
  static Partition active{65536,4718592,"app0"};
  return &active;
}
int esp_image_get_metadata(const esp_partition_pos_t *p,esp_image_metadata_t *m){
  assert(p->address==65536);m->image_len=2231760;return ESP_OK;
}
int fsReads;
int esp_littlefs_info(const char *label,uint32_t *total,uint32_t *used){
  assert(!strcmp(label,"ffat"));++fsReads;*total=917504;*used=61440;return ESP_OK;
}
namespace assets {void usage(uint32_t &u,uint32_t &t){u=1275184;t=6291456;}}
namespace media {enum class State {NoCard,Mounted,Ready,Empty,Ejecting};}
namespace player {
struct Snapshot {media::State card; struct {uint32_t capacity,available;} details;};
media::State status=media::State::NoCard;
Snapshot snapshot(){++diagnostics::reads;return {status,{32000,17000}};}
}

// PRODUCTION

uint16_t pixels[W*H];
void saveFrame(const char *name){
  std::string path=std::string(settings::tr()?"tr-":"")+name+".raw";
  auto f=fopen(path.c_str(),"wb");
  assert(f && fwrite(pixels,sizeof pixels,1,f)==1);
  fclose(f);
}
void capture(const char *name){
  clear();
  drawList();
  if(sel==LOCK_SCREEN) displayAccess::settingsPanel(saveError);
  if(sel==RADIO_DANCERS) drawDancers();
  if(sel==SAVER) saverUI::draw();
  else if(sel==CLOCK || sel==THEME) panel();
  theme::decorate();
  saveFrame(name);
}

// Compare the actual first button with the expected localized rendering.
void checkActivation(bool enabled){
  clear();
  saverUI::draw();
  uint16_t actual[40][202];
  for(int y=0;y<40;++y) memcpy(actual[y],pixels+(8+y)*W+PX0,sizeof actual[y]);
  clear();
  saverUI::button(0,enabled?L("ON","AÇIK"):L("OFF","KAPALI"),enabled);
  for(int y=0;y<40;++y) assert(!memcmp(actual[y],pixels+(8+y)*W+PX0,sizeof actual[y]));
}

int main(){
  using namespace saver;
  vfd::begin(pixels);
  recovery::check();
  {
    auto saved=state;
    auto time=nowMs;
    static int ticks;
    App game{};
    game.tick=[](){++ticks;};
    state.mode=Mode::App;
    from_menu=Mode::Play;
    cur=&game;
    nowMs=UINT32_MAX-75;
    Apps_Tick();
    auto before=gameTime::now();
    for(int i=0;i<2;++i){
      setDisplayOn(false);
      nowMs+=3600000;
      setDisplayOn(false);
      Apps_Tick();
      assert(cur==&game && ticks==1+i && gameTime::now()==before);
      assert(Apps_Gesture(Gesture::SwipeLeft,0,0) && cur==&game);
      setDisplayOn(true);
      nowMs+=17;
      Apps_Tick();
      assert(ticks==2+i && gameTime::now()-before==17);
      before=gameTime::now();
    }
    assert(gameTime::generation==2);
    from_menu=Mode::Tools;
    setDisplayOn(false);
    Apps_Tick();
    assert(ticks==4);
    setDisplayOn(true);
    cur=nullptr;
    state=saved;
    nowMs=time;
    gameTime::excluded=0;
  }
  {
    using namespace displayAccess;
    BootButton boot;
    assert(!boot.poll(true,0,Normal) && !boot.poll(false,3,Normal) && !boot.poll(false,33,Normal));
    assert(!boot.poll(true,40,Normal) && !boot.poll(false,64,Normal) && !boot.poll(true,66,Normal));
    assert(!boot.poll(false,80,Normal) && !boot.poll(false,110,Normal));
    assert(!boot.poll(false,380,Normal) && boot.poll(false,381,Normal)==BootButton::Tap);
    assert(!boot.poll(true,500,Normal) && !boot.poll(true,3499,Normal));
    assert(boot.poll(true,3500,Normal)==BootButton::Hold && !boot.poll(true,3550,Level));
    assert(!boot.poll(false,3600,Level) && !boot.poll(false,3630,Level) && !boot.poll(false,4000,Level));
    assert(!boot.poll(true,UINT32_MAX-10,Dark) && !boot.poll(false,15,Dark));
    assert(!boot.poll(false,45,Dark) && !boot.poll(true,315,Dark));
    assert(!boot.poll(false,340,Dark) && boot.poll(false,370,Dark)==BootButton::Double);
    assert(!boot.poll(true,400,Dark) && !boot.poll(false,450,Dark));
    assert(!boot.poll(false,480,Dark) && !boot.poll(false,800,Locked));
    assert(!boot.poll(true,900,Normal) && boot.poll(true,925,Alert,true)==BootButton::Tap);
    assert(!boot.poll(false,930,Normal) && !boot.poll(false,970,Normal));
    assert(!boot.poll(true,1010,Normal) && !boot.poll(false,1040,Normal));
    assert(!boot.poll(false,1440,Normal));
    assert(ui.button(BootButton::Double,Normal)==Nothing && ui.button(BootButton::Hold,Alert)==Acknowledge);
    assert(ui.button(BootButton::Hold,Dark)==Wake && ui.button(BootButton::Tap,Level)==Dismiss);
    assert(!ui.options.automatic && ui.options.delayIndex==3 && ui.options.button);
    ui.activity=UINT32_MAX-100;
    ui.options.automatic=true;
    ui.options.delayIndex=0;
    assert(!ui.due(29898) && ui.due(29899));
    accessAction(ui.button(BootButton::Tap,Normal));
    assert(!display_on_ && ui.locked);
    poll(true,60,90);poll(true,610,90);poll(false,0,0);
    assert(!display_on_ && ui.locked && !leaks);
    ui.options.button=false;
    accessAction(ui.button(BootButton::Double,Dark));
    assert(display_on_ && ui.locked && ui.button(BootButton::Double,Locked)==Nothing);
    poll(true,320,90);poll(true,615,90);poll(false,0,0);
    poll(true,50,90);poll(true,240,90);poll(false,0,0);
    assert(ui.locked && ui.position(nowMs+90)==95 && !ui.position(nowMs+180));
    poll(true,55,90);poll(true,330,3);poll(true,590,90);poll(false,0,0);
    assert(ui.locked && !leaks);
    poll(true,55,90);poll(true,590,90);poll(false,0,0);
    assert(!ui.locked && !leaks && !ui.due(nowMs));
    ui.options.button=true;
    accessAction(Sleep);
    accessAction(ui.button(BootButton::Double,Dark));
    assert(display_on_ && !ui.locked);
    accessAction(ui.button(BootButton::Hold,Normal));
    poll(true,60,100);poll(true,600,100);assert(!writesBright);
    poll(false,0,0); assert(writesBright==1 && brightness_pct_>95);
    poll(true,500,30);poll(false,0,0);assert(!ui.level && !leaks);
    accessAction(Adjust);
    nowMs+=8000;tick({});assert(!ui.level);
    auto oldNow=nowMs;
    engine.current=1;
    nowMs+=22000;tick({});
    assert(!display_on_ && ui.locked && !engine.current);
    for(int i=0;i<2;++i){
      ringing=i==0;
      phase=i ? Phase::Done : Phase::Idle;
      tick({});
      assert(display_on_ && ui.locked && ui.restoreDark);
      if(i) accessAction(ui.button(BootButton::Tap,Alert));
      else {poll(true,100,100);poll(false,0,0);}
      tick({});
      assert(!Gadget_Alert() && ui.locked && !display_on_ && !leaks);
    }
    accessAction(Unlock);
    for (auto action : {Sleep,Adjust}) {
      state.mode=Mode::App;
      poll(true,100,100);
      assert(appContact_);
      int before=leaks;
      accessAction(action);
      assert(!appContact_ && leaks==before+1);
      poll(true,580,105);poll(false,0,0);
      assert(leaks==before+1 && !touching_ && !isolate_);
      accessAction(action==Sleep ? Unlock : Dismiss);
      leaks=0;
    }
    state.mode=Mode::Clock;
    nowMs=oldNow-8000;
    ui={};
  }
  assert(diagnostics::loadPercent(750000,1000000)==25);
  assert(diagnostics::loadPercent(1000001,1000000)<0);
  assert(diagnostics::percent({0,0})<0);
  assert(diagnostics::percent({1,0})<0 && diagnostics::percent({101,100})<0);
  assert(diagnostics::percent({0,1})==0 && diagnostics::percent({UINT32_MAX,UINT32_MAX})==100);
  assert(diagnostics::percent({959,1000})==95 && diagnostics::percent({1,3})==33);
  invalidHeap=true;
  assert(!diagnostics::validHeap({0,0,0},0));
  assert(diagnostics::validHeap({0,0,0},100));
  assert(diagnostics::validHeap({100,100,100},100));
  assert(!diagnostics::validHeap({101,0,0},100));
  assert(!diagnostics::validHeap({50,51,10},100));
  assert(!diagnostics::validHeap({50,10,51},100));
  diagnostics::selectPage(diagnostics::Ram); diagnostics::sample();
  assert(!diagnostics::data.dmaValid && !diagnostics::data.heap.total);
  diagnostics::selectPage(0); invalidHeap=false;
  for(int pool:{5,9,6}){
    namespace d=diagnostics;
    d::selectPage(pool==6?d::Psram:d::Ram);
    auto render=[](){
      clear(); diagnostics::fresh=false; diagnostics::draw();
    };
    render();
    static uint16_t normal[W*H];
    memcpy(normal,pixels,sizeof normal);
    faultyPool=pool;
    for(fault=0;fault<4;++fault){
      render();
      auto same=[](int x,int y,int w,int h){
        for(int i=y;i<y+h;++i)
          if(memcmp(normal+i*W+x,pixels+i*W+x,w*2))return false;
        return true;
      };
      assert(same(226,8,405,126)==(pool==9));
      assert(same(226,138,405,26)==(pool!=9));
      if(pool!=9)for(int y=11;y<21;++y)for(int x=418;x<540;++x)assert(pixels[y*W+x]==BG);
      static uint16_t actual[W*H];memcpy(actual,pixels,sizeof actual);
      clear();
      if(pool==9)text(d::na(),226,153,1,HOT_INK);
      else for(int i=0;i<5;i++)d::line(31+i*21,"FREE",d::na());
      for(int y=pool==9?153:31;y<(pool==9?161:130);++y)
        assert(!memcmp(actual+y*W+(pool==9?226:450),pixels+y*W+(pool==9?226:450),(pool==9?400:176)*2));
    }
    faultyPool=0;render();assert(!memcmp(normal,pixels,sizeof normal));
    d::selectPage(0);
  }
  assert(radioDancers::decode(6)==radioDancers::Classic && radioDancers::decode(255)==radioDancers::Classic);
  Engine e;
  assert(!e.tick(0,false,esp_random) && !e.tick(3600000,false,esp_random));
  e.config.enabled=true;
  uint32_t t=0xfffff000u;
  assert(!e.tick(t,true,esp_random));
  assert(!e.tick(t+10,false,esp_random));
  assert(!e.tick(t+300009,false,esp_random));
  assert(e.tick(t+300010,false,esp_random) && e.current==2);
  assert(e.tick(t+300011,true,esp_random) && !e.current);
  auto v=e.config.encode();
  assert(Config::decode(v).encode()==v);
  for(auto bad:{0u,~0u,v|112u,v|896u,v|12u,v&0xff01ffffu,v|1024u})
    assert(!Config::decode(bad).enabled);
  for(int pool=1;pool<=127;++pool){
    e.config.selected=true;
    e.config.mask=pool;
    e.config.kind=Random;
    for(int j=0;j<20;++j){
      int old=e.previousRandom;
      e.start(t,j);
      assert((pool&e.current) && (pool==old || old!=e.current));
      assert(!e.tick(t+9000000,false,esp_random));
    }
    e.config.kind=Cycle;
    e.config.interval=0;
    e.start(t,0);
    uint32_t at=t;
    for(int j=0;j<2;++j) for(auto scene:scenes) if(pool&scene.id){
      assert(e.current==scene.id);
      assert(!e.tick(at+14999,false,esp_random));
      at+=15000;
      assert(e.tick(at,false,esp_random)==(pool!=scene.id));
    }
  }
  for(int lang=0;lang<2;++lang){
    settings::turkish=lang;
    for(int themeId=3;themeId>=0;--themeId){
      theme::cur=theme::Id(themeId);
      theme::apply();
      bool seen[ITEM_COUNT]={};
      static_assert(roots==8 && ITEM_COUNT==22);
      for(int i=0;i<roots;++i){
        navigate(i,false);
        int scroll=top;
        assert(i>=top && i<top+ROWS);
        char name[32];
        snprintf(name,sizeof name,"summary-%d-%d",themeId,i);
        capture(name);
        int y=56;
        const auto &lines=categories[i].summary[lang];
        assert(lines[0] && lines[1]);
        for(auto line:lines) if(line){
          int width=textWidth(line,2);
          assert(width>0 && PX0+width<PX1 && y+20<H-6);
          bool ink=false;
          for(int j=y-5;j<y+19;++j){
            for(int x=PX0;x<PX0+width;++x) ink |= pixels[j*W+x]==DIM;
            for(int x=PX1;x<W-6;++x) assert(pixels[j*W+x]==BG);
          }
          assert(ink);
          tapAt(PX0+12,y+6);
          assert(!inside && root==i && top==scroll && sel==ITEM_COUNT);
          y+=24;
        }
        tapAt(50,ROW_Y+(i-top)*ROW_H);
        assert(inside && root==i && sel==categories[i].items[0]);
        for(int j=0;j<categories[i].count;++j){
          tapAt(50,ROW_Y+(j+1)*ROW_H);
          assert(sel==categories[i].items[j] && !seen[sel]);
          if(sel==RADIO_DANCERS){
            for(int id=5;id>=0;--id){
              int x=PX0+20+(id%2)*202, y=18+(id/2)*40;
              int old=prefs.dancers;
              tapAt(x,y);
              assert(dancerDraft==id && prefs.dancers==old);
              tapAt(PX0+20,146);
              assert(dancerDraft==old && radioDancers::selection.saved==old);
              tapAt(x,y);
              prefs.fail=true; tapAt(PX0+240,146); prefs.fail=false;
              assert(saveError && prefs.dancers==old && radioDancers::selection.saved==old);
              tapAt(PX0+240,146);
              assert(!saveError && prefs.dancers==id && radioDancers::selection.saved==id);
            }
            snprintf(name,sizeof name,"radio-settings-%d",themeId);
            capture(name);
          }
          if(sel==LOCK_SCREEN){
            auto &u=displayAccess::ui;
            snprintf(name,sizeof name,"access-settings-%d",themeId);
            capture(name);
            tapAt(530,58);tapAt(530,96);tapAt(530,137);
            auto saved=displayAccess::Options::decode(prefs.saved);
            assert(saved.automatic && !saved.button && saved.delayIndex==4);
            prefs.fail=true;tapAt(530,58);prefs.fail=false;
            assert(saveError && u.options.automatic);
            u={};
            for(int k=0;k<6;k++){
              u.dragging=true;
              u.offset=k==4 ? 235 : k==5 ? 490 : 0;
              displayAccess::lockPanel("PHOSPHOR","20:26",lang?"20 ARA 2026":"20 DEC 2026",83,true,k*240);
              theme::decorate();
              snprintf(name,sizeof name,"access-lock-%d-%d",themeId,k);
              saveFrame(name);
            }
            u={};
            displayAccess::brightness(70);
            snprintf(name,sizeof name,"access-level-%d",themeId);
            saveFrame(name);
          }
          if(sel==DIAGNOSTICS){
            namespace diag=diagnostics;
            assert(diag::page==1 && diag::offset==0);
            auto &d=diag::data;
            int priorFs=fsReads;
            ++storageRevision::value();
            for(int k=1;k<=7;++k){
              reading.at=reading.goodAt=nowMs-426;
              if(k==7){
                brightness_pct_=70; board().dim=10; setDuty(10);
                brightness::policy.low=true;
                brightness::policy.night=15;
              }
              tapAt(50,ROW_Y+(k-diag::offset)*ROW_H);
              assert(diag::page==k);
              int before=diag::reads;
              clear(); drawList(); diag::draw(); diag::draw();
              assert(diag::reads==before+(k==2||k==7?2:k==6?0:1));
              if(k==1){
                assert(d.load[0]==-1 && d.load[1]==-1);
                nowMs+=1000; clear(); drawList(); diag::draw();
                assert(diag::reads==before+2 && d.load[0]==29 && d.load[1]==12);
              }
              if(k==2) assert(d.heap.used==96400 && d.dmaValid && d.dmaFree==31000 && d.dmaMin==14000 && d.dmaLargest==8192);
              if(k==3) assert(d.heap.used==1146880 && d.physical==8388608);
              theme::decorate();
              snprintf(name,sizeof name,"diagnostic-%d-%d",themeId,k);
              saveFrame(name);
              if(k==7){
                assert(!strcmp(diag::values[2],"70 / 10 / 10"));
                brightness::policy={}; board().dim=-1;
              }
              if(k==6){
                auto original=reading;
                assert(strstr(diag::values[4],L("FILTER","FİLTRE")));
                for(int phase=0;phase<3;++phase){
                  reading=original;
                  if(phase==0) reading.seed=true;
                  if(phase==1) reading.at=reading.goodAt=nowMs-10001;
                  if(phase==2) reading.valid=0;
                  diag::fresh=false;
                  clear(); drawList(); diag::draw();
                  assert(strstr(diag::values[4],phase==0?L("INIT","İLK"):
                      phase==1?L("STALE","ESKİ"):L("INVALID","HATA")));
                  if(phase==2) assert(!strcmp(diag::values[1],"-") && !strcmp(diag::values[3],"3687 / 18%"));
                  theme::decorate();
                  snprintf(name,sizeof name,"diagnostic-%d-state-%d",themeId,phase);
                  saveFrame(name);
                }
                reading=original;
              }
              if(k==4){
                auto *v=d.volumes;
                assert(v[0].used==2231760 && v[1].used==1275184 && v[2].used==61440);
                assert(!v[3].total);
                player::status=media::State::Ready;
                nowMs+=1000; diag::draw();
                assert(v[3].total==32000 && v[3].used==15000);
                player::status=media::State::Ejecting;
                nowMs+=1000; diag::draw();
                assert(!v[3].total && fsReads==priorFs+1);
                player::status=media::State::NoCard;
              }
            }
            int reads=diag::reads;
            board().lit=false;
            diag::draw();
            assert(!diag::fresh && diag::reads==reads);
            board().lit=true;
            tapAt(50,ROW_Y);
            diag::draw();
            assert(diag::reads==reads);
            assert(!diag::page && inside && row==j+1 && root==i && top==scroll);
            auto *base=vfd::canvas();
            vfd::clip(1,2,3,4);
            {
              vfd::ScopedCanvas target(base);
              assert(vfd::cx0==0 && vfd::cx1==640);
              brightnessPanel(70);
            }
            assert(vfd::canvas()==base && vfd::cx0==1 && vfd::cy0==2 && vfd::cx1==3 && vfd::cy1==4);
            vfd::noClip();
            snprintf(name,sizeof name,"brightness-%d",themeId);
            saveFrame(name);
          }
          seen[sel]=true;
          assert(textWidth(itemName(Item(sel)),itemScale(Item(sel)))<DIV_X-LIST_X-20);
        }
        tapAt(50,ROW_Y);
        assert(!inside && root==i && top==scroll && sel==ITEM_COUNT);
      }
      for(bool b:seen) assert(b);
      for(auto scene:scenes) assert(textWidth(SaverName(scene.id),2)<192);
      navigate(0,false);
      capture("root");
      navigate(0,true);
      capture("display");
      navigate(0,true);
      navigate(1,true);
      capture("date");
      navigate(0,true);
      navigate(0,true);
      navigate(4,true);
      engine={};
      checkActivation(false);
      capture("off");
      int before=prefs.writes;
      state.mode=Mode::Settings;
      poll(true,510,140);
      pageTick();
      assert(!engine.current);
      poll(false,510,140);
      leaks=0;
      pageTick();
      assert(engine.current==2 && !engine.config.enabled);
      ok=true;
      uint8_t accel[6]={0,100,0,50,0,60};
      move(accel);
      update();
      assert(stirs && engine.current==2);
      trackGesture(true,20,20,10);
      trackGesture(true,20,20,900);
      trackGesture(false,510,140,910);
      assert(!leaks && !engine.current && sel==SAVER && prefs.writes==before);
      prefs.fail=true;
      auto saved=prefs.saved;
      tapAt(310,24);
      assert(saveError && !engine.config.enabled && saved==prefs.saved);
      prefs.fail=false;
      tapAt(310,24);
      assert(Config::decode(prefs.saved).enabled);
      checkActivation(true);
      capture("single");
      tapAt(310,64);
      tapAt(510,64);
      capture("random");
      tapAt(310,64);
      capture("cycle");
      if(themeId==1) capture("c64");
      tapAt(510,104);
      tapAt(310,24);
      tapAt(310,64);
      capture("selection");
      assert(engine.config.mask==122);
      engine.config.mask=64;
      tapAt(310,144);
      assert(engine.config.mask==64);
      navigate(0,true);
    }
  }
  uint8_t accelTest[6]={0,100,0,50,0,60};
  for(auto kind:{Single,Random,Cycle}) for(bool selected:{false,true}){
    engine={};
    engine.config.kind=kind;
    engine.config.selected=selected;
    navigate(0,false);
    navigate(0,true);
    navigate(4,true);
    assert(sel==SAVER && !choosing);
    saverUI::draw();
    int before=prefs.writes;
    if(kind!=Cycle) tapAt(310,104);
    if(kind==Single || !selected) tapAt(510,104);
    tapAt(310,144);
    assert(!choosing && prefs.writes==before && !engine.current && sel==SAVER);
    poll(true,510,140);
    poll(false,510,140);
    auto scene=engine.current;
    assert(scene);
    for(int i=0;i<100;++i){
      nowMs+=100;
      move(accelTest);
      Gadget_Gesture(Gesture::Tap,310,24,false);
      pageTick();
      assert(engine.current==scene && presentation(state.mode)==page(scene));
    }
    phase=Phase::Running;
    egg_end_ms=nowMs;
    timerTick();
    pageTick();
    assert(!engine.current && presentation(state.mode)==Mode::Timer);
    nowMs+=EGG_RING_MS+1;
    timerTick();
    pageTick();
    assert(!engine.current && state.mode==Mode::Settings && sel==SAVER && !priorityOverlay);
  }
  leaks=0;
  for(auto pageMode:{Mode::Md349,Mode::Radio,Mode::Settings,Mode::Clock}){
    state.mode=pageMode;
    engine={};
    engine.config.enabled=true;
    engine.config.idle=0;
    nowMs=20000;
    setup=true;
    saverTick();
    nowMs+=90000;
    setup=false;
    saverTick();
    assert(!engine.current);
    for(int i=0;i<599;++i){
      nowMs+=100;
      move(accelTest);
      saverTick();
      assert(!engine.current);
    }
    nowMs+=99;
    saverTick();
    assert(!engine.current);
    move(accelTest);
    ++nowMs;
    saverTick();
    assert(presentation(state.mode)==Mode::Snow && state.mode==pageMode);
    update();
    saverTick();
    assert(engine.current==2);
    Gadget_Notice();
    nowMs+=120000;
    saverTick();
    assert(!engine.current);
    nowMs+=59999;
    saverTick();
    assert(!engine.current);
    ++nowMs;
    saverTick();
    assert(engine.current==2);
    startAlarm();
    saverTick();
    assert(!engine.current && presentation(state.mode)==Mode::Clock);
    ringing=false;
    nowMs+=91000;
    saverTick();
    autoPage();
    assert(!engine.current && state.mode==pageMode && presentation(state.mode)==pageMode);
    nowMs+=60000;
    saverTick();
    assert(engine.current);
    trackGesture(true,10,30,nowMs);
    trackGesture(true,500,30,nowMs+50);
    trackGesture(false,500,30,nowMs+100);
    saverTick();
    autoPage();
    assert(!leaks && !engine.current && state.mode==pageMode);
  }
  enum Contact { Tap, AppDown, SaverWake, ScreenWake, Hold };
  for(auto scenario:{Tap,AppDown,SaverWake,ScreenWake,Hold}){
    engine={};
    nowMs=t-70000;
    last_cycle_ms=last_touch_ms=nowMs-70000;
    consumeDown=scenario==AppDown;
    state.mode=consumeDown?Mode::App:Mode::Clock;
    if(scenario==SaverWake) SaverPreview();
    display_on_=scenario!=ScreenWake;
    poll(true,40,40);
    if(consumeDown) state.mode=Mode::Clock;
    if(scenario!=Tap){
      nowMs+=1000;
      poll(true,40,40);
      nowMs+=69000;
    }
    pageTick();
    assert(state.mode==Mode::Clock);
    poll(false,40,40);
    nowMs+=59999;
    pageTick();
    assert(state.mode==Mode::Clock);
    ++nowMs;
    pageTick();
    assert(state.mode!=Mode::Clock);
  }
  engine={};
  phase=Phase::Idle;
  ringing=priorityOverlay=setup=modal=consumeDown=false;
  state.mode_until_ms=0;
  auto drag=[](int y,int dy,int dx=0){
    lastGesture=-1;
    poll(true,300,y);
    poll(true,300+dx,y+dy);
    poll(false,300+dx,y+dy);
    return lastGesture;
  };
  for(Mode m:{Mode::Clock,Mode::Aquarium,Mode::Radio,Mode::Md349}){
    state.mode=m;
    pageTick();
    assert(drag(155,-80)==int(Gesture::SwipeUp));
    assert(drag(40,80)==int(Gesture::SwipeDown));
    assert(drag(156,-71)==-1 && state.mode==m);
    assert(drag(156,-72,37)==-1 && state.mode==m);
    assert(drag(160,-10,100)==int(Gesture::SwipeRight));
    poll(true,300,160); poll(true,300,50); poll(true,300,160);
    lastGesture=-1; poll(false,300,160); assert(lastGesture==-1);
    modal=true;
    assert(drag(160,-110)==-1 && state.mode==m);
    modal=false;
    poll(true,300,160); setup=true; pageTick(); setup=false;
    poll(true,300,40); poll(false,300,40); assert(state.mode==m);
    for(int repeat=0;repeat<2;++repeat){
      assert(drag(156,-72,36)==-1 && state.mode==Mode::Settings && returnPage==m);
      pageTick();
      assert(cur==(m==Mode::Md349 ? &APP_MD349 : nullptr));
      assert(drag(16,90)==int(Gesture::SwipeDown));
      staged=true;
      assert(drag(15,100)==-1 && state.mode==Mode::Settings);
      staged=false;
      assert(drag(15,71)==-1 && state.mode==Mode::Settings);
      assert(drag(15,72)==-1 && state.mode==m);
    }
  }
  // The actual MD-349 registration, lifecycle and dimming paths run against
  // a board spy. Automatic dimming must leave the Settings row actionable.
  nowMs=60000;
  state.batt_v=3.5f;
  state.batt_pct=19;
  state.mode=Mode::Md349;
  pageTick();
  assert(cur==&APP_MD349 && Apps_FullScreen());
  md::libraryPage=true;
  md::lastIndex=7;
  int requests=player::requests, resets=player::resets;
  assert(drag(160,-100)==-1 && state.mode==Mode::Settings);
  pageTick();
  assert(Apps_FullScreen() && returnPage==Mode::Md349);
  dimTick({2026,12,20,12,0,1});
  auto &policy=brightness::policy;
  assert(policy.low && board().dim==10);
  int taps=settingsTaps;
  poll(true,50,ROW_Y);poll(false,50,ROW_Y);
  assert(settingsTaps==taps+1);
  assert(drag(10,100)==-1 && state.mode==Mode::Md349);
  pageTick();
  assert(cur==&APP_MD349 && md::libraryPage && md::lastIndex==7);
  assert(player::requests==requests && player::resets==resets);
  for(int pct : {5,10,75}) {
    assert(policy.effective(pct,true)==(pct>10?10:pct));
    assert(!policy.effective(pct,false));
  }
  policy.night=5;
  assert(policy.cap()==5);
  policy.night=15;
  assert(policy.cap()==10);
  assert(policy.adjustment(90,false)==10);
  assert(policy.adjustment(10,true)==10);
  setBrightness(70,BrightnessRequest::Manual,false);
  assert(policy.manual && policy.nightManual && board().dim==-1);
  assert(policy.cap()==-1);
  for(int pct : {19,22,21,22,22,19,22,22}){
    ++reading.sequence; reading.pct=pct;
    dimTick({2026,12,20,12,0,2});
    dimTick({2026,12,20,12,0,2});
    assert(policy.low && policy.manual && board().dim==-1);
  }
  ++reading.sequence;
  dimTick({2026,12,20,12,0,3});
  assert(!policy.low && !policy.manual);
  ++reading.sequence; reading.pct=19;
  dimTick({2026,12,20,12,0,4});
  assert(policy.low && board().dim==10);
  setBrightness(80,BrightnessRequest::Manual,false);
  int savedWrites=writesBright;
  for(bool automatic : {false,true}){
    displayAccess::ui.locked=automatic;
    setDisplayOn(false);
    assert(!policy.effective(brightness_pct_,display_on_));
    ringing=true;
    setDisplayOn(true);
    dimTick({2026,12,20,12,0,4});
    assert(policy.effective(brightness_pct_,display_on_)==80);
    accessAction(displayAccess::Acknowledge);
    assert(!ringing);
    displayAccess::ui.locked=false;
    assert(policy.manual && writesBright==savedWrites);
  }
  policy={};
  dimTick({2026,12,20,12,0,5});
  assert(policy.low && !policy.manual && policy.effective(brightness_pct_,true)==10 && brightness_pct_==80 && writesBright==savedWrites);
  {
    using R=BrightnessRequest;
    settings::scheduled=true;
    auto night=[](){dimTick({2026,12,20,22,0,0});};
    auto rows=[](const char *expected){
      diagnostics::brightnessRows();
      assert(!strcmp(diagnostics::values[2],expected));
    };
    display_on_=board().lit=true;
    night();
    setBrightness(80,R::Restore,false);
    setDuty(10);
    rows("80 / 10 / 10");
    assert(!policy.manual && !policy.nightManual);
    for(auto invalid:{"", "5x", "-1", "101", "99999999999"}) remoteBrightness(invalid);
    assert(!policy.manual && !policy.nightManual);
    // Keep the mock display readback in sync with the extracted power functions.

    for(int path=0;path<4;path++){
      assert(Apps_Open("lamp",false));
      assert(lamp_pct_==25);
      assert(Apps_Gesture(Gesture::Tap,100,30));
      lampDim(10);
      assert(applied_pct_==25);
      if(path==0) {assert(Apps_Open("other",false)); assert(cur==&other); Apps_Close();}
      if(path==1) {assert(Apps_Open("lamp",false)); assert(!lamp_pending); Apps_Close();}
      if(path==2) lampDisplay(false);
      if(path==3) lampPowerOff();
      assert(!lamp_pending && !cur && lamp_pct_==-1 && !policy.manual && !policy.nightManual);
      assert(writesBright==savedWrites);
      if(path>=2) {
        board().lit=display_on_;
        assert(!display_on_ && !applied_pct_ && !Apps_Open("lamp",false));
        if(path==3) assert(drained && !latch);
        lampDisplay(true); board().lit=display_on_;
        assert(lightPct()==10);
      } else assert(applied_pct_==10);
    }
    puts("Lamp replacement, re-entry, display off, dark rejection, shutdown and cap delivery passed");
    auto openLamp=[&](){
      assert(Apps_Open("lamp",false));
      assert(!lamp_pending && lamp_pct_==25);
    };
    auto tap=[](){assert(Apps_Gesture(Gesture::Tap,200,90));};
    auto wait=[](unsigned ms){nowMs+=ms; Apps_Tick();};
    auto pair=[&](){
      int color=lamp_idx, level=lamp_pct_;
      tap(); wait(279); assert(lamp_idx==color && lamp_pct_==level);
      tap(); wait(300);
      assert(lamp_idx==(color+1)%7 && lamp_pct_==level && !lamp_pending);
    };
    assert(!lamp_idx && LAMP_COUNT==7);
    touching_=true; down_used_=false;
    openLamp();
    assert(down_used_);
    trackGesture(false,200,90,nowMs);
    assert(!lamp_pending);
    trackGesture(true,200,90,nowMs);
    trackGesture(true,225,90,nowMs+20);
    trackGesture(true,200,90,nowMs+40);
    trackGesture(false,200,90,nowMs+60);
    assert(!lamp_pending);
    trackGesture(true,200,90,nowMs);
    trackGesture(true,200,90,nowMs+1500);
    trackGesture(false,200,90,nowMs+1600);
    assert(!lamp_pending);
    night();
    rows("80 / 25 / 25");
    for(auto g:{Gesture::LongPress,Gesture::SwipeUp,Gesture::SwipeDown}) {
      Apps_Gesture(g,0,0); wait(800);
      assert(!lamp_pending && !lamp_idx && lamp_pct_==25);
    }
    nowMs=UINT32_MAX-100;
    for(int i=0;i<7;i++) pair();
    assert(!lamp_idx);
    nowMs=UINT32_MAX-100;
    tap(); wait(279); rows("80 / 25 / 25");
    wait(1); rows("80 / 50 / 50");
    pair();
    tap(); wait(280); rows("80 / 100 / 100");
    assert(lamp_idx==1 && duty==0);
    pair();
    remoteBrightness("99x");
    rows("80 / 100 / 100");
    assert(!policy.manual && !policy.nightManual);
    tap(); wait(280);
    assert(!cur && state.mode==Mode::Tools && lamp_idx==2);
    rows("80 / 10 / 10");
    openLamp(); tap(); Apps_Gesture(Gesture::SwipeRight,0,0);
    openLamp(); wait(500); rows("80 / 25 / 25");
    tap(); state.mode=Mode::Clock; Apps_Tick();
    assert(!cur && !lamp_pending && lamp_pct_<0);
    assert(writesBright==savedWrites);
    openLamp();
    dimTick({2026,12,21,7,0,0});
    assert(policy.cap()==10 && policy.night<0);
    Apps_Close(); rows("80 / 10 / 10");
    openLamp();
    night();
    tap(); wait(280);
    remoteBrightness("55");
    rows("55 / 50 / 50");
    assert(policy.manual && policy.nightManual);
    Apps_Close();
    openLamp(); Apps_Close();
    assert(policy.manual && policy.nightManual);
    rows("55 / 55 / 55");
    assert(writesBright==savedWrites+1);
    openLamp();
    reading.pct=22;
    for(bool valid:{true,true,false,true,true,true}){
      assert(policy.low);
      reading.valid=valid;
      ++reading.sequence; night(); night();
      if(!valid) assert(!policy.recovered);
    }
    assert(!policy.low && policy.nightManual);
    dimTick({2026,12,21,7,0,0});
    assert(!policy.nightManual && policy.cap()==-1);
    night();
    rows("55 / 25 / 25");
    Apps_Close();
    rows("55 / 15 / 15");
    openLamp();
    reading.pct=18; ++reading.sequence; night();
    assert(policy.low && !policy.manual);
    rows("55 / 25 / 25");
    Apps_Close(); rows("55 / 10 / 10");
    policy={}; night();
    assert(writesBright==savedWrites+1);
    setBrightness(55,R::Manual,false);
    night();
    rows("55 / 55 / 55");
    setDuty(28); rows("55 / 55 / 28");
    setDuty(0); board().lit=false; rows("55 / 0 / 0");
    board().lit=true; rows("55 / 55 / 0");
    policy={}; night();
    assert(policy.cap()==15);
    setBrightness(5,R::Manual,false);
    rows("5 / 5 / 5");
    settings::scheduled=false;
    dimTick({2026,12,21,7,0,0});
  }
  state.mode=Mode::Settings;
  assert(drag(0,100)==int(Gesture::SwipeDown));
  state.mode=Mode::Agenda;
  agendaCalls=0;
  assert(drag(160,-100)==-1 && agendaCalls==1 && received==Gesture::SwipeUp);
  assert(drag(4,90)==-1 && agendaCalls==2 && received==Gesture::SwipeDown);
  assert(drag(95,0)==-1 && agendaCalls==3 && received==Gesture::Tap);
  assert(drag(95,0,-100)==int(Gesture::SwipeLeft) && agendaCalls==3);
  assert(drag(95,0,100)==int(Gesture::SwipeRight) && agendaCalls==3);
  for(auto view:{agenda::View::Form,agenda::View::Keys,agenda::View::Confirm}){
    agenda::book.editor.view=view;
    assert(drag(49,0,110)==-1 && drag(49,0,-110)==-1);
    assert(drag(160,-100)==-1 && drag(5,100)==-1);
    nowMs+=61000;
    pageTick();
    assert(state.mode==Mode::Agenda);
  }
  agenda::book.editor.view=agenda::View::All;
  assert(drag(49,0,110)==int(Gesture::SwipeRight));
  assert(agendaCalls==9);
  phase=Phase::Done;
  assert(drag(95,0)==-1 && phase==Phase::Idle && agendaCalls==9);
  assert(state.mode==Mode::Agenda);
  state.mode=Mode::Settings;
  pageTick();
  auto key=[](int x,int y){
    lastGesture=-1;
    poll(true,x,y);
    poll(false,x,y);
    assert(lastGesture==int(Gesture::Tap) && state.mode==Mode::Settings);
  };
  auto holdKey=[](){
    lastGesture=-1;
    poll(true,590,150);
    nowMs+=LONG_PRESS_MS+1;
    poll(true,590,150);
    poll(false,590,150);
    assert(lastGesture==-1 && state.mode==Mode::Settings);
  };
  using wifiui::Screen;
  for(bool cancel:{true,false}){
    modal=true;
    wifiui::editName("Lab");
    key(20,49); key(20,49); key(614,49);
    assert(!strcmp(wifiui::draft.ssid,"Labqq-"));
    assert(drag(49,0,120)==-1 && drag(49,0,-120)==-1);
    assert(drag(160,-110)==-1 && drag(4,110)==-1);
    holdKey();
    assert(wifiui::screen==Screen::DeviceName && !wifiui::saves);
    assert(!strcmp(wifiui::draft.ssid,"Labqq-"));
    key(cancel?30:590,150);
    assert(!wifiui::active() && !*wifiui::draft.ssid);
    assert(cancel ? !wifiui::saves : wifiui::saves==1 && wifiui::savedName=="Labqq-");
    modal=false;
    assert(drag(49,0,120)==int(Gesture::SwipeRight));
  }
  for(bool cancel:{true,false}){
    modal=true;
    returnPage=Mode::Clock;
    wifiui::open();
    wifiui::screen=Screen::SSID;
    for(auto screen:{Screen::SSID,Screen::Password}){
      for(int i=0;i<4;i++){key(20,49);key(614,49);}
      assert(drag(49,0,120)==-1 && drag(49,0,-120)==-1);
      assert(drag(160,-110)==-1 && drag(4,110)==-1);
      holdKey();
      assert(state.mode==Mode::Settings && wifiui::screen==screen);
      assert(strlen(wifiui::draft.ssid)==8);
      if(screen==Screen::Password)assert(strlen(wifiui::draft.password)==8);
      key(cancel && screen==Screen::Password?30:590,150);
    }
    assert(wifiui::screen==(cancel?Screen::Home:Screen::Wait));
    assert(!*wifiui::draft.password && !*wifiui::draft.ssid);
    assert(drag(49,0,-120)==int(Gesture::SwipeLeft));
    wifiui::close();
    modal=false;
  }
  for(Mode m:{Mode::App,Mode::Info}){
    state.mode=m;
    assert(drag(160,-100)==int(Gesture::SwipeUp) && state.mode==m);
  }
  state.mode=Mode::Aquarium;
  SaverPreview();
  assert(drag(160,-100)==-1 && !engine.current && state.mode==Mode::Aquarium);
  settings::turkish=false;
  state.name="LAB";
  startup::begin(startup::System,false);
  startup::draw();
  nowMs+=1000; startup::draw(); saveFrame("welcome");
  assert(drag(160,-100)==-1 && !startup::active() && state.mode==Mode::Aquarium);
  clear(); about(); saveFrame("about");
  sample.valid=true;
  sample.sky=Sky::Clear;
  sample.temp=12; sample.wind=7; sample.humidity=70;
  drawWeather();
  auto f=fopen("weather.raw","wb");
  assert(f && fwrite(pixels,sizeof pixels,1,f)==1);
  fclose(f);
  sample.valid=false;
  drawWeather();
  {
    using namespace displayAccess;
    ui={}; boot_={}; touching_=isolate_=false;
    engine={}; phase=Phase::Idle; ringing=priorityOverlay=radio_by_alarm=false;
    tones=plays=stops=0;
    state.mode=Mode::App;
    alarm_on=true; alarm_h=23; alarm_m=35;
    savePrefs();
    DateTime at{2026,12,20,23,34,0};
    accessAction(Sleep); tick(at);
    assert(ui.locked && !display_on_ && !ringing);
    auto acknowledge=[&](){
      poll(true,100,100); poll(false,0,0);
      assert(!ringing);
      for(at.second=0;at.second<60;++at.second){tick(at);assert(!ringing);}
      at.second=0;
    };
    // A01-A05, A09, A12, A15, A16. Keep an existing stream.
    assert(displayTime::hour(23,false)==11 && !strcmp(displayTime::suffix(23,false)," PM"));
    assert(displayTime::hour(23,true)==23);
    for(int minute:{35,40,45,55}){
      if(minute==55){tapClock(500,100);assert(!alarm_on);tapClock(500,100);}
      for(int n=0;n<2 && alarm_m!=minute;++n) tapClock(570,130);
      assert(alarm_m==minute);
      at.minute=minute;
      tick(at);
      if(!ringing){fprintf(stderr,"Missed 23:%02d\n",minute);return 1;}
      assert(display_on_ && ui.locked==(minute==35) && !radio_by_alarm);
      nowMs+=12001; tick(at);
      assert(tones==1 && !plays && !stops);
      tones=0;
      acknowledge(); saverTick();
      if(minute==35){
        assert(ui.locked && !display_on_ && state.mode==Mode::App);
        accessAction(Unlock);
        state.mode=Mode::Clock;
      } else assert(!ui.locked && display_on_);
    }
    // A20. Restore the persisted schedule and guard in the just-acknowledged minute.
    tapClock(500,100); tapClock(500,100);
    alarm_on=false; alarm_h=alarm_m=lastAlarmMinute=0;
    loadAlarm(); tick(at);
    assert(alarm_on && alarm_h==23 && alarm_m==55 && !ringing);
    int writes=prefs.writes;

    // A06, A10, A13, A19. Same time tomorrow under visible manual lock.
    ++at.day;
    state.mode=Mode::Weather;
    accessAction(Sleep); accessAction(Wake);
    tick(at); saverTick();
    assert(ui.locked && ringing && presentation(state.mode)==Mode::Clock);
    pressed=BOOT_PIN; checkButtons(nowMs); checkButtons(nowMs+=35);
    pressed=-1; checkButtons(++nowMs); checkButtons(nowMs+=35);
    tick(at); saverTick();
    assert(ui.locked && display_on_ && !ringing && state.mode==Mode::Weather);
    accessAction(Unlock);

    // A07, A11, A14, A19. Automatic dark lock across midnight.
    tapClock(500,125); tapClock(570,125);
    ui.options.automatic=true; ui.options.delayIndex=0;
    nowMs+=30001; tick(at);
    assert(ui.locked && !display_on_);
    at={2026,12,22,0,0,0};
    validTime=false; tick(at); assert(!ringing);
    validTime=true; tick(at);
    assert(ringing && display_on_ && ui.locked);
    pressed=PWR_PIN; checkButtons(nowMs);
    pressed=-1; checkButtons(nowMs+=50); tick(at); saverTick();
    assert(!ringing && !display_on_ && ui.locked && !shutdowns);
    accessAction(Unlock);

    // A08, A17, A18. Local playback yields to the alarm station request.
    // No network or successful stream. The fallback must request tones.
    stream=false; localPlaying=true;
    tapClock(570,125); at.minute=5;
    state.mode=Mode::Md349; engine.current=1;
    tick(at); saverTick();
    assert(!engine.current && ringing && presentation(state.mode)==Mode::Clock);
    assert(!localPlaying && radio_by_alarm && plays==1);
    nowMs+=12001; tick(at); assert(tones==1);
    acknowledge(); saverTick();
    assert(stops==1 && !radio_by_alarm && state.mode==Mode::Md349);
    assert(prefs.writes==writes+3);

    // Dark without lock stays awake. A successful alarm station needs no fallback.
    state.mode=Mode::Clock; display_on_=false; tones=0;
    tapClock(570,125); at.minute=10;
    tick(at); assert(ringing && display_on_ && !ui.locked && radio_by_alarm);
    stream=true; nowMs+=12001; tick(at);
    assert(!tones);
    acknowledge(); assert(display_on_ && stops==2);
    stream=false;

    // Failed persistence must still suppress repeats in RAM. PWR hold retains shutdown.
    prefs.fail=true; tapClock(570,125); at.minute=15;
    tick(at); assert(ringing);
    pressed=PWR_PIN; checkButtons(nowMs); checkButtons(nowMs+=3000);
    pressed=-1; checkButtons(++nowMs);
    assert(shutdowns==1 && ringing); // Fake powerOff records the call only.
    acknowledge();
    puts("Alarm A01-A20 scheduler, input, display, storage and audio requests passed.");
  }
  puts("Settings, automatic battery cap, MD-349 lifecycle, saver pools, timing, contact and Snow motion passed.");
}
