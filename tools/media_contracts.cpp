// MSVC exercises the actual media owner with a disposable in-memory FAT adapter.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <initializer_list>
#define BOARD_TOUCH349
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"media line %d %s\n",__LINE__,#x); exit(1); } } while (0)
// DIAGNOSTICS
int unavailableEvents, busyEvents, failedEvents, librarySnapshots, requestedBytes;
void Diag_Event(DiagEvent event,int32_t bytes,int32_t){
  if(event==DiagEvent::BrowserUnavailable)++unavailableEvents;
  if(event==DiagEvent::BrowserBusy)++busyEvents;
  if(event==DiagEvent::BrowserFailed){++failedEvents;requestedBytes=bytes;}
}
void Diag_Memory(DiagPhase phase){if(phase==DiagPhase::LibraryOpen)++librarySnapshots;}
#define portENTER_CRITICAL(...)
#define portEXIT_CRITICAL(...)
using portMUX_TYPE=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0;
using std::min;
using std::string;
using BYTE=unsigned char;
using UINT=unsigned;
using FRESULT=int;
using esp_err_t=int;
static uint32_t now;
uint32_t millis(){return now;}
uint32_t esp_random(){return 23;}
int attempts;
bool failAllocation;
void *ps_calloc(size_t n,size_t size){++attempts;return failAllocation?nullptr:calloc(n,size);}
struct VFSImpl {};
struct File {
  operator bool(){return true;}
  size_t read(void*,size_t n){return n;}
  bool seek(int){return true;}
  size_t size(){return 128;}
};
namespace fs {
struct FSImplPtr { FSImplPtr(VFSImpl *p){delete p;} };
struct FS {
  FS(FSImplPtr){}
  FS *_impl=this;
  void mountpoint(const char*){}
  File open(const char*,int){return {};}
};
}
struct sdmmc_card_t {} testCard;
struct sdmmc_host_t { int flags,max_freq_khz,command_timeout_ms; };
struct sdmmc_slot_config_t { int width,clk,cmd,d0,cd,wp; };
struct esp_vfs_fat_mount_config_t { int max_files; bool format_if_mount_failed; };
#define SDMMC_HOST_DEFAULT() {}
#define SDMMC_SLOT_CONFIG_DEFAULT() {}
constexpr int SDMMC_HOST_FLAG_1BIT=1,SDMMC_FREQ_DEFAULT=1,GPIO_NUM_41=41,GPIO_NUM_39=39,
 GPIO_NUM_40=40,SDMMC_SLOT_NO_CD=0,SDMMC_SLOT_NO_WP=0,ESP_OK=0,ESP_ERR_TIMEOUT=1,ESP_ERR_NOT_FOUND=2,
 FR_OK=0,FR_NO_PATH=1,FR_NO_FILE=2,FR_EXIST=3,FA_READ=1,FA_WRITE=2,FA_CREATE_ALWAYS=4,
 FA_OPEN_EXISTING=0,AM_DIR=16,AM_HID=2,AM_SYS=4,FILE_READ=1;
