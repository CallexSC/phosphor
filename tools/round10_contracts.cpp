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
constexpr int FLAKES=420;
#undef free
// LIMITS
enum class RadioState {Connecting,Playing,Failed};
using portMUX_TYPE=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0;
bool locked;
void portENTER_CRITICAL(int*){assert(!locked);locked=true;}
void portEXIT_CRITICAL(int*){assert(locked);locked=false;}
constexpr int MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_SPIRAM=4,MALLOC_CAP_DMA=8;
struct multi_heap_info_t {uint32_t total_free_bytes,minimum_free_bytes,largest_free_block;};
void heap_caps_get_info(multi_heap_info_t *i,uint32_t caps){*i={caps*10,caps,caps*2};}
uint32_t heap_caps_get_total_size(uint32_t caps){return caps*20;}
uint64_t esp_timer_get_time(){return uint64_t(now)*1000;}
// QUEUE
#define free release
// ALLOCATE
#undef free
void checkQueue(){
  enabled=true;
  for(now=1;now<=25;++now) Diag_Memory(DiagPhase::RadioChange);
  enqueue({26,DiagEvent::Stack,{}});
  assert(buffer.count==48 && buffer.overwritten==3);
  Record a,b;
  assert(pop(b) && b.event==DiagEvent::HeapDetail && b.ms==2); // orphan
  for(int t=3;t<=25;++t){
    assert(pop(a) && pop(b) && a.ms==t && b.ms==t);
    assert(a.event==DiagEvent::Memory && b.event==DiagEvent::HeapDetail);
    assert(a.v[0]==int(DiagPhase::RadioChange) && b.v[0]==a.v[0]);
    assert(a.v[1]==30 && a.v[4]==60 && a.v[6]==90 && b.v[3]==12 && b.v[4]==9);
  }
  assert(pop(a) && a.event==DiagEvent::Stack && !pop(a) && !locked);
}
RadioState rstate=RadioState::Connecting;
std::atomic<bool> decoded{false};
int retries,station,connections,gaps,stalls;
uint32_t last_ok_ms,last_sound_ms;
struct Engine {
  bool isRunning(){return true;}
  int inBufferFilled(){return 23;}
  void stopSong(){assert(connections==MAX_RETRIES);}
} engine,*audio=&engine;
void Diag_Event(DiagEvent e,int,int b){if(e==DiagEvent::SnowAllocation)return; assert(b==23); ++(e==DiagEvent::RadioGap?gaps:stalls);}
void connect(int){++connections;rstate=RadioState::Connecting;}
void poll(){
  // WATCH
}
int main(){
  checkQueue();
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
