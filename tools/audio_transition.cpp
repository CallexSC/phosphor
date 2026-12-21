#include <atomic>
#include <mutex>
#include <thread>
#include <cassert>
#include <string>
#include <cstring>
#include <chrono>
using namespace std::chrono_literals;
unsigned picks;
unsigned esp_random(){return ++picks;}
// STATE
void spectrumFeed(int16_t*,int){}
bool beepActive(){return false;}
void beepMix(int16_t*,int,bool){}
// PCM
// The production weak callback is installed in this fixture.
#pragma warning(disable:4551)
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)
#define pdMS_TO_TICKS(x) x
#define portMAX_DELAY -1
#define pdTRUE true
bool xSemaphoreTake(std::mutex& m,int){m.lock();return true;}
void xSemaphoreGive(std::mutex& m){m.unlock();}
void vTaskDelay(int){}
thread_local int task;
int xTaskGetCurrentTaskHandle(){return task;}
enum {AUDIO_NONE,AUDIO_LOCALFILE,WEB,CODEC_NONE,CODEC_OGG,MP3,ST_NONE,FORMAT_NONE};
std::atomic<bool> entered,releaseOutput,waiting;
int connections,failures;
uint32_t now,latency;
uint32_t millis(){return now;}
bool success=true,stopDuring;
void Radio_Stop();
struct Audio {
 std::mutex mutex_audioTask;
 std::atomic<bool> m_f_running{},m_f_stream{};
 int m_audioTaskHandle=1,m_validSamples=0,m_codec=0,m_dataMode=0,m_audioCurrentTime,m_audioFileDuration,m_streamType,m_playlistFormat;
 bool m_f_lockInBuffer;
 int m_filterBuff[1];
 struct {int count;} m_plCh;
 struct Client {bool connected(){return false;}void stop(){}} *m_client=nullptr;
 struct File {bool open=false;operator bool(){return open;}void close(){open=false;}} m_audiofile;
 int16_t source=0,observed=0;
 bool selfStop=false,block=false;
 int getAudioCurrentTime(){return 0;}
 bool isRunning(){return m_f_running;}
 int inBufferFilled(){return 0;}
 void destroy_decoder(){assert(!entered || releaseOutput);source=0;}
 void playChunk(){
   int16_t sample=source;
   if(block){entered=true;while(!releaseOutput) std::this_thread::yield();}
   assert(source==sample);observed=sample;
   bool go=false;audio_process_i2s(&sample,1,&go);assert(go);
 }
 void playAudioData(){if(selfStop)stopSong();else playChunk();}
 uint32_t stopSong();
 void performAudioTask();
 bool connecttohost(const char*){
   waiting=true;stopSong();assert(!decoded && !m_plCh.count && !m_audiofile.open);
   now+=latency;++connections;if(stopDuring)Radio_Stop();
   if(success){source=connections;m_dataMode=WEB;m_codec=MP3;m_f_running=m_f_stream=true;}
   return success;
 }
} engine,*audio=&engine;
// ENGINE
namespace player {
 void yieldToRadio(Audio& a){if(a.m_audiofile.open)a.stopSong();}
 void serviceStorage(Audio&){}
 bool pump(Audio&){return false;}
}
namespace settings {
 struct Entry{std::string url;};
 Entry station(int i){return {std::to_string(i)};}
 int stationCount(){return 4;}
}
void strlcpy(char* d,const char* s,size_t){strcpy_s(d,256,s);}
void amp(bool){}
std::mutex title_mx;
char title[160];
bool shutdownAudio;
uint32_t ramp_ms,last_ok_ms,last_sound_ms;
int retries;
enum class DiagEvent { RadioConnectFail, RadioGap, RadioStall };
void Diag_Event(DiagEvent e,int=0,int=0){if(e==DiagEvent::RadioConnectFail)++failures;}
bool Radio_On();
// COMMANDS
void poll(){
// POLL
}
void decode(){task=1;engine.performAudioTask();task=0;}
int main(){
 using namespace radioDancers;
 selection.set(Random);
 auto face=[](){return selection.active(Radio_On()||Radio_State()==RadioState::Failed,Radio_Session());};
 for(bool paused:{false,true}){
   engine.m_audiofile.open=true;engine.m_dataMode=AUDIO_LOCALFILE;engine.m_f_running=!paused;
   Radio_Play(0);poll();assert(!engine.m_audiofile.open && Radio_On() && Radio_Busy());
   assert(Radio_TakeLocal(Radio_Intent()) && !Radio_On() && !engine.m_f_running);
 }
 now=0xfffffff0;latency=12000;Radio_Play(0);poll();
 auto serial=Radio_Session();auto style=face();
 assert(last_ok_ms==now && !retries);
 decode();assert(decoded);
 engine.m_validSamples=1;engine.m_plCh.count=4;engine.block=true;waiting=false;
 int old=connections;
 std::thread worker(::decode);while(!entered)std::this_thread::yield();
 Radio_Play(1);std::thread owner(poll);while(!waiting)std::this_thread::yield();
 std::this_thread::sleep_for(150ms);assert(connections==old && engine.source==old);
 releaseOutput=true;worker.join();owner.join();engine.block=false;
 assert(engine.observed==old && !decoded && Radio_State()==RadioState::Connecting);
 decode();poll();assert(engine.observed==old+1 && Radio_State()==RadioState::Playing);
 for(int cycle=0;cycle<2;++cycle){
   success=false;latency=cycle?0:10000;int before=connections;
   for(int i=1;i<=4;++i){
     now+=9000;poll();assert(retries==i-1 && Radio_Busy());++now;poll();
     assert(retries==i && face()==style && Radio_Session()==serial);
     if(i<4)assert(last_ok_ms==now && Radio_On() && Radio_State()==RadioState::Connecting);
   }
   assert(connections==before+3 && want_on && !Radio_On() && !Radio_Busy() && Radio_State()==RadioState::Failed);
   success=true;if(cycle)Radio_Play(2);else Radio_Toggle();
   assert(Radio_On() && Radio_Busy());poll();
   assert(!retries && connections==before+4 && face()==style && Radio_Session()==serial);
   decode();poll();assert(Radio_State()==RadioState::Playing);
 }
 assert(failures==6 && picks==1);
 engine.selfStop=true;decode();assert(!engine.m_f_running && engine.source);
 stopDuring=true;Radio_Play(1);poll();assert(!Radio_On() && Radio_Busy());poll();
 assert(!Radio_Busy() && !want_on && !engine.source);
 stopDuring=false;Radio_Toggle();poll();face();assert(picks==2 && Radio_Session()==serial+1);
}
