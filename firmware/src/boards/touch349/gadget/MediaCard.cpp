#ifdef BOARD_TOUCH349
#include "MediaCard.h"
#include "../../../core/Diagnostics.h"
#include <vfs_api.h>
#include <esp_vfs_fat.h>
#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>
#include <dirent.h>
#include <errno.h>

namespace media {
namespace {
// Waveshare Rev1.1 TF1 pin 9 is grounded. IO38 is DAT3, not detect.
// Use the V2 example's one-bit bus. GPIO8 is not a storage control.
constexpr char root[] = "/music";
constexpr int maxTracks = 128, maxEntries = 1024;
struct Track { char path[161]; };
Track *tracks;
DIR *directory;
sdmmc_card_t *card;
int total, examined;
bool limited, supported, suppressed, locked;
uint32_t epoch;
State current = State::Checking;
uint32_t checked;
esp_err_t probeError;

class CardFS final : public fs::FS {
 public:
  CardFS() : FS(fs::FSImplPtr(new VFSImpl())) {}
  void mounted(bool value) { _impl->mountpoint(value ? root : nullptr); }
};

CardFS &volume()
{
  static CardFS instance;
  return instance;
}

void report(State s)
{
  current = s;
  Diag_Event(DiagEvent::Card, int(s), total);
}

void discard()
{
  if (directory && closedir(directory)) locked = true;
  directory = nullptr;
  free(tracks);
  tracks = nullptr;
  total = examined = 0;
  limited = false;
}

bool unmount()
{
  discard();
  if (locked) return false;
  if (!card) return true;
  ++epoch;
  volume().mounted(false);
  esp_err_t result = esp_vfs_fat_sdcard_unmount(root, card);
  card = nullptr;
  locked = result != ESP_OK;
  return !locked;
}

void mount()
{
  if (locked) return report(State::Locked);
  if (!supported) return report(State::Unsupported);
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.flags = SDMMC_HOST_FLAG_1BIT;
  host.max_freq_khz = SDMMC_FREQ_DEFAULT;
  host.command_timeout_ms = 500;
  sdmmc_slot_config_t pins = SDMMC_SLOT_CONFIG_DEFAULT();
  pins.width = 1;
  pins.clk = GPIO_NUM_41;
  pins.cmd = GPIO_NUM_39;
  pins.d0 = GPIO_NUM_40;
  pins.cd = SDMMC_SLOT_NO_CD;
  pins.wp = SDMMC_SLOT_NO_WP;
  esp_vfs_fat_mount_config_t config{};
  config.max_files = 3;
  config.format_if_mount_failed = false;
  sdmmc_card_t *mounted = nullptr;
  esp_err_t result = esp_vfs_fat_sdmmc_mount(root, &host, &pins, &config, &mounted);
  if (result != ESP_OK || !mounted) {
    // No electrical presence signal. Timeout is also possible on faulty media.
    return report(result == ESP_ERR_TIMEOUT || result == ESP_ERR_NOT_FOUND ? State::NoCard : State::Error);
  }
  ++epoch;
  card = mounted;
  volume().mounted(true);
  checked = millis();
  probeError = ESP_OK;
  report(State::Mounted);
}

bool playable(const char *name)
{
  auto ext = strrchr(name, '.');
  return name[0] != '.' && ext && (!strcasecmp(ext, ".mp3") || !strcasecmp(ext, ".aac") ||
                                  !strcasecmp(ext, ".m4a") || !strcasecmp(ext, ".wav"));
}
}

void boot(bool v2)
{
  supported = v2;
  mount();
}

bool healthy(bool force)
{
  if (!card) return false;
  if (force || millis() - checked >= 1800) {
    probeError = sdmmc_get_status(card);
    checked = millis();
  }
  return probeError == ESP_OK;
}

void fail()
{
  if (card && probeError == ESP_OK) healthy(true);
  bool missing = probeError == ESP_ERR_TIMEOUT || probeError == ESP_ERR_NOT_FOUND;
  if (!unmount()) return report(State::Locked);
  report(missing ? State::NoCard : State::Error);
}

void release()
{
  discard();
  if (locked) return report(State::Locked);
  if (card) report(State::Mounted);
}

uint32_t generation() { return epoch; }

void eject()
{
  suppressed = true;
  if (!card || !unmount()) return report(locked ? State::Locked : State::Error);
  report(State::Safe);
}

void remount()
{
  if (!unmount()) return report(State::Locked);
  suppressed = false;
  mount();
}

void open(bool remount)
{
  discard();
  if (locked) return report(State::Locked);
  if (suppressed && !remount) return report(State::Safe);
  suppressed = false;
  if (card && (remount || !healthy(true))) {
    if (!unmount()) return report(State::Locked);
  }
  if (!card) mount();
  if (!card) return;
  tracks = static_cast<Track *>(ps_calloc(maxTracks, sizeof(Track)));
  if (!tracks || !(directory = opendir(root))) return fail();
  report(State::Checking);
}

void browseStep()
{
  if (!directory) return;
  if (!healthy()) return fail();
  // Yield between batches so abort/retry commands can be serviced.
  int i = 0;
  for (; i < 8; ++i) {
    if (examined >= maxEntries || total >= maxTracks) { limited = true; break; }
    errno = 0;
    dirent *entry = readdir(directory);
    if (!entry) {
      if (errno) return fail();
      break;
    }
    ++examined;
    const char *name = entry->d_name;
    if (entry->d_type != DT_REG || !playable(name) || strpbrk(name, "/\\")) continue;
    size_t length = strnlen(name, sizeof(Track));
    if (length + 2 > sizeof(Track)) { limited = true; continue; }
    auto &dst = tracks[total++];
    dst.path[0] = '/';
    memcpy(dst.path + 1, name, length + 1);
  }
  if (i == 8) return;
  int result = closedir(directory);
  directory = nullptr;
  if (result) { locked = true; return report(State::Locked); }
  if (!healthy(true)) return fail();
  report(total ? State::Ready : State::Empty);
}

State state() { return current; }
int count() { return total; }
bool truncated() { return limited; }
const char *path(int index) { return index >= 0 && index < total ? tracks[index].path : nullptr; }
fs::FS &filesystem() { return volume(); }
}
#endif
