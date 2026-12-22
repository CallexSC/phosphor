#pragma once
#include "StorageRevision.h"
#include "Brightness.h"
#include <cmath>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_flash.h>
#include <esp_littlefs.h>
#include <esp_heap_caps.h>
#include <esp_psram.h>
#include <esp_timer.h>
#include <freertos/idf_additions.h>
#include "../../../core/Assets.h"
#include "../../../core/Release.h"
#include "../../../core/Board.h"
#include "LocalPlayer.h"
#include "Settings.h"
#include "Startup.h"
#include "Vfd.h"

namespace diagnostics {
using namespace vfd;
enum Page { Closed, Cpu, Ram, Psram, Storage, System, Battery, Power };
static int page, offset;
static bool fresh;
static uint32_t sampled;
struct Volume { uint32_t used, total; };
// All three changing values belong to the same heap_caps_get_info snapshot.
static bool validHeap(const multi_heap_info_t &info, uint32_t capacity)
{
  return capacity && info.total_free_bytes <= capacity &&
         info.minimum_free_bytes <= info.total_free_bytes &&
         info.largest_free_block <= info.total_free_bytes;
}
struct Data {
  int load[2];
  float chip;
  uint32_t mhz, seconds, physical, minimum, largest, revision, reset;
  Volume heap, volumes[4];
  uint32_t dmaFree, dmaMin, dmaLargest;
  bool dmaValid;
  const char *model, *slot;
};
static Data data;
static char values[6][26];

// Refresh on each Power draw, independently of the cached telemetry interval.
static void brightnessRows()
{
  const auto &p = brightness::policy;
  snprintf(values[2], sizeof values[2], "%d / %d / %d", board().brightness(),
           p.effective(board().requestedBrightness(), board().displayOn()), board().appliedBrightness());
  if (p.nightManual) snprintf(values[3], sizeof values[3], "%s", L("MANUAL","ELLE"));
  else snprintf(values[3], sizeof values[3], p.night<0 ? "-" : "%d%%", p.night);
  snprintf(values[4], sizeof values[4], "%s", !p.low ? "-" : p.manual ? L("MANUAL","ELLE") : "10%");
}

static void powerSample()
{
  const auto &s = Adc_Snapshot();
  auto put = [](int i, const char *fmt, auto... args) {
    snprintf(values[i], sizeof values[i], fmt, args...);
  };
  if (page == Battery) {
    put(0, "#%u  %d/8", unsigned(s.sequence), s.valid);
    put(1, s.valid ? "%d / %d" : "-", s.raw, s.inputMv);
    put(2, s.valid ? "%d" : "-", s.terminalMv);
    put(3, s.filteredMv ? "%d / %d%%" : "-", s.filteredMv, s.pct);
    const char *status = !s.sequence ? L("WAIT","BEKLE") :
        !s.valid ? L("INVALID","HATA") : millis()-s.at > 10000 ? L("STALE","ESKİ") :
        s.seed ? L("INIT","İLK") : L("FILTER","FİLTRE");
    if (s.filteredMv) put(4,"%s %u",status,unsigned(millis()-s.goodAt));
    else put(4,"%s -",status);
    put(5, s.interval ? "%u" : "-", unsigned(s.interval));
  } else {
    put(0,"#%u",unsigned(s.sequence));
    put(1,"%u / %u",unsigned(esp_timer_get_time()/1000000),unsigned(esp_reset_reason()));
    put(5,"%s",L("UNKNOWN","BİLİNMİYOR"));
  }
}

static const char *name(int i)
{
  const char *names[] = {L("< BACK","< GERİ"), "CPU", "RAM", "PSRAM",
                         L("STORAGE","DEPOLAMA"), L("SYSTEM","SİSTEM"),
                         L("BATTERY","PİL"), L("POWER","GÜÇ")};
  return names[i];
}

static void selectPage(int i)
{
  page = constrain(i, 0, int(Power));
  offset = constrain(page-3, 0, 3);
  fresh = false;
}

static int loadPercent(uint32_t idle, uint32_t elapsed)
{
  if (elapsed < 500000 || elapsed > 3000000 || idle > elapsed) return -1;
  return ((elapsed-idle)*100 + elapsed/2)/elapsed;
}

// Sample only from the visible panel. Use unsigned differences for the
// 32-bit ESP timer counters and discard gaps across visibility changes.
static void sample()
{
  if (page == Battery || page == Power) return powerSample();
  if (page == Cpu || page == System) data.model = ESP.getChipModel();
  if (page == Cpu) {
    static uint32_t last, idle[2];
    uint64_t us = esp_timer_get_time();
    data.seconds = us/1000000;

    for (int i=0; i<2; ++i) {
      data.load[i] = -1;
#if CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER && !CONFIG_FREERTOS_SMP
      uint32_t current = ulTaskGetIdleRunTimeCounterForCore(i);
      if (fresh) data.load[i] = loadPercent(current-idle[i], uint32_t(us)-last);
      idle[i] = current;
#endif
    }
    last = us;
    data.chip = temperatureRead();
    data.mhz = ESP.getCpuFreqMHz();
  } else if (page == Ram || page == Psram) {
    uint32_t caps = MALLOC_CAP_8BIT | (page == Ram ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM);
    multi_heap_info_t info{};
    heap_caps_get_info(&info, caps);
    uint32_t total = heap_caps_get_total_size(caps);
    data.heap = validHeap(info,total) ? Volume{total - info.total_free_bytes, total} : Volume{};
    data.minimum = info.minimum_free_bytes;
    data.largest = info.largest_free_block;
    if (page == Ram) {
      constexpr uint32_t dma = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
      heap_caps_get_info(&info,dma);
      uint32_t capacity = heap_caps_get_total_size(dma);
      data.dmaValid = validHeap(info,capacity);
      data.dmaFree = info.total_free_bytes;
      data.dmaMin = info.minimum_free_bytes;
      data.dmaLargest = info.largest_free_block;
    }
    if (page == Psram) data.physical = esp_psram_is_initialized() ? esp_psram_get_size() : 0;
  } else if (page == Storage) {
    auto *v = data.volumes;
    static bool captured;
    static uint32_t revision = UINT32_MAX;
    if (!captured) {
      captured = true;
      const auto *p = esp_ota_get_running_partition();
      if (p) {
        esp_partition_pos_t pos{p->address,p->size};
        esp_image_metadata_t meta{};
        if (esp_image_get_metadata(&pos,&meta)==ESP_OK && meta.image_len)
          v[0] = {meta.image_len,p->size};
      }
      assets::usage(v[1].used,v[1].total);
    }
    if (revision != storageRevision::value()) {
      revision = storageRevision::value();
      size_t used, total;
      v[2] = {};
      if (esp_littlefs_info("ffat",&total,&used)==ESP_OK) v[2] = {used,total};
    }
    auto view = player::snapshot();
    using media::State;
    auto d = view.details;
    v[3] = {};
    if ((view.card==State::Mounted || view.card==State::Ready || view.card==State::Empty)
        && d.available<=d.capacity)
      v[3] = {d.capacity-d.available,d.capacity}; // published whole MiB
  } else if (page == System) {
    data.revision = ESP.getChipRevision();
    data.reset = esp_reset_reason();
    const auto *p = esp_ota_get_running_partition();
    data.slot = p ? p->label : nullptr;
    if (esp_flash_get_physical_size(nullptr,&data.physical)!=ESP_OK) data.physical = 0;
  }
}

static const char *na() { return L("N/A","YOK"); }

static void line(int y, const char *label, const char *value)
{
  text(label,226,y,2,DIM_INK);
  int pitch = textWidth(label,2)+textWidth(value,2)>388 ? 1 : 2;
  text(value,626-textWidth(value,pitch),y,pitch,LIT_INK);
}

static void bar(int x,int y,int width,int pct)
{
  if (pct<0) return;
  rect(x,y,width,10,GHOST);
  rect(x,y,width*pct/100,10,HOT);
}

static int percent(Volume v)
{
  return v.total && v.used<=v.total ? int(uint64_t(v.used)*100/v.total) : -1;
}

static void draw()
{
  if (!page || !board().displayOn()) { fresh = false; return; }
  uint32_t now = millis();
  if (!fresh || (page!=System && now-sampled>=1000)) {
    sample();
    sampled = now;
    fresh = true;
  }
  char b[80];
  if (page == Battery || page == Power) {
    if (page == Power) brightnessRows();
    const char *battery[] = {L("SAMPLE / OK","ÖRNEK / OK"),L("RAW / PIN MV","HAM / PIN MV"),
      L("CALC MV","HESAP MV"),L("FILT MV / EST","FİLT MV / TAH"),
      L("GOOD AGE MS","YAŞ MS"),L("INTERVAL MS","ARALIK MS")};
    const char *power[] = {L("SAMPLE","ÖRNEK"),L("UP S / RESET","SÜRE S / KOD"),
      L("SET/EFF/CMD %","AYAR/ETK/KOM %"),L("NIGHT CAP","GECE SINIR"),
      L("LOW BATT","AZ PİL"),L("USB / CHARGE","USB / ŞARJ")};
    for (int i=0;i<6;i++) line(10+26*i,page==Battery ? battery[i] : power[i],values[i]);
    return;
  }
  auto &d = data;
  if (page == Cpu) {
    line(12,"CPU",d.model);
    for (int i=0;i<2;++i) {
      int y=40+26*i;
      snprintf(b,sizeof b,"%d%%",d.load[i]);
      line(y,i ? L("CORE 1","ÇEKİRDEK 1") : L("CORE 0","ÇEKİRDEK 0"),d.load[i]<0 ? na() : b);
      bar(395,y+2,150,d.load[i]);
    }
    snprintf(b,sizeof b,"%u MHz",unsigned(d.mhz));
    line(92,L("CLOCK","FREKANS"),b);
    snprintf(b,sizeof b,"%.1f C",d.chip);
    line(118,L("CHIP TEMP","ÇİP SICAKLIĞI"),std::isfinite(d.chip) ? b : na());
    snprintf(b,sizeof b,"%u:%02u:%02u",unsigned(d.seconds/3600),unsigned(d.seconds/60%60),unsigned(d.seconds%60));
    line(144,L("UPTIME","SÜRE"),b);
  } else if (page == Storage) {
    text(L("USED / TOTAL / FREE","DOLU / TOPLAM / BOŞ"),226,10,2,HOT_INK);
    const char *labels[] = {"APP",L("ASSETS","VARLIK"),"FFAT FS",L("SD AT MOUNT","SD BAĞLANINCA")};
    for (int i=0;i<4;++i) {
      auto v=d.volumes[i];
      int y=36+i*34, pct=percent(v);
      uint32_t scale=i==3 ? 1 : 1024;
      snprintf(b,sizeof b,"%u/%u/%u %s",unsigned(v.used/scale),unsigned(v.total/scale),
               unsigned((v.total-v.used)/scale),i==3 ? "MiB":"KiB");
      line(y,labels[i],pct<0 ? na() : b);
      bar(226,y+19,400,pct);
    }
  } else if (page == System) {
    line(10,L("VERSION","SÜRÜM"),FW_VERSION);
    line(34,L("BUILD","DERLEME"),PHOSPHOR_CONFIG);
    snprintf(b,sizeof b,"%s R%u",d.model,unsigned(d.revision));
    line(58,"CPU",b);
    snprintf(b,sizeof b,"%u MiB",unsigned(d.physical>>20));
    line(82,"FLASH",d.physical ? b : na());
    line(106,"OTA",d.slot ? d.slot : na());
    snprintf(b,sizeof b,"%u",unsigned(d.reset));
    line(130,L("RESET CODE","SIFIRLAMA KODU"),b);
  } else {
    int pct=percent(d.heap);
    snprintf(b,sizeof b,"%d%%",pct);
    line(9,page==Ram ? L("INTERNAL HEAP","DAHİLİ ÖBEK") : L("PSRAM HEAP","PSRAM ÖBEK"),pct<0 ? na() : b);
    bar(418,11,122,pct);
    const char *labels[]={L("HEAP","ÖBEK"),L("USED","DOLU"),L("FREE","BOŞ"),
                          L("MIN FREE","EN AZ BOŞ"),L("LARGEST","EN BÜYÜK")};
    uint32_t values[]={d.heap.total,d.heap.used,d.heap.total-d.heap.used,d.minimum,d.largest};
    for (int i=0;i<5;++i) {
      snprintf(b,sizeof b,"%u B",unsigned(values[i]));
      line(31+i*21,labels[i],pct<0 ? na() : b);
    }
    if (page==Ram) {
      text(L("INTERNAL DMA (B)   FREE / MIN FREE / LARGEST",
             "DAHİLİ DMA (B)   BOŞ / EN AZ BOŞ / EN BÜYÜK"),226,139,1,DIM_INK);
      snprintf(b,sizeof b,"%u / %u / %u",unsigned(d.dmaFree),unsigned(d.dmaMin),unsigned(d.dmaLargest));
      text(d.dmaValid ? b : na(),226,153,1,HOT_INK);
    } else if (page==Psram) {
      auto c=startup::counts();
      snprintf(b,sizeof b,L("DECODER  ALLOC %u  FREE %u  LIVE %u","ÇÖZÜCÜ  AYIR %u  BIRAK %u  AÇIK %u"),
               unsigned(c.allocated),unsigned(c.released),unsigned(c.allocated-c.released));
      text(b,226,139,1,HOT_INK);
      snprintf(b,sizeof b,L("ALLOC ERR %u  ASSET ERR %u","BELLEK HATA %u  VERİ HATA %u"),unsigned(c.failed),unsigned(c.invalid));
      text(b,226,153,1,DIM_INK);
      snprintf(b,sizeof b,"%u MiB",unsigned(d.physical>>20));
      text(d.physical ? b : na(),561,153,1,LIT_INK);
    }
  }
}
}
