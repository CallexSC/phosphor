#ifdef BOARD_TOUCH349
#include "MediaCard.h"
#include <utility>
#include <cstddef>
#include "../../../core/Diagnostics.h"
#include <vfs_api.h>
#include <esp_vfs_fat.h>
#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>
#include <esp_crc.h>
#include <ff.h>
#include <diskio_sdmmc.h>
#include "MusicIndex.h"

namespace media {
namespace {
// Waveshare Rev1.1 TF1 pin 9 is grounded. IO38 is DAT3, not detect.
// Use the V2 example's one-bit bus. GPIO8 is not a storage control.
constexpr char root[] = "/music";
using namespace music;
struct Catalog {
  enum Job { Idle, Folder, Verify, Walk, Check, Load, Pick, Rank, Locate, Tree } job;
  int openDirs, depth;
  bool opened, reverse, more, bounded, updating, rebuilding, validated, indexed, problem;
  bool foreign[2];
  int active, slot, page, examined, folders, skipped, cursor, librarySize;
  int candidates, rank;
  bool foundIndex;
  uint32_t epoch, rolling, serial, previousChecksum, previousSkipped;
  Header header;
  Record entries[Page], pivot, item, sample;
  char folder[Path], drive[Path+3];
  bool restoring;
  FF_DIR dirs[Depth+1];
  FIL file;
};
Catalog *work, *other;

// Volatile playback only. Keep the old queue until the new decoder opens.
// Insert small offsets in filename order instead of moving full records.
struct Queue {
  Record *blocks[(Limit+Page-1)/Page];
  uint16_t order[Limit];
  int size;