int descriptors, mounts, stops;
bool missing, badUnmount, full, readonly, playing;
int esp_vfs_fat_sdmmc_mount(const char*,sdmmc_host_t*,sdmmc_slot_config_t*,esp_vfs_fat_mount_config_t*,sdmmc_card_t **p){
  ++mounts; *p=&testCard; return missing?1:0;
}
int sdmmc_get_status(sdmmc_card_t*){return missing?1:0;}
int esp_vfs_fat_sdcard_unmount(const char*,sdmmc_card_t*){CHECK(!descriptors && !playing);return badUnmount;}
int spaceCalls;
uint64_t freeBytes=1ull<<35;
int esp_vfs_fat_info(const char*,uint64_t *a,uint64_t *b){
  ++spaceCalls; *a=1ull<<35; *b=full?0:freeBytes;return 0;
}
int ff_diskio_get_pdrv_card(sdmmc_card_t*){return 0;}
struct FILINFO { char fname[256]; int fattrib; uint32_t fsize,fdate,ftime; };
struct FF_DIR { const char *path; size_t pos; };
struct FIL { std::vector<BYTE>* bytes; size_t pos; };
std::map<string,std::vector<FILINFO>> tree;
std::map<string,std::vector<BYTE>> files;
int f_opendir(FF_DIR *d,const char *p){
  if(!tree.count(p))return 1;
  ++descriptors; d->path=tree.find(p)->first.c_str(); d->pos=0; return 0;
}
int f_closedir(FF_DIR *){--descriptors;return 0;}
int f_readdir(FF_DIR *d,FILINFO *i){
  auto &a=tree[d->path]; if(d->pos<a.size()) *i=a[d->pos++]; return 0;
}
int f_stat(const char *p,FILINFO *i){
  string path=p; auto n=path.rfind('/');
  for(auto &a:tree[path.substr(0,n==2?3:n)]) if(path.substr(n+1)==a.fname){*i=a;return 0;}
  return FR_NO_FILE;
}
int f_mkdir(const char*){return readonly?5:0;}
int f_open(FIL *f,const char *p,int m){
  if(readonly && (m&FA_WRITE)) return 5;
  if(m&FA_CREATE_ALWAYS)files[p].clear();
  if(!files.count(p))return FR_NO_FILE;
  ++descriptors; f->bytes=&files[p];f->pos=0;return 0;
}
int f_close(FIL*){--descriptors;return 0;}
size_t f_size(FIL*f){return f->bytes->size();}
int f_sync(FIL*){return full;}
int f_lseek(FIL*f,size_t pos){f->pos=pos;return pos>f_size(f);}
int f_write(FIL*f,const void*p,UINT n,UINT *done){
  if(full)return 1;
  freeBytes-=n;
  f->bytes->resize(std::max(f_size(f),f->pos+n)); memcpy(f->bytes->data()+f->pos,p,n);
  f->pos+=n; *done=n;return 0;
}
int f_read(FIL*f,void*p,UINT n,UINT*done){
  if(f->pos+n>f_size(f)) return 1;
  memcpy(p,f->bytes->data()+f->pos,n);f->pos+=n;*done=n;return 0;
}
bool Radio_Ready(){return true;}
bool radioOwns;
uint32_t intent;
uint32_t Radio_Intent(){return intent;}
bool Radio_TakeLocal(uint32_t n){
  if (n != intent) return false;
  radioOwns=false;
  return true;
}
bool Radio_On(){return radioOwns;}
void strlcpy(char *dst,const char*src,size_t n){snprintf(dst,n,"%s",src);}
bool rejectNext;
struct Audio {
  void stopSong(){playing=false;++stops;}
  bool connecttoFS(fs::FS&,const char*){
    if(rejectNext){rejectNext=false;return false;}
    playing=true;return true;
  }
  bool pauseResume(){return true;}
  bool isRunning(){return playing;}
  void loop(){}
  bool localReadError(){return false;}
  int getAudioCurrentTime(){return 0;}
  int getAudioFileDuration(){return 0;}
  int getBitRate(){return 0;}
  int getSampleRate(){return 0;}
} audio;
#include <cmath>
#include <cstddef>
using std::max;
#define constrain(v,a,b) std::min(std::max((v),(a)),(b))
struct Preferences {};
struct DateTime { int year, month, day; };
namespace settings { bool turkish; }
const char *L(const char *en,const char *tr){return settings::turkish?tr:en;}
constexpr int RADIO_BANDS=14;
void Radio_Levels(uint8_t *out){for(int i=0;i<14;++i)out[i]=1+(i*7)%10;}
int volume=35;
int Radio_Volume(){return volume;}
void Radio_SetVolume(int v){volume=v;}
// PRODUCTION
using namespace player;
using media::State;
using media::Nav;
void tick(){serviceStorage(audio);pump(audio);}
void settle(){
  for(int n=0;n<8000;++n){tick();if(snapshot().card!=State::Checking)return;}
  CHECK(false);
}
void act(Action a){request(a);settle();}
void card(Storage s){storage(s,snapshot().generation);settle();}
void add(string p,string name,int attr=0){
  FILINFO i{}; strcpy(i.fname,name.c_str());i.fattrib=attr;i.fsize=123;tree[p].push_back(i);
}
void pagination(){
  for(int n=150;n>=0;--n)add("0:/",std::to_string(n)+".mp3");
  add("0:/","002.mp3");add("0:/","!Intro.mp3");add("0:/","Été.mp3");
  add("0:/","東京.mp3");add("0:/","Folder",AM_DIR);
  act(Action::Open);
  std::vector<string> forward,reverse;
  for(int page=0;page<3;++page){
    CHECK(snapshot().details.page==page);
    for(int i=0;i<media::count();++i)forward.push_back(media::path(i));
    if(page<2)act(Action::Forward);
  }
  CHECK(forward.size()==tree["0:/"].size() && !snapshot().details.more);
  for(auto &row:tree["0:/"])CHECK(std::count(forward.begin(),forward.end(),string("/")+row.fname)==1);
  act(Action::Next);act(Action::Toggle);
  int before=stops; act(Action::Forward);
  CHECK(playing && stops==before && snapshot().index==1);
  act(Action::Stop);
  for(int page=2;page>=0;--page){
    for(int i=media::count()-1;i>=0;--i)reverse.push_back(media::path(i));
    if(page)act(Action::Back);
  }
  CHECK(std::equal(forward.begin(),forward.end(),reverse.rbegin(),reverse.rend()));
  act(Action::Close);tree.clear();
}

