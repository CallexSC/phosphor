#include "Diagnostics.h"
#include "state.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <inttypes.h>
#include <stdio.h>
#include <atomic>

namespace {
struct Record { uint64_t ms; DiagEvent event; int32_t v[8]; };
struct Spec { uint8_t level; const char *subsystem; const char *format; };
#define DIAG_SPEC(n,l,s,f) {l,s,f},
constexpr Spec specs[] = { DIAG_EVENTS(DIAG_SPEC) };
#undef DIAG_SPEC
constexpr size_t capacity = 48;
constexpr size_t eventCount = static_cast<size_t>(DiagEvent::Count);
struct Buffer {
  Record records[capacity];
  uint32_t last[eventCount];
  bool seen[eventCount];
  size_t head, count;
  uint32_t overwritten, suppressed, sinkDrops;
};
static Buffer buffer{};
static_assert(sizeof(Buffer) <= 8192, "diagnostic retention budget exceeded");
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> enabled{false}; // initialized before producers start
const char *levels[] = {"OFF", "ERROR", "WARN", "INFO", "DEBUG"};

void enqueue(const Record &r) {
  if (!enabled) return;
  const size_t id = static_cast<size_t>(r.event);
  if (id >= eventCount || specs[id].level > PHOSPHOR_DIAG_LEVEL) return;
  portENTER_CRITICAL(&mux);
  // Snapshots are explicitly scheduled by callers; stack samples have distinct task IDs.
  const uint32_t now = static_cast<uint32_t>(r.ms);
  if (r.event != DiagEvent::Memory && r.event != DiagEvent::HeapDetail && r.event != DiagEvent::Stack &&
      buffer.seen[id] && now-buffer.last[id] < 1000) {
    ++buffer.suppressed;
  } else {
    buffer.seen[id] = true;
    buffer.last[id] = now;
    if (buffer.count == capacity) {
      buffer.head = (buffer.head+1)%capacity;
      --buffer.count;
      ++buffer.overwritten;
    }
    buffer.records[(buffer.head+buffer.count)%capacity] = r;
    ++buffer.count;
  }
  portEXIT_CRITICAL(&mux);
}
bool pop(Record &r) {
  portENTER_CRITICAL(&mux);
  const bool have = buffer.count != 0;
  if (have) {
    r = buffer.records[buffer.head];
    buffer.head = (buffer.head+1)%capacity;
    --buffer.count;
  }
  portEXIT_CRITICAL(&mux);
  return have;
}
bool emit(const char *line, size_t n) {
  // Only the low-priority drain task touches USB. One complete write preserves
  // the core CDC TX mutex's packet serialization with Improv's single writes.
  // Do not change global USB TX timeout (would change protocol behavior).
  return n && Serial && Serial.availableForWrite() >= static_cast<int>(n) &&
    Serial.write(reinterpret_cast<const uint8_t *>(line), n) == n;
}
void drain(void *) {
  uint32_t lastReport = millis();
  for (;;) {
    Record r{};
    if (Serial && pop(r)) {
      char line[240];
      const Spec &s = specs[static_cast<size_t>(r.event)];
      int n = snprintf(line, sizeof(line), "[%" PRIu64 "][%s][%s] ", r.ms, levels[s.level], s.subsystem);
      if (n > 0 && n < static_cast<int>(sizeof(line))) {
        int m;
        if (r.event == DiagEvent::Memory) {
          m = snprintf(line+n, sizeof(line)-n,
            "phase=%ld int=%ld min=%ld largest=%ld psram=%ld psmin=%ld dma=%ld dmalargest=%ld",
            (long)r.v[0],(long)r.v[1],(long)r.v[2],(long)r.v[3],(long)r.v[4],(long)r.v[5],(long)r.v[6],(long)r.v[7]);
        } else if (r.event == DiagEvent::HeapDetail) {
          m = snprintf(line+n,sizeof(line)-n,
            "phase=%ld inttotal=%ld pstotal=%ld pslargest=%ld dmamin=%ld",
            (long)r.v[0],(long)r.v[1],(long)r.v[2],(long)r.v[3],(long)r.v[4]);
        } else if (r.event == DiagEvent::Boot) {
          m = snprintf(line+n,sizeof(line)-n,"boot reset_reason=%ld v2=%ld firmware=%s",(long)r.v[0],(long)r.v[1],FW_VERSION);
        } else {
          m = snprintf(line+n,sizeof(line)-n,s.format,(long)r.v[0],(long)r.v[1]);
        }
        if (m >= 0 && n+m+1 < static_cast<int>(sizeof(line))) {
          line[n+m]='\n';
          if (!emit(line,n+m+1)) { portENTER_CRITICAL(&mux); ++buffer.sinkDrops; portEXIT_CRITICAL(&mux); }
        } else { portENTER_CRITICAL(&mux); ++buffer.sinkDrops; portEXIT_CRITICAL(&mux); }
      }
    }
    if (millis()-lastReport >= 30000) {
      lastReport=millis();
      Diag_Stack(DiagTask::Logger);
      uint32_t a,b,c;
      portENTER_CRITICAL(&mux);
      a=buffer.overwritten; b=buffer.suppressed; c=buffer.sinkDrops;
      portEXIT_CRITICAL(&mux);
      if (PHOSPHOR_DIAG_LEVEL >= 2 && (a || b || c)) {
        char line[120];
        int n=snprintf(line,sizeof(line),"[%lu][WARN][LOG] overwritten=%lu suppressed=%lu sink_drops=%lu\n",(unsigned long)millis(),(unsigned long)a,(unsigned long)b,(unsigned long)c);
        if (n>0 && n<(int)sizeof(line) && emit(line,n)) {
          portENTER_CRITICAL(&mux);
          buffer.overwritten-=a; buffer.suppressed-=b; buffer.sinkDrops-=c;
          portEXIT_CRITICAL(&mux);
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100)); // at most 10 records/sec + loss report
  }
}
}
void Diag_Begin() {
  if (PHOSPHOR_DIAG_LEVEL == 0) return;
  // Single initialization from setup, before producer tasks exist.
  enabled = xTaskCreate(drain,"diag",3072,nullptr,1,nullptr)==pdPASS;
}
void Diag_Event(DiagEvent event,int32_t a,int32_t b) {
  Record r{}; r.ms=esp_timer_get_time()/1000; r.event=event; r.v[0]=a; r.v[1]=b; enqueue(r);
}
void Diag_Memory(DiagPhase phase) {
  if (!enabled || PHOSPHOR_DIAG_LEVEL < 4) return;
  constexpr uint32_t in=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
  constexpr uint32_t ps=MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT;
  constexpr uint32_t dma=MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA;
  Record r{}; r.ms=esp_timer_get_time()/1000; r.event=DiagEvent::Memory;
  multi_heap_info_t info{};
  heap_caps_get_info(&info,in);
  r.v[0]=(int32_t)phase; r.v[1]=info.total_free_bytes; r.v[2]=info.minimum_free_bytes;
  r.v[3]=info.largest_free_block;
  heap_caps_get_info(&info,ps);
  r.v[4]=info.total_free_bytes; r.v[5]=info.minimum_free_bytes;
  const auto psLargest=info.largest_free_block;
  heap_caps_get_info(&info,dma);
  r.v[6]=info.total_free_bytes; r.v[7]=info.largest_free_block; enqueue(r);
  // Keep the original record format and correlate by phase and sample timestamp.
  r.event=DiagEvent::HeapDetail;
  r.v[1]=heap_caps_get_total_size(in); r.v[2]=heap_caps_get_total_size(ps);
  r.v[3]=psLargest; r.v[4]=info.minimum_free_bytes; enqueue(r);
}
void Diag_Stack(DiagTask task) {
  if (enabled && PHOSPHOR_DIAG_LEVEL >= 4)
    Diag_Event(DiagEvent::Stack,(int32_t)task,(int32_t)uxTaskGetStackHighWaterMark(nullptr));
}
