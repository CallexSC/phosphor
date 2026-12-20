#ifdef BOARD_TOUCH349
#include "Startup.h"
#include "StartupMovie.h"
#include "../../../core/Assets.h"
#include "Vfd.h"
#include "../../../core/Release.h"
#include "../../../core/state.h"
#include <esp_flash.h>
#include <esp_heap_caps.h>

namespace startup {
namespace {
using namespace vfd;
bool visible, testing, firstFramePending;
uint8_t options;
uint32_t started;
char cpu[56], memory[56], storage[56];

void measure()
{
  uint32_t flash = 0;
  if (esp_flash_get_physical_size(nullptr, &flash) != ESP_OK) flash = 0;
  auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  unsigned total = heap_caps_get_total_size(internal)/1024;
  unsigned freeKiB = heap_caps_get_free_size(internal)/1024;
  unsigned ps = ESP.getPsramSize()/1024;
  snprintf(cpu, sizeof(cpu), "%s   %u CORES   %u MHz", ESP.getChipModel(),
           unsigned(ESP.getChipCores()), unsigned(ESP.getCpuFreqMHz()));
  snprintf(memory, sizeof(memory), "INTERNAL HEAP   %u KiB TOTAL   %u KiB FREE", total, freeKiB);
  char a[16] = "N/A", b[16] = "N/A";
  if (ps) snprintf(a, sizeof(a), "%u KiB", ps);
  if (flash) snprintf(b, sizeof(b), "%u KiB", unsigned(flash/1024));
  snprintf(storage, sizeof(storage), "PSRAM HEAP      %s    FLASH   %s", a, b);
}

void center(const char *s, int y, int pitch, Ink ink)
{
  while (pitch > 1 && textWidth(s,pitch) > 604) --pitch;
  text(s, (W-textWidth(s,pitch))/2, y, pitch, ink);
}

void welcome(int y, int pitch)
{
  if ((options & Anonymous) || !state.name.length()) return;
  char line[48];
  snprintf(line, sizeof(line), "WELCOME, %.31s%s", state.name.c_str(), state.name.length()>31 ? "..." : "");
  center(line, y, pitch, LIT_INK);
}

void systemScreen(uint32_t ms)
{
  text("PHOSPHOR SYSTEM", 18, 10, 3, LIT_INK);
  text(PHOSPHOR_CONFIG, 474, 14, 2, HOT_INK);
  rect(18, 36, 604, 1, DIM);
  const char *rows[] = {cpu, memory, storage, PHOSPHOR_LABEL, "GIT " FW_VERSION};
  for (int i=0; i<5; ++i)
    if ((options & Static) || ms >= 120u*i)
      text(rows[i], 20, 43+20*i, 2, i<3 ? LIT_INK : HOT_INK);
  if ((options & Static) || ms >= 650) welcome(147, 2);
}

void flag()
{
  // Crossed bones behind a stepped skull, with a cut-out eye patch.
  for (int d : {-1,1}) {
    for (int i=-53; i<=53; ++i) rect(318+i, 58+d*i*2/3, 5, 6, LIT);
    for (int x : {-54,54}) {
      rect(311+x, 55+d*x*2/3, 18, 9, LIT);
      rect(316+x, 51+d*x*2/3, 8, 17, LIT);
    }
  }
  rect(284, 28, 72, 53, BG);
  rect(300, 18, 40, 8, LIT);
  rect(291, 25, 58, 12, LIT);
  rect(286, 35, 68, 34, LIT);
  rect(295, 68, 50, 11, LIT);
  for (int i=0; i<5; ++i) rect(301+8*i, 78, 6, 11, LIT);
  rect(295, 46, 18, 13, BG);
  rect(326, 42, 20, 18, BG);
  for (int i=0; i<60; ++i) rect(290+i, 29+i/3, 2, 4, BG);
  rect(316, 63, 8, 7, BG);
  if (options & Anonymous) center("K I D D", 108, 5, LIT_INK);
  else text("K I D D", 28, 44, 5, LIT_INK);
}

void deck()
{
  text("K I D D", 18, 12, 3, LIT_INK);
  text("MD-349", 514, 12, 3, LIT_INK);
  for (int i=0; i<60; ++i) rect(20+10*i, 43, 8, 4, LIT);
  center("DIGITAL AUDIO SYSTEM", 62, 3, LIT_INK);
  center("INFORMATION IS FREE", 100, 2, LIT_INK);
  if (!(options & Anonymous) && state.name.length()) welcome(139, 2);
  else center(FW_VERSION, 142, 2, DIM_INK);
}
}

static moviefile::Movie clip{};
static moviefile::Dictionary *workspace;
static int rendered = -1;
static uint32_t endMs;

static moviefile::Movie lookup(uint8_t raw)
{
  uint32_t size = 0;
  auto *data = assets::find(style(raw) == Crash ? "crash" : "cereal", &size);
  return {data, size};
}

static moviefile::Dictionary *openMovie(moviefile::Movie file)
{
  if (!file.data) return nullptr;
  auto *d = static_cast<moviefile::Dictionary *>(ps_malloc(sizeof(moviefile::Dictionary)));
  if (d && !file.valid(*d)) { free(d); return nullptr; }
  return d;
}

bool available(uint8_t raw)
{
  if (!movie(raw)) return true;
  auto *d = openMovie(lookup(raw));
  if (!d) return false;
  free(d);
  return true;
}

static bool mapped()
{
  // Assets are immutable until the updater unmaps the partition.
  return assets::ok();
}

static int selected(uint32_t ms)
{
  return (options & Static) ? clip.still() : clip.frameAt(ms);
}

bool unchanged()
{
  if (!visible || !workspace || firstFramePending || !mapped()) return false;
  const uint32_t ms = millis() - started;
  return ms < endMs && selected(ms) == rendered;
}

uint8_t next(uint8_t raw)
{
  constexpr uint8_t order[] = {Classic, System, Kidd, None, 16, 17};
  unsigned i = style(raw);
  do { i = (i + 1) % sizeof(order); } while (!available(order[i] | (raw & 12)));
  return order[i] | (raw & 12);
}

uint32_t interval() { return movie(options) ? 0 : 50; }
bool active() { return visible; }

void begin(uint8_t raw, bool preview)
{
  cancel();
  if (!custom(raw)) return;
  endMs = duration(raw);
  if (movie(raw)) {
    auto file = lookup(raw);
    workspace = openMovie(file);
    if (!workspace) return;
    clip = file;
    rendered = -1;
    if (!(raw & Static)) endMs = clip.duration();
  }
  options = raw;
  testing = preview;
  if (style(raw) == System) measure();
  firstFramePending = true;
  visible = state.dirty = true;
}

bool cancel()
{
  if (!visible) return false;
  if (workspace) {
    free(workspace);
    workspace = nullptr;
    clip = {};
  }
  visible = firstFramePending = false;
  state.dirty = true;
  return true;
}

void tick(bool interrupted)
{
  if (!visible) return;
  const Mode expected = testing ? Mode::Settings : Mode::Clock;
  if (interrupted || state.mode != expected) { cancel(); return; }
  if (firstFramePending) return;
  const uint32_t ms = millis() - started;
  if (ms >= endMs || (workspace && !mapped())) cancel();
  else if (workspace && selected(ms) != rendered) state.dirty = true;
}

void draw()
{
  if (!visible) return;
  // Sample once so the first frame always gets elapsed time zero, even at wrap.
  const uint32_t now = millis();
  if (firstFramePending) {
    started = now;
    firstFramePending = false;
  }
  const uint32_t ms = now - started;
  if (workspace) {
    if (ms < endMs && mapped()) {
      const int target = selected(ms);
      if (target == rendered) return;
      if (clip.draw(target, rendered, *workspace, canvas())) {
        rendered = target;
        return;
      }
    }
    clear();
    cancel();
    return;
  }
  clear();
  if (style(options) == System) return systemScreen(ms);
  switch (phase(options, ms)) {
    case Phase::Scan:
      for (int i=0; i<60; ++i) {
        int h = 8 + (i*37)%50;
        rect(20+10*i, 86-h, 7, 2*h, i*scanEnd < ms*60u ? LIT : GHOST);
      }
      break;
    case Phase::Deck: deck(); break;
    case Phase::Welcome: {
      flag();
      if (!(options & Anonymous)) {
        char line[56];
        snprintf(line, sizeof(line), "WELCOME ABOARD, %.31s%s",
                 state.name.length() ? state.name.c_str() : "K I D D", state.name.length()>31 ? "..." : "");
        center(line, 107, 3, LIT_INK);
      }
      center(FW_VERSION, 151, 2, DIM_INK);
      break;
    }
  }
}
}
#endif