void ordering(){
  std::vector<music::Record> rows;
  for(auto p:{"/2.mp3","/10.mp3","/0002.mp3","/000.mp3","/0.mp3","/2a.MP3",
              "/A.mp3","/a.mp3","/!x.mp3","/_x.mp3","/é.mp3","/東京.mp3",
              "/9999999999999999999999999.mp3","/z/2.mp3","/a/10.mp3","/m/x.mp3"}){
    for(unsigned type:{0u,1u}){
      music::Record r{};strcpy(r.path,p);r.format=type;rows.push_back(r);
    }
  }
  for(auto &a:rows)for(auto &b:rows){
    int ab=music::compare(a,b),ba=music::compare(b,a);
    CHECK((ab<0)==(ba>0));
    CHECK((ab==0)==(a.format==b.format && !strcmp(a.path,b.path)));
    if(ab<0)for(auto &c:rows)if(music::compare(b,c)<0)CHECK(music::compare(a,c)<0);
  }
}

void decoder(){
  LocalDecode d;
  for(int result:{-1,-21}){
    d.reset();
    CHECK(!d.complete(true,true,false,0,false));
    d.output(0,128,64);
    d.error(result);
    d.output(0,0,64); d.output(0,128,0);d.output(100,128,64);
    CHECK(!d.complete(true,true,false,0,false));
    d.output(0,128,64);
    CHECK(d.complete(true,true,false,0,false));
    CHECK(d.complete(true,true,false,128,true));
    CHECK(!d.complete(true,true,false,128,false));
    CHECK(!d.complete(true,true,false,7,false));
    CHECK(!d.complete(true,true,true,0,false));
    CHECK(!d.complete(true,false,false,0,false));
    CHECK(!d.complete(false,true,false,0,false));
    d.error(-100); d.error(-1); d.output(0,128,64);
    CHECK(!d.complete(true,true,false,0,false));
  }
}

uint16_t pixels[640*172];
void paint(const char *name=nullptr){
  APP_MD349.draw({});
  if(!name)return;
  auto path=string("md349-")+name+".raw";
  auto f=fopen(path.c_str(),"wb");
  CHECK(f && fwrite(pixels,sizeof pixels,1,f)==1);
  fclose(f);
}
void tap(int x,int y){
  paint();
  CHECK(APP_MD349.gesture(Gesture::Tap,x,y));
  settle();
  for(int n=0;n<10000 && listing().busy;++n)tick();
  CHECK(!listing().busy);
  paint();
}