  Record &at(int i) { return blocks[order[i]/Page][order[i]%Page]; }
  bool append(const Record &r)
  {
    if (size == Limit) return false;
    auto &block = blocks[size/Page];
    if (!block) block = static_cast<Record *>(ps_calloc(Page,sizeof(Record)));
    if (!block) return false;
    block[size%Page] = r;
    int lo = 0, hi = size;
    while (lo < hi) {
      int mid = (lo+hi)/2;
      if (compare(at(mid),r) < 0) lo = mid+1;
      else hi = mid;
    }
    memmove(order+lo+1,order+lo,(size-lo)*sizeof(*order));
    order[lo] = size++;
    return true;
  }
};
Queue *deck, *candidate;
TreeResult result;
int baseDepth, baseLength, inspected;

void drop(Queue *&q)
{
  if (!q) return;
  for (auto block : q->blocks) if (block) free(block);
  free(q);
  q = nullptr;
}
bool browsing, otherLimited;
int otherTotal;
State otherState;
static_assert(sizeof(Catalog) <= 32768);
sdmmc_card_t *card;
int total;
bool limited, supported, suppressed, locked;
uint32_t epoch;
State current = State::Checking;
uint32_t checked;
esp_err_t probeError;
uint64_t mountTotal, mountFree;
bool spacePending;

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

bool closeFile()
{
  if (work->opened && f_close(&work->file) != FR_OK) locked = true;
  work->opened = false;
  return !locked;
}

bool closeDir()
{
  if (f_closedir(&work->dirs[--work->openDirs]) != FR_OK) locked = true;
  return !locked;
}

void cancel()
{
  if (!work) return;
  closeFile();
  while (work->openDirs) closeDir();
  work->job = Catalog::Idle;
}

void discard()
{
  closeBrowser();
  drop(deck);
  cancel();
  free(work);
  work = nullptr;
  total = 0;
  limited = false;
}

bool unmount()
{
  mountTotal = mountFree = 0;
  spacePending = false;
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
  spacePending = true;
  report(State::Mounted);
}

const char *drive(const char *path)
{
  snprintf(work->drive, sizeof(work->drive), "%u:%s", unsigned(ff_diskio_get_pdrv_card(card)), path);
  return work->drive;
}

bool enterDir()
{
  auto &w = *work;
  if (w.openDirs > Depth) return false;
  auto result = f_opendir(&w.dirs[w.openDirs], drive(*w.folder ? w.folder : "/"));
  if (browsing && w.job != Catalog::Tree && *w.folder && (result == FR_NO_PATH || result == FR_NO_FILE)) {
    w.folder[0] = 0;
    w.depth = w.page = 0;
    w.restoring = w.reverse = w.bounded = false;
    result = f_opendir(&w.dirs[0], drive("/"));
  }
  if (result != FR_OK) return false;
  ++w.openDirs;
  if (w.job != Catalog::Tree) ++w.folders;
  return true;
}

void browse(bool reverse = false, bool bounded = false)
{
  cancel();
  if (locked) return report(State::Locked);
  auto &w = *work;
  w.reverse = reverse;
  w.bounded = bounded;
  w.indexed = w.more = false;
  w.updating = w.rebuilding = false;
  w.examined = w.skipped = w.folders = total = 0;
  limited = false;
  if (!enterDir()) return fail();
  w.job = Catalog::Folder;
  report(State::Checking);
}

void insert()
{
  auto &w = *work;
  if (w.bounded && (w.reverse ? compare(w.item,w.pivot) >= 0 : compare(w.item,w.pivot) <= 0)) return;
  if (w.job == Catalog::Rank) ++w.rank;
  int pos = 0;
  while (pos < total && compare(w.entries[pos],w.item) < 0) ++pos;
  if (total == Page) {
    w.more = true;
    if (w.reverse) {
      if (!pos) return;
      --pos;
      memmove(w.entries, w.entries+1, pos*sizeof(Record));
    } else {
      if (pos == Page) return;
      memmove(w.entries+pos+1,w.entries+pos,(Page-pos-1)*sizeof(Record));
    }
  } else {
    memmove(w.entries+pos+1,w.entries+pos,(total-pos)*sizeof(Record));
    ++total;
  }
  w.entries[pos] = w.item;
}

const char *indexName(int slot)
{
  return drive(slot ? "/Phosphor/Library/music.b" : "/Phosphor/Library/music.idx");
}

bool readExact(void *dst, UINT size)
{
  UINT n = 0;
  return f_read(&work->file,dst,size,&n) == FR_OK && n == size;
}

bool writeExact(const void *src, UINT size)
{
  UINT n = 0;
  return f_write(&work->file,src,size,&n) == FR_OK && n == size;
}

bool openIndex(int slot, BYTE mode)
{
  work->opened = f_open(&work->file,indexName(slot),mode) == FR_OK;
  return work->opened;
}

void fallback(bool problem = true)
{
  auto &w = *work;
  w.restoring = false;
  w.problem = problem;
  w.folder[0] = 0;
  w.depth = w.page = 0;
  browse();
}

void loadPage(int page)
{
  auto &w = *work;
  if (page < 0 || page*Page >= w.librarySize || !openIndex(w.active,FA_READ)) return fallback();
  Header h{};
  if (!readExact(&h,sizeof(h)) || !valid(h,f_size(&w.file)) ||
      h.serial != w.serial || int(h.count) != w.librarySize ||
      f_lseek(&w.file,sizeof(h)+page*Page*sizeof(Record)) != FR_OK) return fallback();
  w.header = h;
  w.job = Catalog::Load;
  w.page = page;
  w.indexed = true;
  w.skipped = int(h.skipped);
  limited = w.skipped != 0;
  total = 0;
  report(State::Checking);
}

void mutate()
{
  auto &w = *work;
  if (!healthy(true)) return fail();
  // Index writes need a current safety check, independent of displayed statistics.
  uint64_t bytes, freeNow;
  if (esp_vfs_fat_info(root,&bytes,&freeNow) != ESP_OK ||
      freeNow < Limit*sizeof(Record)+131072 || w.serial == UINT32_MAX) return fallback();
  for (const char *dir : {"/Phosphor","/Phosphor/Library"}) {
    FRESULT r = f_mkdir(drive(dir));
    if (r != FR_OK && r != FR_EXIST) return fallback();
  }
  w.slot = w.active == 0 ? 1 : 0;
  if (w.active < 0 && w.foreign[0]) w.slot = 1;
  w.header = {0x31444850,1,sizeof(Record),w.serial+1,0,0,0,0};
  if (w.foreign[w.slot]) return fallback();
  // Invalid until all records are synced and checked. Retain a recognizable
  // signature so a later rebuild can reuse an interrupted staging slot.
  Header staging = w.header;
  staging.serial = 0;
  if (!openIndex(w.slot,FA_CREATE_ALWAYS|FA_WRITE) ||
      !writeExact(&staging,sizeof(staging)) || f_sync(&w.file) != FR_OK) return fallback();
  w.job = Catalog::Walk;
  w.depth = w.examined = w.folders = w.skipped = total = 0;
  w.folder[0] = 0;
  if (!enterDir()) return fallback();
}

void verified()
{
  auto &w = *work;
  w.validated = true;
  if (w.rebuilding || w.updating) return mutate();
  if (w.active < 0) return fallback(w.foundIndex);
  if (!w.librarySize) {
    w.indexed = true;
    w.page = total = 0;
    w.job = Catalog::Idle;
    return report(State::Empty);
  }
  loadPage(0);
}

void verifyNext()
{
  auto &w = *work;
  if (!closeFile()) return report(State::Locked);
  while (++w.slot < 2) {
    FRESULT result = f_open(&w.file,indexName(w.slot),FA_READ);
    if (result == FR_NO_FILE || result == FR_NO_PATH) continue;
    if (result != FR_OK) return fallback();
    w.opened = true;
    w.foundIndex = true;
    w.foreign[w.slot] = true;
    if (f_size(&w.file) >= sizeof(Header)) {
      if (!readExact(&w.header,sizeof(Header))) return fallback();
      w.foreign[w.slot] = w.header.magic != 0x31444850 || w.header.version != 1 ||
                          w.header.bytes != sizeof(Record) ||
                          f_size(&w.file) > sizeof(Header)+Limit*sizeof(Record);
      if (valid(w.header,f_size(&w.file))) {
        w.job = Catalog::Verify;
        w.rolling = w.cursor = 0;
        return;
      }
    }
    if (!closeFile()) return report(State::Locked);
  }
  verified();
}

void beginIndex(bool update, bool rebuild)
{
  auto &w = *work;
  cancel();
  if (locked) return report(State::Locked);
  w.problem = false;
  w.updating = update;
  w.rebuilding = rebuild;
  report(State::Checking);
  if (w.validated && !update && !rebuild) return verified();
  w.foundIndex = false;
  w.active = w.slot = -1;
  w.foreign[0] = w.foreign[1] = false;
  w.validated = false;
  w.serial = w.librarySize = 0;
  verifyNext();
}

void checkedRecord()
{
  auto &w = *work;
  if (w.cursor < int(w.header.count)) {
    if (!readExact(&w.item,sizeof(Record))) return fallback();
    if (!valid(w.item)) {
      if (w.job == Catalog::Check) return fallback();
      return verifyNext();
    }
    w.rolling = hash(&w.item,sizeof(Record)-4,w.rolling);
    ++w.cursor;
    return;
  }
  if (w.job == Catalog::Check) {
    if (w.rolling != w.header.checksum || !closeFile() || !healthy(true) ||
        !openIndex(w.slot,FA_WRITE|FA_OPEN_EXISTING) ||
        !writeExact(&w.header,sizeof(Header)) || f_sync(&w.file) != FR_OK ||
        !closeFile()) return fallback();
    w.updating = w.rebuilding = false;
    w.validated = false;
    beginIndex(false,false);
    return;
  }
  if (w.rolling == w.header.checksum && w.header.serial > w.serial) {
    w.serial = w.header.serial;
    w.previousChecksum = w.header.checksum;
    w.previousSkipped = w.header.skipped;
    w.librarySize = w.header.count;
    w.active = w.slot;
  }
  verifyNext();
}

void finishWalk()
{
  auto &w = *work;
  if (!closeDir()) return report(State::Locked);
  if (w.depth) {
    --w.depth;
    *strrchr(w.folder,'/') = 0;
    return;
  }
  w.header.skipped = w.skipped;
  // Update compares the complete ordered path, size, format and FAT time
  // stream. There are no optional tags to copy from the old collection.
  if (w.updating && w.active >= 0 && w.header.count == unsigned(w.librarySize) &&
      w.previousChecksum == w.header.checksum && w.previousSkipped == w.header.skipped) {
    if (!closeFile()) return report(State::Locked);
    w.updating = false;
    return verified();
  }
  w.header.crc = hash(&w.header,sizeof(Header)-4);
  if (f_sync(&w.file) != FR_OK || !closeFile() || !openIndex(w.slot,FA_READ) ||
      f_size(&w.file) != sizeof(Header)+w.header.count*sizeof(Record) ||
      f_lseek(&w.file,sizeof(Header)) != FR_OK) return fallback();
  w.cursor = w.rolling = 0;
  w.job = Catalog::Check;
}

void finishFolder(int &index)
{
  auto &w = *work;
  if (!closeDir()) return report(State::Locked);
  // Keep the normal page boundaries after a shuffle. First count the
  // sample's predecessors, retaining just the nearest page of them.
  if (w.job == Catalog::Pick) {
    if (!w.candidates) return fail();
    w.pivot = w.sample;
    w.rank = 0;
    browse(true,true);
    if (current == State::Checking) work->job = Catalog::Rank;
    return;
  }
  if (w.job == Catalog::Rank) {
    w.page = w.rank / Page;
    index = w.rank % Page;
    // The last record before the desired page is the forward cursor.
    if (w.page) {
      if (total <= index) return fail();
      w.pivot = w.entries[total-index-1];
    }
    browse(false,w.page != 0);
    if (current == State::Checking) work->job = Catalog::Locate;
    return;
  }
  if (w.restoring && w.job == Catalog::Locate) {
    w.restoring = false;
    if (index >= total || strcmp(w.entries[index].path,w.sample.path)) {
      index = w.page = 0;
      return browse();
    }
  } else if (w.job == Catalog::Locate && (index >= total ||
      strcmp(w.entries[index].path,w.sample.path) ||
      w.entries[index].size != w.sample.size || w.entries[index].modified != w.sample.modified))
    return fail();
  w.job = Catalog::Idle;
  limited = w.skipped != 0;
  report(total ? State::Ready : State::Empty);
}

// A tree walk borrows the idle browser directory stack, never its displayed rows.
void endTree(TreeResult status)
{
  cancel();
  work->folder[baseLength] = 0;
  work->depth = baseDepth;
  result = status;
  report(locked ? State::Locked : total ? State::Ready : State::Empty);
}

void step(int &index)
{
  auto &w = *work;
  if (w.job == Catalog::Check || w.job == Catalog::Verify) return checkedRecord();
  if (w.job == Catalog::Load) {
    auto &r = w.entries[total];
    if (!readExact(&r,sizeof(r)) || !valid(r)) return fallback();
    if (++total == Page || w.page*Page+total == w.librarySize) {
      if (!closeFile()) return report(State::Locked);
      w.job = Catalog::Idle;
      report(State::Ready);
    }
    return;
  }
  bool tree = w.job == Catalog::Tree;
  bool walk = w.job == Catalog::Walk || tree;
  FILINFO info{};
  if (f_readdir(&w.dirs[w.openDirs-1],&info) != FR_OK) {
    if (tree) return endTree(TreeResult::Missing);
    return fail();
  }
  if (!info.fname[0]) {
    if (tree && w.depth == baseDepth)
      return endTree(candidate->size ? TreeResult::Ready : TreeResult::Empty);
    if (walk) return finishWalk();
    return finishFolder(index);
  }
  if (tree && ++inspected > 50000) return endTree(TreeResult::LimitReached);
  if (!tree && ++w.examined > 50000) {
    if (walk) return fallback();
    ++w.skipped;
    return finishFolder(index);
  }
  bool dir = info.fattrib & AM_DIR;
  const char *name = info.fname;
  size_t len = strnlen(name,sizeof(info.fname));
  auto &r = w.item;
  r = {};
  bool eligible = !(info.fattrib & (AM_HID|AM_SYS)) && len < sizeof(info.fname) &&
                  segment(name,len) && (dir || (r.format = codec(name)));
  if (!eligible || (dir && w.depth == Depth) || strlen(w.folder)+len+2 > Path) {
    if (tree && eligible) return endTree(TreeResult::LimitReached);
    if (!tree) ++w.skipped;
    return;
  }
  size_t base = strlen(w.folder);
  memcpy(r.path,w.folder,base);
  r.path[base] = '/';
  memcpy(r.path+base+1,name,len+1);
  r.size = info.fsize;
  r.modified = uint32_t(info.fdate)<<16 | info.ftime;
  if (w.job == Catalog::Pick) {
    // Reservoir sample across this folder, independent of page size.
    if (!dir && esp_random() % ++w.candidates == 0) w.sample = r;
    return;
  }
  if (!walk) return insert();
  if (dir) {
    strcpy(w.folder,r.path);
    ++w.depth;
    if (!enterDir()) {
      if (tree) return endTree(TreeResult::Missing);
      return fallback();
    }
    return;
  }
  if (tree) {
    if (!candidate->append(r)) endTree(TreeResult::LimitReached);
    return;
  }
  if (w.header.count == Limit) { ++w.skipped; return; }
  r.crc = hash(&r,sizeof(r)-4);
  if (!writeExact(&r,sizeof(r))) return fallback();
  ++w.header.count;
  w.header.checksum = hash(&r,sizeof(r)-4,w.header.checksum);
}
}

TreeResult beginTree()
{
  if (!browsing || work->indexed || work->job != Catalog::Idle || candidate) return TreeResult::Missing;
  candidate = static_cast<Queue *>(ps_calloc(1,sizeof(Queue)));
  if (!candidate) return TreeResult::LimitReached;
  baseDepth = work->depth;
  baseLength = strlen(work->folder);
  inspected = 0;
  work->job = Catalog::Tree;
  result = TreeResult::Reading;
  report(State::Checking);
  if (!enterDir()) endTree(TreeResult::Missing);
  return result;
}

TreeResult treeResult() { return result; }

void discardTree()
{
  if (result == TreeResult::Reading) endTree(TreeResult::Idle);
  drop(candidate);
  result = TreeResult::Idle;
}

void commitTree()
{
  drop(deck);
  deck = candidate;
  candidate = nullptr;
  result = TreeResult::Idle;
  current = State::Ready;
}

// Copy only an idle catalog. FAT objects never migrate between contexts.
static void copyPage(Catalog *dst, const Catalog *src)
{
  memcpy(dst,src,offsetof(Catalog,dirs));
}

bool hasBrowser() { return other != nullptr; }
bool browserPending() { return other && otherState != State::Ready && otherState != State::Empty; }

bool openBrowser()
{
  if (other) return true;
  if (current == State::Checking && work && !locked) {
    Diag_Event(DiagEvent::BrowserBusy);
    return false;
  }
  if ((current != State::Ready && current != State::Empty) ||
      !work || work->job != Catalog::Idle || locked) {
    Diag_Event(DiagEvent::BrowserUnavailable);
    return false;
  }
  other = static_cast<Catalog *>(ps_calloc(1,sizeof(Catalog)));
  if (!other) {
    Diag_Event(DiagEvent::BrowserFailed,sizeof(Catalog));
    Diag_Memory(DiagPhase::LibraryOpen);
    return false;
  }
  copyPage(other,work);
  otherTotal = total;
  otherLimited = limited;
  otherState = current;
  return true;
}

void swapBrowser()
{
  std::swap(work,other);
  std::swap(total,otherTotal);
  std::swap(limited,otherLimited);
  std::swap(current,otherState);
  browsing = !browsing;
}

void closeBrowser()
{
  if (!other) return;
  swapBrowser();
  discardTree();
  cancel();
  swapBrowser();
  free(other);
  other = nullptr;
}

void chooseBrowserPage()
{
  drop(deck);
  copyPage(work,other);
  total = otherTotal;
  limited = otherLimited;
  current = otherState;
}

const char *folder() { return work->folder; }

bool captureSpace()
{
  if (!spacePending) return false;
  spacePending = false;
  if (esp_vfs_fat_info(root,&mountTotal,&mountFree) != ESP_OK || mountFree > mountTotal)
    mountTotal = mountFree = 0;
  return true;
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
  // The decoder may still hold a file. Stop it before unmount.
  if (browsing) return report(State::Error);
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
  if (!card) return report(locked ? State::Locked : State::Error);
  suppressed = true;
  if (!unmount()) return report(locked ? State::Locked : State::Error);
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
  work = static_cast<Catalog *>(ps_calloc(1,sizeof(Catalog)));
  if (!work) return fail();
  work->epoch = epoch;
  work->active = -1;
  beginIndex(false,false);
}

void browseStep(int &index, bool streaming)
{
  if (!work || work->epoch != epoch || !healthy(!streaming)) return fail();
  uint32_t start = millis();
  for (int i=0; i<(streaming ? 4 : 16) && current == State::Checking; ++i) {
    step(index);
    if (millis()-start >= (streaming ? 1u : 6u)) break;
  }
}

bool directory(int index)
{
  return (browsing || !deck) && work && index >= 0 && index < total && !work->entries[index].format;
}

static bool unchanged(const Record &r)
{
  FILINFO f{};
  return f_stat(drive(r.path),&f) == FR_OK && !(f.fattrib & (AM_DIR|AM_HID|AM_SYS)) &&
         r.size == f.fsize && r.modified == (uint32_t(f.fdate)<<16 | f.ftime);
}

const char *firstTrack()
{
  return candidate && candidate->size && unchanged(candidate->at(0)) ? candidate->at(0).path : nullptr;
}

bool fresh(int index)
{
  return work && index >= 0 && index < count() && work->epoch == epoch &&
         unchanged(!browsing && deck ? deck->at(index) : work->entries[index]);
}

bool canNavigate(Nav nav, int index)
{
  if (!work || work->epoch != epoch || locked) return false;
  if (current == State::Checking) return nav == Nav::Root;
  if (current != State::Ready && current != State::Empty) return false;
  if (nav == Nav::Enter) return directory(index);
  if (browsing && nav == Nav::Root) return true;  // explicit reread at root
  return available(nav,details());
}

void navigate(Nav nav, int index)
{
  if (!canNavigate(nav,index)) return;
  if (!browsing) drop(deck);
  auto &w = *work;
  if (nav == Nav::Root) { fallback(false); return; }
  if (current == State::Checking) return;
  if (nav == Nav::Library || nav == Nav::Update || nav == Nav::Rebuild)
    return beginIndex(nav == Nav::Update,nav == Nav::Rebuild);
  if (nav == Nav::Enter && directory(index)) {
    strcpy(w.folder,w.entries[index].path);
    ++w.depth;
    w.page = 0;
    return browse();
  }
  if (nav == Nav::Up) {
    if (w.indexed || !w.depth) return fallback(false);
    // Reuse shuffle's rank pass to restore the page containing the child.
    w.sample = {};
    strcpy(w.sample.path,w.folder);
    *strrchr(w.folder,'/') = 0;
    --w.depth;
    if (browsing) {
      w.pivot = w.sample;
      w.rank = 0;
      w.restoring = true;
      browse(true,true);
      if (current == State::Checking && w.restoring) w.job = Catalog::Rank;
      return;
    }
    w.page = 0;
    return browse();
  }
  if (!total) return;
  bool back = nav == Nav::Back;
  if (w.indexed) {
    if (back ? w.page > 0 : (w.page+1)*Page < w.librarySize) loadPage(w.page+(back?-1:1));
  } else if (back ? w.page > 0 : (w.reverse || w.more)) {
    w.pivot = w.entries[back ? 0 : total-1];
    w.page += back ? -1 : 1;
    browse(back,true);
  }
}

bool advance(int &index, bool loop, bool shuffle)
{
  if (!work || current != State::Ready || !count()) return false;
  if (deck && !browsing) {
    if (!shuffle && !loop && index+1 == deck->size) return false;
    index = shuffle ? esp_random()%deck->size : (index+1)%deck->size;
    return true;
  }
  auto &w = *work;
  if (shuffle) {
    if (w.indexed) {
      int target = esp_random() % w.librarySize;
      index = target % Page;
      if (target/Page != w.page) loadPage(target/Page);
    } else {
      index = w.page = w.candidates = 0;
      browse();
      if (current != State::Checking) return false;
      w.job = Catalog::Pick;
    }
    return true;
  }
  if (index+1 < total) {
    ++index;
    return true;
  }
  if (details().more) {
    navigate(Nav::Forward,index);
    index = 0;
    return true;
  }
  if (!loop) return false;
  index = w.page = 0;
  if (w.indexed) loadPage(0);
  else browse();
  return true;
}

Details details()
{
  Details d{};
  if (work) {
    auto &w = *work;
    d.page = w.page;
    d.back = total && w.page > 0;
    d.indexed = w.indexed;
    d.nested = w.depth > 0;
    d.more = total && (w.indexed ? (w.page+1)*Page < w.librarySize : (w.reverse || w.more));
    d.folders = w.folders;
    d.skipped = w.skipped;
    d.problem = w.problem;
    d.tracks = w.job == Catalog::Walk ? w.header.count :
               w.job == Catalog::Verify || w.job == Catalog::Check ? w.cursor : w.librarySize;
  }
  if (!browsing && deck) { d = {}; d.tracks = deck->size; }
  d.capacity = mountTotal >> 20;
  d.available = mountFree >> 20;
  return d;
}

State state() { return current; }
int count() { return !browsing && deck ? deck->size : total; }
bool truncated() { return (browsing || !deck) && limited; }
const char *path(int index)
{
  if (index < 0 || index >= count()) return nullptr;
  return !browsing && deck ? deck->at(index).path : work->entries[index].path;
}
fs::FS &filesystem() { return volume(); }
}
#endif
