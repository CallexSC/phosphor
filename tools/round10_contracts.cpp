#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdlib>
uint32_t now;
uint32_t millis(){return now;}
constexpr int W=320,H=86;
int fail, calls, live;
void *ps_calloc(size_t n,size_t size){
  if (++calls==fail) return nullptr;
  ++live;
  return calloc(n,size);
}
void *ps_malloc(size_t size){return ps_calloc(1,size);}
void release(void *p){if(p)--live; std::free(p);}
#define free release
// ALLOCATE
#undef free
// LIMITS
enum class RadioState {Connecting,Playing,Failed};
enum class DiagEvent {RadioGap,RadioStall};
RadioState rstate=RadioState::Connecting;
std::atomic<bool> decoded{false};
int retries,station,connections,gaps,stalls;
uint32_t last_ok_ms,last_sound_ms;
struct Engine {
  bool isRunning(){return true;}
  int inBufferFilled(){return 23;}
  void stopSong(){assert(connections==MAX_RETRIES);}
} engine,*audio=&engine;
void Diag_Event(DiagEvent e,int,int b){assert(b==23); ++(e==DiagEvent::RadioGap?gaps:stalls);}
void connect(int){++connections;rstate=RadioState::Connecting;}
void poll(){
  // WATCH
}
int main(){
  uint8_t *p=nullptr,*m=nullptr;
  for(fail=1;fail<=3;++fail){
    calls=0; now+=5000;
    assert(!allocateSnow<420>(p,m,flakes) && !p && !m && !flakes && !live);
    assert(!allocateSnow<420>(p,m,flakes) && calls==3);
  }
  fail=0;
  now+=5000;
  assert(allocateSnow<420>(p,m,flakes) && live==3 && !flakes[419].state);
  release(p);release(m);release(flakes);
  last_ok_ms=now=UINT32_MAX-400;
  now+=9000;poll();assert(!connections);
  ++now;poll();assert(connections==1 && retries==1);
  decoded=true;poll();assert(!retries && rstate==RadioState::Playing);
  now+=500;decoded=true;poll();assert(gaps==1);
  connections=0;
  for(int i=0;i<=MAX_RETRIES;++i){now+=9001;poll();}
  assert(rstate==RadioState::Failed && connections==3 && stalls==5);
}