void navigation(){
  vfd::begin(pixels);
  theme::apply();
  files.clear(); tree["0:/"]={};
  APP_MD349.enter(); settle();
  tap(390,15); CHECK(listing().ready && !listing().rows[0].name[0]);
  tap(560,20);
  add("0:/","Empty",AM_DIR); add("0:/Empty","skip.txt");
  add("0:/","Sessions",AM_DIR); add("0:/Sessions","Live",AM_DIR);
  add("0:/","01 Night Signal.mp3"); add("0:/","02 Meridian.mp3");
  for(int i=0;i<90;++i)add("0:/Sessions/Live",std::to_string(i+1)+" Set.mp3");
  add("0:/Sessions/Live","01 Night Signal.mp3");
  add("0:/Sessions/Live",string(180,'x')+".mp3");
  card(Storage::Mount);
  tap(390,15); paint("root");
  tap(110,145); CHECK(playing && !libraryPage);
  paint("player");
  int before=stops;
  CHECK(interval()==66);
  media::closeBrowser(); player::booted();
  int base=attempts;
  failAllocation=true;
  tap(390,15); paint("failure-en");
  CHECK(listing().failed && !listing().ready && interval()==150 && !media::hasBrowser());
  for(int i=0;i<20;++i){tick();paint();}
  CHECK(attempts==base+1 && failedEvents==1 && !busyEvents && librarySnapshots==1);
  CHECK(requestedBytes==sizeof(media::Catalog));
  settings::turkish=true;
  tap(245,125); paint("failure-tr");
  CHECK(listing().failed && attempts==base+2 && !media::hasBrowser());
  tap(555,23); CHECK(!libraryPage && interval()==66);
  settings::turkish=false;
  tap(390,15); CHECK(listing().failed && attempts==base+3);
  failAllocation=false;
  tap(245,125);
  CHECK(listing().ready && !listing().failed && attempts==base+4 && interval()==150);
  CHECK(playing && stops==before && snapshot().index==2 && listing().active==2);
  tap(470,65); CHECK(listing().first==0);
  CHECK(APP_MD349.gesture(Gesture::Tap,470,135)); tick();
  CHECK(listing().first==3 && !listing().later);
  CHECK(APP_MD349.gesture(Gesture::Tap,70,60)); tick();
  CHECK(stops==before && snapshot().index==2);
  tap(470,135); CHECK(listing().first==3);
  tap(470,65); CHECK(listing().first==0);
  tap(555,23);
  tap(390,15); CHECK(listing().active==2); paint("playing");
  tap(70,60); CHECK(!listing().rows[0].name[0]); paint("empty");
  tap(570,103); CHECK(!listing().details.nested);
  auto prior=listing().revision;
  tap(70,105);
  browse(Browse::First,prior);tick();
  CHECK(!strcmp(listing().folder,"/Sessions"));
  tap(70,60);
  CHECK(!strcmp(listing().folder,"/Sessions/Live") && listing().active==-1);
  settings::turkish=true; theme::cur=theme::C64; theme::apply();
  paint("turkish");
  tap(470,135); CHECK(listing().first==3);
  tap(555,23); CHECK(!libraryPage && playing && stops==before);
  APP_MD349.exit(); APP_MD349.enter(); settle();
  tap(390,15); CHECK(listing().first==3 && !strcmp(listing().folder,"/Sessions/Live"));
  tap(560,65); tap(395,85);
  CHECK(listing().details.page==1 && playing && stops==before);
  for(int n=0;n<24 && listing().later;++n)tap(470,135);
  CHECK(strlen(listing().rows[0].name)==184);
  CHECK(interval()==150 && marqueeOffset(100,1399)==0);
  now+=1400; paint(); CHECK(interval()==66);
  CHECK(marqueeOffset(100,2400)==25 && marqueeOffset(100,5400)==100);
  now+=1700; paint("long"); CHECK(interval()==66);
  tap(560,65); CHECK(interval()==150); tap(560,135);
  tap(555,23); tap(264,137); CHECK(snapshot().index==3 && playing);
  tap(60,137); CHECK(snapshot().index==2 && playing);
  tap(60,137); CHECK(snapshot().index==3 && playing);
  tap(264,137); CHECK(snapshot().index==2 && playing);
  tap(160,137); CHECK(snapshot().mode==Mode::Paused);
  tap(390,15); tap(550,105); CHECK(!strcmp(listing().folder,"/Sessions"));
  CHECK(snapshot().mode==Mode::Paused);
  tap(555,23); tap(60,137);
  CHECK(!playing && snapshot().mode==Mode::Cued && snapshot().index==3);
  tap(264,137); CHECK(!playing && snapshot().index==2);
  tap(160,137); CHECK(playing && snapshot().index==2);
  tap(264,137); tap(160,137); CHECK(snapshot().mode==Mode::Paused);
  tap(264,137); CHECK(!playing && snapshot().index==2 && snapshot().mode==Mode::Cued);
  CHECK(!strcmp(listing().folder,"/Sessions") && !strcmp(media::path(2),"/01 Night Signal.mp3"));
  tap(160,137); CHECK(playing);
  tap(575,135); CHECK(volume==40);
  CHECK(!APP_MD349.gesture(Gesture::SwipeUp,200,80));
  tap(390,15);
  for(int i=0;i<3;++i){
    act(Action::Cycle);
    playing=false; eof(); tick(); tick(); settle(); tick();
    CHECK(playing && !strncmp(media::path(snapshot().index),"/0",2));
    CHECK(!strcmp(listing().folder,"/Sessions"));
  }
  tap(555,145); CHECK(!listing().details.nested);
  tree["0:/"][2].fsize++;
  before=stops; tap(70,145); CHECK(listing().stale && stops==before && playing);
  tap(70,105); paint();
  CHECK(APP_MD349.gesture(Gesture::Tap,70,60)); tick();
  CHECK(descriptors && playing);
  missing=true;now+=2000;tick();
  CHECK(!playing && !descriptors && !listing().ready && snapshot().card==State::NoCard);
  tree.clear(); add("0:/","Replacement.mp3"); missing=false;
  card(Storage::Mount); paint(); tap(390,15);
  CHECK(!playing && !strcmp(listing().rows[0].name,"Replacement.mp3"));
  act(Action::Close);
  tree.clear();
  for(int n=0;n<68;++n)add("0:/",std::to_string(n)+" Album",AM_DIR);
  string longFolder(160,'a');
  add("0:/",longFolder,AM_DIR);
  add("0:/"+longFolder,"music.mp3");
  APP_MD349.enter(); tick();
  CHECK(snapshot().card==State::Checking);
  base=attempts;
  int failures=failedEvents, snapshots=librarySnapshots;
  CHECK(browse(Browse::Open,0)); settle();
  CHECK(attempts==base && busyEvents==1 && failedEvents==failures && librarySnapshots==snapshots && !unavailableEvents);
  CHECK(listing().failed && !media::hasBrowser());
  tap(390,15);tap(560,65);tap(395,85);tap(470,135);
  CHECK(listing().first==3 && listing().details.page==1);
  tap(100,105); CHECK(strlen(listing().folder)==161);
  tap(560,105); CHECK(listing().details.page==1 && listing().first==3);
  tree.erase("0:/"+longFolder);
  tap(100,105); CHECK(!listing().details.nested && !listing().details.page);
  act(Action::Close);
  tree.clear();settings::turkish=false;
  puts("MD-349 browser, renderer, transport and replacement checks passed.");
}

