#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <string>
#include <cassert>
#include <cstdint>
using std::min;
using std::max;
#define PI 3.14159265f
#define constrain(v,a,b) std::clamp(v,a,b)
#define localtime_r(t,out) localtime_s(out,t)
uint32_t now;
uint32_t millis(){return now;}
unsigned esp_random(){return rand();}
bool Motion_Ok(){return false;}
void Motion_Gravity(float&,float&,float&){}
float Motion_Shake(){return 0;}
bool Motion_TakeKnock(){return false;}
bool SettingsUi_Holidays(){return false;}
namespace theme {enum {C64,AMIGA};int current(){return -1;}}
enum class RetroArt{Snow};
bool RetroScene_Begin(RetroArt){return false;}
const int16_t *RetroScene_Params(RetroArt){return nullptr;}
void RetroScene_WindowLit(bool){}
void RetroScene_End(const char*){}
void RetroScene_Stir(float){}
const char* L(const char* en,const char*){return en;}
std::string screen;
namespace vfd {
constexpr int W=640,DIM_INK=1,LIT_INK=2;
void clear(){screen.clear();}
int textWidth(const char*s,int p){return strlen(s)*6*p;}
void text(const char*s,int,int,int,int){screen+=s;}
}
// PX
namespace px {
uint8_t rows[H][W],(*buf)[W]=rows;
void present(){assert(get(0,0)!=255);screen="scene";}
}
int failed,calls,live,events,mask,particles;
enum class DiagEvent {SnowAllocation};
void Diag_Event(DiagEvent,int n,int code){++events;mask=code;particles=n;}
void *ps_calloc(size_t n,size_t size){
 if(++calls==failed)return nullptr;
 ++live;return calloc(n,size);
}
void *ps_malloc(size_t n){return ps_calloc(1,n);}
void release(void*p){if(p)--live;std::free(p);}
#define free release
// SNOW
int main(int argc,char**argv){
 failed=atoi(argv[1]);now=UINT32_MAX-100;
 for(int i=0;i<2;++i){
   calls=0;screen="stale";Snowglobe_Draw("12:34");
   assert(screen=="SNOW UNAVAILABLERETRYING12:34" && !live && calls==3);
   assert(events==i+1 && mask==(1<<(failed-1)) && particles==(i?170:420));
   Snowglobe_Tap(1,1);Snowglobe_Stir(1);Snowglobe_Hold();
 }
 now+=4999;failed=0;
 for(int i=0;i<2;++i){Snowglobe_Draw("");Snowglobe_Hold();}
 assert(events==2 && calls==3 && !live);
 ++now;
 for(int i=0;i<2;++i){
   Snowglobe_Draw("12:34");assert(screen=="scene12:34" && !mask && events==3+i && live==3*(i+1));
   Snowglobe_Draw(nullptr);assert(screen=="scene" && events==3+i);
   Snowglobe_Hold();
 }
}
