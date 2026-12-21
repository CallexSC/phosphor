#ifdef BOARD_TOUCH349
#include "LocalPlayer.h"
#include "Radio.h"
#include "../../../core/Diagnostics.h"
#include <Audio.h>
#include <atomic>

namespace player {
namespace {
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
View current, published;
Action pending;
uint32_t pendingIntent, pendingRevision;
Browse pendingBrowse;
Listing visible;
int cursor;
bool lastWindow;
uint32_t revision, selection, treeIntent;
Storage control;
bool storageBusy;
uint32_t requestedEpoch, requestedAt;
std::atomic<bool> entered{false};
bool advancePending, selecting, fromIndex;
std::atomic<bool> ended{false};
uint32_t progressAt, sampled;

// Only the owner reads PSRAM. Snapshot three rows on navigation, then
// update just the exact-path match as the playback cursor moves.
int match()
{
  if (current.mode != Mode::Playing && current.mode != Mode::Paused) return -1;
  auto path = media::path(current.index);
  if (!path || !media::hasBrowser()) return -1;
  media::swapBrowser();
  int hit = -1;
  if (media::state() == media::State::Ready) {
    for (int i=0; i<3; ++i) {
      auto candidate = media::path(cursor+i);
      if (candidate && !strcmp(path,candidate)) hit = i;
    }
  }
  media::swapBrowser();
  return hit;
}

void publish()
{
  current.card = media::state();
  current.generation = media::generation();
  current.count = media::count();
  current.limited = media::truncated();
  current.details = media::details();
  current.folder = media::directory(current.index);
  auto path = media::path(current.index);
  strlcpy(current.name, path ? strrchr(path, '/') + 1 : "", sizeof(current.name));
  int hit = match();
  portENTER_CRITICAL(&lock);
  visible.active = hit;
  if ((!media::hasBrowser() && visible.ready) ||
      (visible.failed && current.generation != published.generation)) {
    visible = {};
    visible.revision = ++revision;
    visible.selection = selection;
  }
  published = current;
  portEXIT_CRITICAL(&lock);
}

void halt(Audio &audio)
{
  selecting = advancePending = false;
  // The catalog can be open while the decoder belongs to radio.
  if (current.mode == Mode::Playing || current.mode == Mode::Paused) audio.stopSong();
  ended = false;
  current.mode = Mode::Browse;
  current.elapsed = current.duration = current.bitrate = current.rate = 0;
}

void fault(Audio &audio)
{
  halt(audio);
  media::fail();
  current = {};
  publish();
}

// Only accept the ADTS and ISO base media file variants consumed by
// this engine. Check the container without loading entire metadata atoms.
bool supportedHeader(const char *path)
{
  const char *ext = strrchr(path, '.');
  if (!ext) return false;
  if (!strcasecmp(ext, ".mp3")) return true;
  auto file = media::filesystem().open(path, FILE_READ);
  uint8_t bytes[32];
  if (!file || file.read(bytes, sizeof(bytes)) != sizeof(bytes)) return false;
  if (!strcasecmp(ext, ".aac")) return bytes[0] == 0xff && (bytes[1] & 0xf6) == 0xf0;
  if (!strcasecmp(ext, ".wav")) return !memcmp(bytes, "RIFF", 4) && !memcmp(bytes + 8, "WAVE", 4);
  if (strcasecmp(ext, ".m4a") || memcmp(bytes + 4, "ftyp", 4)) return false;
  if (file.size() > INT32_MAX) return false;
  uint32_t size = file.size(), pos = 0;
  uint32_t began = millis();
  bool audio = false, data = false;
  for (int atom = 0; pos < size && atom < 64; ++atom) {
    if (!file.seek(pos) || file.read(bytes, 8) != 8) return false;
    uint32_t length = uint32_t(bytes[0]) << 24 | uint32_t(bytes[1]) << 16 | bytes[2] << 8 | bytes[3];
    if (length < 8 || length > size - pos) return false;
    if (!memcmp(bytes + 4, "mdat", 4)) data = true;
    if (!memcmp(bytes + 4, "moov", 4)) {
      if (length > 2 * 1024 * 1024) return false;
      uint8_t block[516];
      size_t carry = 0;
      for (uint32_t left = length - 8; left;) {
        if (millis() - began > 2500) return false;
        size_t n = min<uint32_t>(left, 512);
        if (file.read(block + carry, n) != n) return false;
        for (size_t j = 0; j + 4 <= carry + n; ++j) {
          if (!memcmp(block + j, "mp4a", 4)) audio = true;
          if (!memcmp(block + j, "enca", 4) || !memcmp(block + j, "drms", 4)) return false;
        }
        carry = min<size_t>(3, carry + n);
        memmove(block, block + n, carry);
        left -= n;
      }
    }
    pos += length;
  }
  return audio && data && pos == size;
}

void start(Audio &audio)
{
  halt(audio);
  if (!media::healthy(true)) return fault(audio);
  const char *path = media::path(current.index);
  if (!path || !media::fresh(current.index) || !supportedHeader(path) || !audio.connecttoFS(media::filesystem(), path)) {
    audio.stopSong();  // close a partially opened local file before any unmount
    if (!media::healthy(true)) return fault(audio);
    current.mode = Mode::Invalid;
  } else {
    current.mode = Mode::Playing;
    progressAt = sampled = millis();
  }
  publish();
  Diag_Memory(DiagPhase::RadioChange);
}

// Called with the browser selected. Never publish paths or file handles.
void showRows(bool stale = false, media::TreeResult tree = media::TreeResult::Idle)
{
  Listing rows;
  rows.tree = tree;
  rows.ready = true;
  rows.busy = media::state() == media::State::Checking;
  rows.details = media::details();
  rows.stale = stale;
  rows.revision = ++revision;
  rows.selection = selection;
  if (!rows.busy) {
    int count = media::count();
    if (lastWindow) cursor = count-1;
    lastWindow = false;
    cursor = cursor >= 0 && cursor < count ? cursor/3*3 : 0;
    rows.first = cursor;
    rows.earlier = cursor || rows.details.back;
    rows.later = cursor+3 < count || rows.details.more;
    strlcpy(rows.folder,media::folder(),sizeof(rows.folder));
    for (int i=0; i<3; ++i) {
      auto path = media::path(cursor+i);
      if (!path) break;
      rows.rows[i].directory = media::directory(cursor+i);
      strlcpy(rows.rows[i].name,strrchr(path,'/')+1,sizeof(rows.rows[i].name));
    }
  }
  portENTER_CRITICAL(&lock);
  visible = rows;
  portEXIT_CRITICAL(&lock);
}

void cancelTree()
{
  if (media::treeResult() == media::TreeResult::Idle) return;
  media::swapBrowser();
  media::discardTree();
  showRows();
  media::swapBrowser();
  publish();
}

void browserCommand(Audio &audio, Browse op, uint32_t version, uint32_t intent)
{
  using media::Nav;
  bool available = media::state() == media::State::Ready || media::state() == media::State::Empty;
  if (op == Browse::Open) {
    if (media::hasBrowser()) return;
    // The deck may have started scanning since the UI queued Open.
    if (!media::openBrowser()) {
      portENTER_CRITICAL(&lock);
      visible = {};
      visible.failed = true;
      visible.revision = ++revision;
      visible.selection = selection;
      portEXIT_CRITICAL(&lock);
      return;
    }
    cursor = current.index;
    lastWindow = false;
  } else if (!media::hasBrowser() || version != revision) return;
  if (media::treeResult() != media::TreeResult::Idle) {
    if (op == Browse::Root) cancelTree();
    return;
  }
  if (!available) return;
  media::swapBrowser();
  Nav nav = Nav::Root;
  int index = cursor;
  bool move = true, play = false, stale = false;
  if (media::state() == media::State::Checking && op != Browse::Root) {
    media::swapBrowser();
    return;
  }
  switch (op) {
    case Browse::Open: move = false; break;
    case Browse::PlayTree: {
      treeIntent = intent;
      auto status = media::beginTree();
      if (status != media::TreeResult::Reading) media::discardTree();
      showRows(false,status);
      media::swapBrowser();
      publish();
      return;
    }
    case Browse::Parent: nav = Nav::Up; break;
    case Browse::Root: break;
    case Browse::Index: nav = Nav::Library; break;
    case Browse::PageBack: nav = Nav::Back; break;
    case Browse::PageNext: nav = Nav::Forward; break;
    case Browse::Earlier:
      if (cursor) { cursor -= 3; move = false; }
      else nav = Nav::Back;
      break;
    case Browse::Later:
      if (cursor+3 < media::count()) { cursor += 3; move = false; }
      else nav = Nav::Forward;
      break;
    default:
      index += int(op)-int(Browse::First);
      nav = Nav::Enter;
      if (!media::directory(index)) {
        move = false;
        if (media::path(index)) {
          stale = !media::fresh(index);
          play = !stale && Radio_TakeLocal(intent);
          if (play) ++selection;
        }
      }
  }
  if (move && media::canNavigate(nav,index)) {
    cursor = 0;
    lastWindow = nav == Nav::Back;
    media::navigate(nav,index);
  }
  showRows(stale);
  media::swapBrowser();
  if (play) {
    halt(audio);
    media::chooseBrowserPage();
    current.index = index;
    start(audio);
  } else publish();
}

// Deck selected. The browser stays at the same path and window on either outcome.
void finishTree(Audio &audio)
{
  using media::TreeResult;
  auto status = media::treeResult();
  if (status == TreeResult::Ready) {
    const char *path = media::firstTrack();
    status = TreeResult::Missing;
    bool valid = path && supportedHeader(path) && media::healthy(true);
    portENTER_CRITICAL(&lock);
    bool clear = pending == Action::None && !storageBusy;
    portEXIT_CRITICAL(&lock);
    if (!clear) return;  // Service cancellation or transport requests first.
    if (valid && Radio_TakeLocal(treeIntent)) {
      Mode previous = current.mode;
      halt(audio);
      if (audio.connecttoFS(media::filesystem(),path)) {
        media::commitTree();
        current.index = 0;
        current.mode = Mode::Playing;
        progressAt = sampled = millis();
        ++selection;
        status = TreeResult::Idle;
      } else {
        audio.stopSong();
        if (previous == Mode::Cued) current.mode = previous;
        if (previous == Mode::Playing || previous == Mode::Paused) {
          start(audio);
          if (!media::hasBrowser()) return;
          if (previous == Mode::Paused && current.mode == Mode::Playing && audio.pauseResume())
            current.mode = Mode::Paused;
        }
      }
    }
  }
  if (!media::healthy(true)) return fault(audio);
  media::swapBrowser();
  media::discardTree();
  showRows(false,status);
  media::swapBrowser();
  publish();
}

void command(Audio &audio, Action action, uint32_t intent)
{
  if (action == Action::Open || action == Action::Retry) {
    if (entered && action == Action::Open) return publish();
    halt(audio);
    entered = true;
    current = {};
    media::open(action == Action::Retry);
    publish();
    Diag_Memory(DiagPhase::RadioChange);
    return;
  }
  if (!entered) return;
  using media::Nav;
  auto state = media::state();
  if (action == Action::Cycle && state == media::State::Ready) {
    current.order = Order((int(current.order)+1)%4);
    return publish();
  }
  if ((action >= Action::Up && action <= Action::Rebuild && (state == media::State::Ready || state == media::State::Empty ||
       (state == media::State::Checking && action == Action::Root))) ||
      (state == media::State::Ready && action == Action::Toggle && media::directory(current.index))) {
    Nav nav = action == Action::Up ? Nav::Up : action == Action::Back ? Nav::Back :
              action == Action::Forward ? Nav::Forward : action == Action::Root ? Nav::Root :
              action == Action::Library ? Nav::Library : action == Action::Update ? Nav::Update :
              action == Action::Rebuild ? Nav::Rebuild : Nav::Enter;
    if (!media::canNavigate(nav,current.index)) return;
    if ((nav == Nav::Update || nav == Nav::Rebuild) &&
        (current.mode == Mode::Playing || current.mode == Mode::Paused || selecting || advancePending)) return;
    halt(audio);
    media::closeBrowser();
    media::navigate(nav,current.index);
    current.index = 0;
    return publish();
  }
  if (state != media::State::Ready) return;
  bool playing = current.mode == Mode::Playing;
  if (action == Action::Previous || action == Action::Next) {
    int count = media::count();
    // Paused skips close the old decoder and cue silently until Play.
    // Only the stopped folder picker can step onto directories.
    bool cue = current.mode == Mode::Paused || current.mode == Mode::Cued;
    int remaining = count;
    do {
      current.index = (current.index + count + (action == Action::Next ? 1 : -1)) % count;
    } while ((playing || cue) && --remaining && media::directory(current.index));
    if (playing) return start(audio);
    halt(audio);
    if (cue) current.mode = Mode::Cued;
  } else if (action == Action::Toggle) {
    if (!playing && current.mode != Mode::Paused) {
      if (Radio_TakeLocal(intent)) start(audio);
      return;
    }
    if (audio.pauseResume()) {
      current.mode = playing ? Mode::Paused : Mode::Playing;
      progressAt = millis();
    }
  } else if (action == Action::Stop) halt(audio);
  publish();
  Diag_Memory(DiagPhase::RadioChange);
}
}

Listing listing()
{
  portENTER_CRITICAL(&lock);
  Listing result = visible;
  portEXIT_CRITICAL(&lock);
  return result;
}

bool browse(Browse command, uint32_t version)
{
  portENTER_CRITICAL(&lock);
  bool accepted = !storageBusy && pending == Action::None;
  if (accepted) {
    pending = Action::Browser;
    pendingBrowse = command;
    pendingRevision = version;
    pendingIntent = Radio_Intent();
  }
  portEXIT_CRITICAL(&lock);
  return accepted;
}

void request(Action action)
{
  portENTER_CRITICAL(&lock);
  if (action == Action::Open && entered) {
    portEXIT_CRITICAL(&lock);
    return;
  }
  if (action == Action::Close || action == Action::Open ||
      (!storageBusy && (pending == Action::None || action == Action::Stop))) {
    pending = action;
    pendingIntent = Radio_Intent();
    if (action == Action::Open || action == Action::Retry) published.card = media::State::Checking;
  }
  portEXIT_CRITICAL(&lock);
}

void storage(Storage action, uint32_t generation)
{
  portENTER_CRITICAL(&lock);
  if (!storageBusy && action != Storage::Idle && generation == published.generation) {
    requestedEpoch = generation;
    requestedAt = millis();
    storageBusy = true;
    control = action;
    if (pending != Action::Open && pending != Action::Close) pending = Action::None;
  }
  portEXIT_CRITICAL(&lock);
}

// Also serviced while a network stream owns the decoder.
void serviceStorage(Audio &audio)
{
  portENTER_CRITICAL(&lock);
  Storage action = control;
  uint32_t epoch = requestedEpoch;
  portEXIT_CRITICAL(&lock);
  if (action == Storage::Idle) {
    // FAT can count clusters. Let queued radio startup run first and
    // defer this mount's one sample while streaming.
    if (!Radio_On() && media::captureSpace()) publish();
    if (!entered && !Radio_On() && media::state() == media::State::Mounted && !media::healthy()) {
      media::fail();
      publish();
    }
    return;
  }
  if (epoch == media::generation()) {
    if (entered) halt(audio);
    current = {};
    if (action == Storage::Eject) media::eject();
    else if (entered) media::open(true);
    else media::remount();
    if (!Radio_On()) media::captureSpace();
  }
  publish();
  portENTER_CRITICAL(&lock);
  control = Storage::Idle;
  storageBusy = false;
  portEXIT_CRITICAL(&lock);
}

View snapshot()
{
  portENTER_CRITICAL(&lock);
  View result = published;
  // booted() or a previous operation can publish while Open is queued.
  if (pending == Action::Open || pending == Action::Retry) result.card = media::State::Checking;
  if (storageBusy) {
    result.card = control == Storage::Eject ? media::State::Ejecting : media::State::Mounting;
    // A blocked driver does not authorize removal or a second mount.
    if (millis() - requestedAt >= 10000) result.card = media::State::Delayed;
  }
  portEXIT_CRITICAL(&lock);
  if (!Radio_Ready()) result.mode = Mode::Unavailable;
  return result;
}

void booted() { publish(); }

void eof() { ended = true; }

void yieldToRadio(Audio &audio)
{
  if (!entered) return;
  halt(audio);
  publish();
}

void shutdown(Audio &audio)
{
  portENTER_CRITICAL(&lock);
  pending = Action::None;
  storageBusy = false;
  control = Storage::Idle;
  portEXIT_CRITICAL(&lock);
  if (!entered) return;
  halt(audio);
  media::release();
  entered = false;
  current = {};
  current.mode = Mode::Unavailable;
  publish();
  Diag_Memory(DiagPhase::RadioChange);
}

bool pump(Audio &audio)
{
  portENTER_CRITICAL(&lock);
  if (storageBusy) {
    portEXIT_CRITICAL(&lock);
    return false;
  }
  Action action = pending;
  uint32_t intent = pendingIntent, version = pendingRevision;
  Browse op = pendingBrowse;
  pending = Action::None;
  portEXIT_CRITICAL(&lock);
  if (action > Action::Open && action < Action::Up && action != Action::Cycle)
    advancePending = selecting = false;
  if (action != Action::None && action != Action::Browser && action != Action::Cycle) cancelTree();
  if (action == Action::Close) shutdown(audio);
  else if (action == Action::Browser && entered) browserCommand(audio,op,version,intent);
  else if (action != Action::None) command(audio, action, intent);
  if (!entered) return false;
  if (media::browserPending()) {
    media::swapBrowser();
    bool scanning = media::state() == media::State::Checking;
    if (scanning) media::browseStep(cursor,current.mode == Mode::Playing || Radio_On());
    auto state = media::state();
    bool finished = scanning && state != media::State::Checking;
    if (finished && media::treeResult() == media::TreeResult::Idle && (state == media::State::Ready || state == media::State::Empty)) showRows();
    media::swapBrowser();
    if (state == media::State::Error || state == media::State::Locked) {
      fault(audio);
      return false;
    }
    if (finished) publish();
  }
  if (media::state() == media::State::Checking) {
    media::browseStep(current.index);
    publish();
  }
  if ((media::state() == media::State::Ready || media::state() == media::State::Empty) &&
      !media::healthy()) {
    fault(audio);
    return false;
  }
  if (media::treeResult() != media::TreeResult::Idle && treeIntent != Radio_Intent()) cancelTree();
  auto tree = media::treeResult();
  if (tree != media::TreeResult::Idle && tree != media::TreeResult::Reading &&
      media::state() != media::State::Checking) finishTree(audio);
  if (advancePending || selecting) {
    if (media::state() == media::State::Checking) return false;
    if (Radio_On() || media::state() != media::State::Ready ||
        (fromIndex && !media::details().indexed) || current.generation != media::generation()) {
      selecting = advancePending = false;
      return false;
    }
    if (advancePending) {
      advancePending = false;
      selecting = current.order == Order::One ||
                  media::advance(current.index,current.order == Order::Loop,current.order == Order::Shuffle);
      publish();
      return false;
    }
    // A repeat may need to pass several pages of child directories.
    while (current.index < media::count() && media::directory(current.index)) ++current.index;
    if (current.index == media::count() && current.index) {
      --current.index;
      selecting = media::advance(current.index,false,false);
      publish();
      return false;
    }
    selecting = false;
    portENTER_CRITICAL(&lock);
    bool clear = (pending == Action::None || pending == Action::Browser) && !storageBusy;
    portEXIT_CRITICAL(&lock);
    if (clear && !Radio_On()) start(audio);
    return false;
  }
  if (current.mode != Mode::Playing) return false;
  audio.loop();
  if (audio.localReadError()) {
    fault(audio);
    return false;
  }
  uint32_t now = millis();
  if (!audio.isRunning() || now - progressAt > 15000) {
    if (!media::healthy(true)) {
      fault(audio);
      return false;
    }
    bool complete = ended.exchange(false) && !audio.isRunning();
    audio.stopSong();
    current.mode = complete ? Mode::Ended : Mode::Invalid;
    advancePending = complete;
    fromIndex = media::details().indexed;
    if (complete && current.duration) current.elapsed = current.duration;
    publish();
    Diag_Memory(DiagPhase::RadioChange);
    return false;
  }
  if (now - sampled >= 250) {
    sampled = now;
    uint32_t elapsed = audio.getAudioCurrentTime();
    if (elapsed != current.elapsed) progressAt = now;
    current.elapsed = elapsed;
    current.duration = audio.getAudioFileDuration();
    current.bitrate = audio.getBitRate();
    current.rate = audio.getSampleRate();
    publish();
  }
  return true;
}
}
#endif