void recursivePlayback(){
  using media::TreeResult;
  files.clear();
  add("0:/","Music",AM_DIR); add("0:/","Music2",AM_DIR);
  add("0:/Music2","00.mp3");
  add("0:/Music","Artist A",AM_DIR); add("0:/Music","Artist B",AM_DIR);
  add("0:/Music","Empty",AM_DIR); add("0:/Music","05.mp3");
  add("0:/Music/Artist A","Album",AM_DIR); add("0:/Music/Artist A","03.mp3");
  add("0:/Music/Artist A/Album","02.mp3"); add("0:/Music/Artist A/Album","01.mp3");
  add("0:/Music/Artist B","04.mp3"); add("0:/Music/Empty","ignore.flac");
  APP_MD349.enter(); settle();
  auto library=[](){tap(390,15);};
  auto all=[](){tap(410,20);};
  auto parent=[](){tap(555,105);};
  auto first=[](){tap(90,60);};
  auto complete=[](){playing=false;eof();tick();tick();settle();tick();};
  library();first();all();
  CHECK(playing && !libraryPage && snapshot().count==5 && files.empty());
  for(int n=1;n<=5;++n){
    CHECK(string(snapshot().name)=="0"+std::to_string(n)+".mp3");
    act(Action::Next);
  }
  CHECK(snapshot().index==0);
  act(Action::Previous);CHECK(snapshot().index==4);
  act(Action::Cycle);complete();CHECK(playing && snapshot().index==4);
  act(Action::Cycle);complete();CHECK(playing && snapshot().index==0);
  act(Action::Cycle);complete();CHECK(playing && snapshot().index==3);
  act(Action::Cycle);
  library();int before=stops;
  tap(90,105);CHECK(listing().active==0 && stops==before);
  parent();tap(90,145);all();
  CHECK(listing().tree==TreeResult::Empty && playing && stops==before && snapshot().count==5);
  parent();first();
  failAllocation=true;all();failAllocation=false;
  CHECK(listing().tree==TreeResult::LimitReached && stops==before && snapshot().count==5);
  rejectNext=true;all();
  CHECK(playing && listing().tree==TreeResult::Missing && snapshot().count==5 && snapshot().index==3);
  act(Action::Toggle); CHECK(snapshot().mode==Mode::Paused);
  rejectNext=true;all();
  CHECK(!rejectNext && snapshot().mode==Mode::Paused && snapshot().count==5 && snapshot().index==3);
  all();CHECK(playing && snapshot().count==3 && !strcmp(snapshot().name,"01.mp3"));
  library();first();CHECK(listing().active==0);
  all();CHECK(snapshot().count==2 && playing);
  library();parent();parent();tap(90,105);all();CHECK(snapshot().count==1);
  library();parent();parent();all();CHECK(snapshot().count==6 && playing);
  library();first();first();
  tree["0:/Music/Artist A"].resize(1);
  all();CHECK(playing && snapshot().count==2);
  library();first();
  for(int i=3;i<=10000;++i)add("0:/Music/Artist A/Album",std::to_string(i)+".mp3");
  before=stops;
  CHECK(browse(Browse::PlayTree,listing().revision));tick();
  CHECK(listing().busy && playing && descriptors);
  tap(555,145);
  CHECK(!descriptors && stops==before && !strcmp(listing().folder,"/Music/Artist A/Album"));
  CHECK(browse(Browse::PlayTree,listing().revision));tick();
  act(Action::Stop);
  CHECK(!playing && !listing().busy && !descriptors && snapshot().count==2);
  all();CHECK(playing && snapshot().count==10000 && !descriptors);
  act(Action::Previous);CHECK(!strcmp(snapshot().name,"10000.mp3"));
  library();before=stops;
  add("0:/Music/Artist A/Album","10001.mp3");
  all();CHECK(listing().tree==TreeResult::LimitReached && snapshot().count==10000 && stops==before);
  CHECK(browse(Browse::PlayTree,listing().revision));tick();
  missing=true;now+=2000;tick();
  CHECK(!playing && !descriptors && snapshot().card==State::NoCard);
  missing=false;card(Storage::Mount);act(Action::Close);
  tree.clear();
  puts("Recursive playback, transport, limits, cancellation and removal passed.");
}

