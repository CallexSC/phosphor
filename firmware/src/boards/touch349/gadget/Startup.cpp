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

}

static moviefile::Movie clip{};
static moviefile::Dictionary *workspace;
static Counts stats{};
Counts counts() { return stats; }

static void releaseMovie(moviefile::Dictionary *d)
{
  free(d);
  ++stats.released;
}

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
  if (!file.data) { ++stats.invalid; return nullptr; }
  auto *d = static_cast<moviefile::Dictionary *>(ps_malloc(sizeof(moviefile::Dictionary)));
  if (!d) { ++stats.failed; return nullptr; }
  ++stats.allocated;
  if (!file.valid(*d)) { ++stats.invalid; releaseMovie(d); return nullptr; }
  return d;
}

bool available(uint8_t raw)
{
  if (!movie(raw)) return true;
  auto *d = openMovie(lookup(raw));
  if (!d) return false;
  releaseMovie(d);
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
  constexpr uint8_t order[] = {Classic, System, None, 16, 17};
  unsigned i = 0;
  while (style(order[i]) != style(raw)) ++i;
  do { i = (i + 1) % sizeof(order); } while (!available(order[i] | (raw & 12)));
  return order[i] | (raw & 12);
}

uint32_t interval() { return movie(options) ? 0 : 50; }
bool active() { return visible; }

void begin(uint8_t raw, bool preview)
{
  cancel();
  if (!custom(raw)) return;
  endMs = 2200;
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
    releaseMovie(workspace);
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
  systemScreen(ms);
}
}
#endif
