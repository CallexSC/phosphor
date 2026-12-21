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
int callbacks,observed;
std::atomic<bool> entered,releaseOutput,waiting;
bool holdCallback;
void holdOutput(){
  entered=true;
  while(!releaseOutput)std::this_thread::yield();
}
void spectrumFeed(int16_t* sample,int){
  ++callbacks;
  observed=*sample;
  if(holdCallback)holdOutput();
}
bool beepActive(){return false;}
void beepMix(int16_t*,int,bool){}
// PCM
// Model optional weak symbols as installed function pointers.
auto stoppedHook=&audio_source_stopped;
auto pcmHook=&audio_process_i2s;
#define audio_source_stopped stoppedHook
#define audio_process_i2s pcmHook
#define IRAM_ATTR
#define AUDIO_LOG_ERROR(...)
#define SR_48K
enum {ESP_OK,ESP_ERR_TIMEOUT,ESP_ERR_INVALID_ARG,ESP_ERR_INVALID_STATE};
enum {LEFTCHANNEL,RIGHTCHANNEL};
void i2s_channel_disable(int){}
void i2s_channel_enable(int){}
void i2s_channel_reconfig_std_clock(int,void*){}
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
 struct {
   int count,validSamples,sampleSize,err,i,samples48K;
   size_t i2s_bytesConsumed;
   int16_t *sample[2],*s2;
 } m_plCh;
 struct Buffer {
   int16_t samples[4];
   int16_t *get(){return samples;}
   int16_t& operator[](int i){return samples[i];}
 } m_outBuff,m_samplesBuff48K;
 struct {struct {int sample_rate_hz=48000;} clk_cfg;} m_i2s_std_cfg;
 int m_i2s_tx_handle=0,m_corr=1,m_channels=2;
 bool m_f_forceMono=false;
 int getChannels(){return 2;}
 void computeVUlevel(int16_t*){}
 void IIR_filterChain0(int16_t*){}
 void IIR_filterChain1(int16_t*){}
 void IIR_filterChain2(int16_t*){}
 void Gain(int16_t*){}
 int resampleTo48kStereo(int16_t* p,int frames){
   memcpy(m_samplesBuff48K.get(),p,frames*4);return frames;
 }
 struct Client {bool connected(){return false;}void stop(){}} *m_client=nullptr;
 struct File {bool open=false;operator bool(){return open;}void close(){open=false;}} m_audiofile;
 int16_t source=0;
 bool selfStop=false,block=false;
 int getAudioCurrentTime(){return 0;}
 bool isRunning(){return m_f_running;}
 int inBufferFilled(){return 0;}
 void destroy_decoder(){assert(!entered || releaseOutput);source=0;}
 void playChunk();
 bool partial=false;
 int i2s_channel_write(int,int16_t* samples,size_t bytes,size_t* used,int){
   if(block)holdOutput();
   assert(*samples==source);
   *used=partial?4:bytes;return partial?ESP_ERR_TIMEOUT:ESP_OK;
 }
 void playAudioData(){
   if(selfStop){stopSong();return;}
   for(auto& sample:m_outBuff.samples)sample=source;
   m_validSamples=2;playChunk();
 }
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
 auto face=currentDancers;
 for(bool paused:{false,true}){
   engine.m_audiofile.open=true;engine.m_dataMode=AUDIO_LOCALFILE;engine.m_f_running=!paused;
   Radio_Play(0);poll();assert(!engine.m_audiofile.open && Radio_On() && Radio_Busy());
   assert(Radio_TakeLocal(Radio_Intent()) && !Radio_On() && !engine.m_f_running);
 }
 now=0xfffffff0;latency=12000;Radio_Play(0);poll();
 auto serial=Radio_Session();auto style=face();
 assert(last_ok_ms==now && !retries);
 enum Hold {Callback,FirstWrite,PartialWrite};
 for(auto phase:{Callback,FirstWrite,PartialWrite}){
   bool pending=phase==PartialWrite;
   holdCallback=phase==Callback;
   entered=false;releaseOutput=false;waiting=false;
   engine.partial=pending;
   if(pending){
     decode();assert(decoded && engine.m_plCh.count==2 && engine.m_validSamples==1);
   }
   engine.partial=false;engine.block=!holdCallback;
   int old=connections,count=callbacks;
   std::thread worker(::decode);while(!entered)std::this_thread::yield();
   assert(decoded && callbacks==count+!pending);
   Radio_Play(1-Radio_Station());std::thread owner(poll);while(!waiting)std::this_thread::yield();
   std::this_thread::sleep_for(150ms);assert(connections==old && engine.source==old);
   releaseOutput=true;worker.join();owner.join();engine.block=holdCallback=false;
   assert(observed==old && !decoded && Radio_State()==RadioState::Connecting);
   decode();poll();assert(observed==old+1 && Radio_State()==RadioState::Playing);
 }
 // Successful outer reconnect renews retries only on PCM.
 now+=9001;poll();assert(retries==1 && !decoded && Radio_State()==RadioState::Connecting);
 decode();poll();assert(!retries && Radio_State()==RadioState::Playing && face()==style);
 // Library reconnect without an outer dispatch still crosses the boundary.
 decode();assert(decoded);engine.connecttohost(url_cur);assert(!decoded);
 decode();poll();assert(observed==connections && face()==style);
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