int main(){
  decoder();
  ordering();
  music::Record bad{};
  bad.format=1;
  for(auto p:{"/../bad.mp3","/x//bad.mp3","/Phosphor/file.mp3","/x/.. /file.mp3",
              "/x:bad.mp3","/x\\bad.mp3","/x/\xC0\x80.mp3","/a/b/c/d/e/f/g/h/i/x.mp3"}){
    strcpy(bad.path,p);
    bad.crc=music::hash(&bad,sizeof(bad)-4);
    CHECK(!music::valid(bad));
  }
  memset(bad.path,'x',sizeof(bad.path));
  bad.crc=music::hash(&bad,sizeof(bad)-4);CHECK(!music::valid(bad));
  music::Header oversized{0x31444850,1,256,1,10001,0,0,0};
  oversized.crc=music::hash(&oversized,28);CHECK(!music::valid(oversized,32+10001*256));
  media::boot(true);booted();
  radioOwns=true;tick();CHECK(!spaceCalls);
  radioOwns=false;tick();tick();CHECK(spaceCalls==1 && snapshot().details.capacity);
  pagination();
  add("0:/","Music",AM_DIR);
  add("0:/","Phosphor",AM_DIR);
  add("0:/","hidden.mp3",AM_HID);
  add("0:/","10.mp3");add("0:/","2.mp3");
  add("0:/","../x.mp3"); add("0:/",string(235,'a')+".mp3");
  add("0:/Music","Album",AM_DIR);
  for(int i=9999;i>=0;--i)add("0:/Music/Album",std::to_string(i)+".mp3");
  act(Action::Open);
  CHECK(snapshot().count==3 && media::directory(0) && !strcmp(media::path(1),"/2.mp3"));
  act(Action::Next);act(Action::Toggle);
  CHECK(playing);
  int before=stops;
  for(auto a:{Action::Up,Action::Back,Action::Root,Action::Forward}){
    act(a);CHECK(playing && snapshot().index==1 && stops==before);
  }
  act(Action::Toggle);act(Action::Back);
  CHECK(snapshot().mode==Mode::Paused && snapshot().index==1 && stops==before);
  act(Action::Toggle);
  playing=false;eof();tick();radioOwns=true;yieldToRadio(audio);tick();
  CHECK(!playing && snapshot().mode==Mode::Browse && snapshot().index==1);
  before=stops;
  act(Action::Open);act(Action::Stop);act(Action::Next);act(Action::Previous);
  CHECK(radioOwns && stops==before && snapshot().index==1);
  request(Action::Toggle);++intent;tick();CHECK(radioOwns && !playing);
  act(Action::Toggle);CHECK(playing && !radioOwns);
  act(Action::Toggle);
  for(int i=0;i<50;++i)act(Action::Open);
  CHECK(snapshot().mode==Mode::Paused && stops==before);
  act(Action::Toggle);act(Action::Open);CHECK(playing && snapshot().index==1);

  playing=false; eof(); tick();request(Action::Back);tick();tick();
  CHECK(playing && snapshot().index==2);
  playing=false; eof(); tick();act(Action::Stop);tick();CHECK(!playing);
  act(Action::Toggle);playing=false;tick();tick();CHECK(snapshot().mode==Mode::Invalid && !playing);
  act(Action::Toggle);act(Action::Cycle);
  playing=false;eof();tick();tick();tick();CHECK(playing && snapshot().index==2);
  act(Action::Cycle);playing=false;eof();tick();tick();settle();tick();CHECK(playing && snapshot().index==1);
  act(Action::Cycle);playing=false;eof();tick();tick();settle();tick();CHECK(playing);
  auto old=snapshot().generation;
  playing=false;eof();tick();
  storage(Storage::Eject,old);storage(Storage::Mount,old);request(Action::Next);
  now+=10001;CHECK(snapshot().card==State::Delayed);
  tick();CHECK(snapshot().card==State::Safe && !playing && !descriptors);
  act(Action::Close);act(Action::Open);CHECK(mounts==1);
  card(Storage::Mount);
  storage(Storage::Eject,old);tick(); CHECK(snapshot().card==State::Ready && !playing);
  act(Action::Next);act(Action::Toggle);act(Action::Toggle);
  CHECK(snapshot().mode==Mode::Paused);card(Storage::Eject);CHECK(!playing);
  missing=true;card(Storage::Mount);CHECK(snapshot().card==State::NoCard);
  missing=false;card(Storage::Mount);
  act(Action::Toggle);act(Action::Toggle);
  CHECK(snapshot().count==64);
  act(Action::Toggle);for(int i=0;i<3;++i)act(Action::Cycle);
  playing=false;eof();tick();tick();settle();tick();
  CHECK(playing && snapshot().count==64 && snapshot().details.page==155 && snapshot().index==57);
  CHECK(!strcmp(media::path(57),"/Music/Album/9977.mp3"));
  act(Action::Previous);CHECK(snapshot().index==56);
  act(Action::Next);CHECK(snapshot().index==57);
  act(Action::Cycle);CHECK(snapshot().order==Order::Linear);
  playing=false;eof();tick();tick();tick();CHECK(playing && snapshot().index==58);
  act(Action::Stop);act(Action::Up);act(Action::Toggle);
  for(int n=0;n<63;++n)act(Action::Next);
  act(Action::Toggle);playing=false;eof();tick();tick();settle();tick();
  CHECK(playing && !strcmp(media::path(snapshot().index),"/Music/Album/64.mp3"));
  act(Action::Stop);act(Action::Back);
  act(Action::Forward);act(Action::Forward);CHECK(!strcmp(media::path(0),"/Music/Album/128.mp3"));
  act(Action::Back);CHECK(!strcmp(media::path(0),"/Music/Album/64.mp3"));
  tree["0:/Music/Album"][9999-64].fsize++;
  CHECK(!media::fresh(0));
  request(Action::Root);tick();act(Action::Toggle);request(Action::Toggle);tick();
  CHECK(descriptors);card(Storage::Eject);CHECK(!descriptors);
  auto mountedFree = freeBytes >> 20;
  card(Storage::Mount);act(Action::Rebuild);
  CHECK(media::details().tracks==10000 && media::details().indexed);
  CHECK(snapshot().details.available==mountedFree);
  int queries=spaceCalls;
  for(int i=0;i<10;++i){snapshot();media::details();}
  CHECK(spaceCalls==queries);
  act(Action::Next);act(Action::Toggle);before=stops;
  act(Action::Back);act(Action::Library);
  CHECK(playing && snapshot().index==1 && before==stops);
  act(Action::Stop);act(Action::Previous);
  act(Action::Toggle);act(Action::Cycle);act(Action::Cycle);act(Action::Cycle);
  playing=false;eof();tick();tick();settle();tick();
  CHECK(playing && snapshot().index==23);
  act(Action::Stop);
  auto prior=files;
  full=true;act(Action::Update);CHECK(prior==files && media::details().problem);full=false;
  readonly=true;act(Action::Rebuild);CHECK(prior==files && snapshot().count==3);readonly=false;
  request(Action::Rebuild);for(int i=0;i<700;++i)tick();
  act(Action::Root);CHECK(!descriptors && snapshot().count==3);
  CHECK(snapshot().details.available==mountedFree);
  request(Action::Rebuild);for(int i=0;i<700;++i)tick();
  full=true;settle();full=false;
  CHECK(!descriptors && media::details().problem);
  CHECK(snapshot().details.available==mountedFree);
  CHECK(files.at("0:/Phosphor/Library/music.idx")==prior.begin()->second);
  request(Action::Update);
  for(int i=0;i<700;++i)tick();
  CHECK(descriptors);card(Storage::Eject);CHECK(!descriptors);
  CHECK(!media::details().capacity);
  full=true;card(Storage::Mount);full=false;
  CHECK(snapshot().details.capacity && !snapshot().details.available);
  CHECK(snapshot().details.indexed && media::details().tracks==10000);
  act(Action::Close);
  request(Action::Open);
  booted();
  CHECK(snapshot().card==State::Checking);
  tick();
  CHECK(snapshot().card==State::Checking);
  settle();
  CHECK(snapshot().card==State::Ready && snapshot().details.indexed && snapshot().details.tracks==10000);
  act(Action::Library);CHECK(media::details().tracks==10000);
  tree["0:/Music/Album"][3].ftime++;
  act(Action::Update);CHECK(files.size()==2 && files.at("0:/Phosphor/Library/music.b")[12]==2);
  files["0:/Phosphor/Library/music.b"][55]^=1;
  card(Storage::Mount);
  CHECK(snapshot().details.available==freeBytes>>20);
  CHECK(snapshot().details.indexed && media::details().tracks==10000);
  act(Action::Close);
  request(Action::Open);
  booted();
  CHECK(snapshot().card==State::Checking);
  tick();
  CHECK(snapshot().card==State::Checking);
  settle();
  CHECK(snapshot().card==State::Ready && snapshot().details.indexed && snapshot().details.tracks==10000);
  act(Action::Library);CHECK(media::details().tracks==10000);
  files["0:/Phosphor/Library/music.idx"].resize(33);
  card(Storage::Mount);act(Action::Library);CHECK(snapshot().count==3 && media::details().problem);
  files["0:/Phosphor/Library/music.idx"].assign(128,99);
  files["0:/Phosphor/Library/music.b"].assign(128,99);
  prior=files;act(Action::Rebuild);CHECK(media::details().problem && prior==files);
  act(Action::Next);act(Action::Toggle);act(Action::Toggle);
  missing=true;now+=2000;tick();CHECK(!playing && snapshot().card==State::NoCard);
  missing=false;card(Storage::Mount);
  act(Action::Close);auto n=stops;card(Storage::Eject);card(Storage::Mount);CHECK(stops==n);
  navigation();
  recursivePlayback();
  agendaView();
  badUnmount=true;card(Storage::Eject);CHECK(snapshot().card==State::Locked);
  card(Storage::Mount);CHECK(snapshot().card==State::Locked);
  int priorSamples=librarySnapshots,priorFailures=failedEvents;
  CHECK(!media::openBrowser() && unavailableEvents==1);
  CHECK(librarySnapshots==priorSamples && failedEvents==priorFailures);
  puts("Media ownership, catalog, pagination and FAT fault tests passed.");
}
