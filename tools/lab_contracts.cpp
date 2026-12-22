#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <atomic>

int mode = 0, events = 0;
constexpr int ADC_CHANNEL_3 = 3, ESP_OK = 0, adc1_handle = 1, cali_handle = 2;
constexpr float battery_divider = 3;
using esp_err_t = int;
int adc_oneshot_read(int,int,int *v) { *v=1900; return mode==1; }
int adc_cali_raw_to_voltage(int,int,int *v) { *v=1367; return mode==2; }
enum class DiagEvent { BatteryState, BatteryRaw, BatteryFilter, ToneRequest, ToneAccept,
                       ToneMix, ToneReject, ToneCancel };
DiagEvent last;
int source, detail, depth, stops;
using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
constexpr float PI = 3.14159265f;
using std::min;
using std::max;
int constrain(int v,int lo,int hi) { return std::clamp(v,lo,hi); }
void portENTER_CRITICAL(int*) { assert(depth++==0); }
void portEXIT_CRITICAL(int*) { assert(--depth==0); }
void Diag_Event(DiagEvent e,int a,int b) {
  assert(!depth);
  ++events;
  last=e;
  source=a;
  detail=b;
}
std::atomic<bool> ready{false}, shutdownAudio{false};
int volume_pct=60;
void Radio_Stop() { assert(!depth); ++stops; }
uint32_t millis() { return 100; }
uint8_t Adc_GetBatteryLevel();
#include <cmath>
#include <cstdlib>
// PRODUCTION
int main()
{
  clockTest::run();
  assert(backlightDuty(-1)==256 && backlightDuty(0)==256);
  assert(backlightDuty(5)==150 && backlightDuty(100)==0);
  for(int n=1;n<=101;n++)
    assert(backlightDuty(n)<=150 && backlightDuty(n)<=backlightDuty(n-1));

  WakeGuard guard;
  assert(guard.touchAllowed(false,0) && !guard.touchAllowed(true,0));
  guard.shutdown(UINT32_MAX-100);
  assert(!guard.touchAllowed(false,1898) && guard.touchAllowed(false,1899));
  assert(!guard.touchAllowed(true,3000));
  guard.shutdown(3000);
  assert(!guard.touchAllowed(false,4999) && guard.touchAllowed(false,5000));

  for(mode=1;mode<=2;mode++) {
    int raw;
    assert(Adc_GetBatteryVoltage(&raw)==0 && raw==-1);
    Adc_Update();
    assert(Adc_GetSmoothedVoltage()==0);
  }
  assert(events==2);
  mode=0;
  Adc_Update();
  const auto &s=Adc_Snapshot();
  assert(s.seed && s.sequence==3 && s.valid==8 && s.raw==1900 && s.inputMv==1367 && s.terminalMv==4101 && s.filteredMv==4101);
  assert(events==5 && Adc_GetBatteryLevel()==95 && !Adc_IsCharging());
  assert(curvePercent(3)==0 && curvePercent(4.2f)==100);
  mode=2;
  Adc_Update();
  assert(!s.seed && !s.valid && s.filteredMv==4101);
  mode=0;
  Adc_Update();
  assert(!s.seed && s.valid==8 && s.filteredMv==4101);
  assert(Adc_GetBatteryLevel()==95);

  Radio_Beep(ToneSource::TimerEnd,1318,110,2,90);
  assert(last==DiagEvent::ToneReject && !detail && !beepActive());
  ready=true;
  events=0;
  Radio_Beep(ToneSource::TimerEnd,1318,110,2,90);
  assert(events==2 && last==DiagEvent::ToneAccept && source==1);
  int16_t samples[960]{};
  for(int n=0;n<31;++n) {
    assert(beepActive());
    beepMix(samples,480,true);
    bool silent=std::all_of(samples,samples+960,[](int s){return s==0;});
    assert(silent==(n>=11 && n<20));
  }
  assert(!beepActive() && last==DiagEvent::ToneMix && source==1);
  Radio_Beep(ToneSource::StudyPair,1046,120,2,110);
  Radio_SetShutdown(true);
  assert(!beepActive() && stops==1 && last==DiagEvent::ToneCancel && source==24);
  Radio_Beep(ToneSource::Alarm,1046,140,3,90);
  assert(last==DiagEvent::ToneReject && detail==1 && !beepActive());
  Radio_SetShutdown(false);
  assert(!beepActive());
  Radio_Beep(ToneSource::Volume,880,60,1,120);
  assert(beepMix(samples,480,false)==4 && last==DiagEvent::ToneMix);

  float coordinate;
  assert(location::number("-90",90,coordinate) && coordinate==-90);
  assert(location::number("180",180,coordinate) && coordinate==180);
  for (auto bad : {"", "nan", "90.1", "5a", "1.1.1", "1e9"})
    assert(!location::number(bad,90,coordinate));
  using namespace rtcCalendar;
  uint8_t r[]={0,0,0,0,0x59,0x59,0x23,0x29,4,0x02,0x24};
  assert(decode(r)==1709251199);
  uint8_t calendar[]={4,0x59,0x59,0x23,0x29,0,0x02,0x24};
  for (int failure=0; failure<=6; ++failure) {
    int step=0;
    uint8_t chip[11]{};
    auto read = [&](uint8_t *out) {
      if (++step==failure) return false;
      for(int i=0;i<11;i++) out[i]=chip[i];
      return true;
    };
    auto write = [&](uint8_t *data,int n) {
      if (++step==failure) return false;
      for(int i=1;i<n;i++) chip[data[0]+i-1]=data[i];
      return true;
    };
    assert(persist(1709251199,calendar,read,write)==(failure==0));
    if(failure>0 && failure<6) assert(retained(chip)<0);
    if(!failure) {
      for(int i=0;i<256;i++) {
        chip[3]=uint8_t(i);
        assert((retained(chip)>=0)==(i==utcV2));
      }
      chip[3]=utcV2;
      chip[8]=4;
      assert(retained(chip)<0);
      assert(persist(1709251199,calendar,read,write));
      assert(retained(chip)==1709251199);
    }
  }
  r[10]=0x26;
  assert(decode(r)==-1);
  r[7]=0x28;
  r[4]|=128;
  assert(decode(r)==-1);
  r[4]=0x1a;
  assert(decode(r)==-1);
  r[4]=0;
  r[0]=0x20;
  assert(decode(r)==-1);
  assert(offset(0)==86400 && offset(255)==86400);
  for(int off=-43200;off<=50400;off+=900) assert(offset(tag(off))==off);
  assert(seconds(2026,1,1,1,0,0)-offset(tag(3600))==1767225600LL);
  puts("Backlight, shutdown guard, tone mixer, ADC faults and RTC calendar passed.");
}
