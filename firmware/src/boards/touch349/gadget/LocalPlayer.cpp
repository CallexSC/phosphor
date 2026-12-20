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
uint32_t pendingIntent;
Storage control;
bool storageBusy;
uint32_t requestedEpoch, requestedAt;
std::atomic<bool> entered{false};
bool advancePending, selecting, fromIndex;
std::atomic<bool> ended{false};
uint32_t progressAt, sampled;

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
  portENTER_CRITICAL(&lock);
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
  if ((action >= Action::Up && (state == media::State::Ready || state == media::State::Empty ||
       (state == media::State::Checking && action == Action::Root))) ||
      (state == media::State::Ready && action == Action::Toggle && media::directory(current.index))) {
    Nav nav = action == Action::Up ? Nav::Up : action == Action::Back ? Nav::Back :
              action == Action::Forward ? Nav::Forward : action == Action::Root ? Nav::Root :
              action == Action::Library ? Nav::Library : action == Action::Update ? Nav::Update :
              action == Action::Rebuild ? Nav::Rebuild : Nav::Enter;
    if (!media::canNavigate(nav,current.index)) return;
    halt(audio);
    media::navigate(nav,current.index);
    current.index = 0;
    return publish();
  }
  if (state != media::State::Ready) return;
  bool playing = current.mode == Mode::Playing;
  if (action == Action::Previous || action == Action::Next) {
    int count = media::count();
    current.index = (current.index + count + (action == Action::Next ? 1 : -1)) % count;
    if (playing && !media::directory(current.index)) return start(audio);
    halt(audio);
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
  uint32_t intent = pendingIntent;
  pending = Action::None;
  portEXIT_CRITICAL(&lock);
  if (action > Action::Open && action < Action::Up) advancePending = selecting = false;
  if (action == Action::Close) shutdown(audio);
  else if (action != Action::None) command(audio, action, intent);
  if (!entered) return false;
  if (media::state() == media::State::Checking) {
    media::browseStep(current.index);
    publish();
  }
  if ((media::state() == media::State::Ready || media::state() == media::State::Empty) &&
      !media::healthy()) {
    fault(audio);
    return false;
  }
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
    bool clear = pending == Action::None && !storageBusy;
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
