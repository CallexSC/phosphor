#ifdef BOARD_TOUCH349
#include "LocalPlayer.h"
#include "Apps.h"
#include "Radio.h"
#include "Theme.h"

namespace {
using namespace vfd;
using player::Action;

void icon(int x, int y, uint16_t color)
{
  frame(x, y + 4, 48, 40, color);
  for (int i = 0; i < 5; ++i) {
    int h = 8 + (i * 13) % 21;
    rect(x + 6 + i * 8, y + 37 - h, 4, h, color);
  }
}

bool confirming, meterLive, storagePage, libraryPage;
player::Storage confirmStorage;
uint32_t confirmEpoch, confirmTime;
int lastIndex;
uint32_t shownAt;

void enter() { libraryPage = storagePage = false; player::resetStorageUI(); confirming = false; lastIndex = -1; player::request(Action::Open); }
void leave() { confirming = false; player::resetStorageUI(); }

const char *cardText(media::State s)
{
  switch (s) {
    case media::State::Safe: return "SAFE TO REMOVE";
    case media::State::Locked: return "SD FAULT - RESTART";
    case media::State::Mounting: return "MOUNTING...";
    case media::State::Ejecting: return "EJECTING...";
    case media::State::Delayed: return "SD STALLED - WAIT";
    case media::State::Mounted: return "READY";
    case media::State::Ready: return "READY";
    case media::State::NoCard: return "NO CARD";
    case media::State::Error: return "CARD ERROR";
    case media::State::Empty: return "NO TRACKS";
    case media::State::Unsupported: return "V2 REQUIRED";
    default: return "READING...";
  }
}

using player::Mode;
using media::State;
using px::rgb;
constexpr uint16_t glass = rgb(4, 12, 16), edge = rgb(46, 73, 78);
constexpr Ink label{rgb(176, 199, 193)};

Ink phosphor()
{
  switch (theme::current()) {
    case theme::VFD: return {rgb(85, 255, 232), rgb(12, 79, 78)};
    case theme::C64: return {rgb(143, 255, 125)};
    default: return {rgb(255, 191, 74)};
  }
}

void center(const char *s, int x, int y, int pitch, Ink ink)
{
  text(s, x - textWidth(s, pitch) / 2, y, pitch, ink);
}

struct Key {
  int x, y, w, h;
  bool hit(int tx, int ty) const { return tx >= x && tx < x+w && ty >= y && ty < y+h; }
  void draw(const char *title, Ink ink, bool primary = false) const
  {
    rect(x, y, w, h, primary ? ink.c : rgb(19, 34, 39));
    frame(x, y, w, h, primary ? ink.c : edge);
    center(title, x+w/2, y+h/2-7, 2, primary ? Ink{glass} : ink);
  }
};
constexpr Key retry{125, 44, 390, 105}, yes{135, 101, 175, 56}, no{330, 101, 175, 56};
Key transport(int i) { return {10 + 104*i, 115, 100, 48}; }

bool canRetry(State s) { return s == State::NoCard || s == State::Error || s == State::Empty; }

void counter(char *dst, uint32_t seconds)
{
  if (seconds >= 3600000) strlcpy(dst, "--:--", 8);
  else if (seconds >= 60000) snprintf(dst, 8, "%luh", (unsigned long)seconds / 3600);
  else snprintf(dst, 8, "%lu:%02lu", (unsigned long)seconds / 60, (unsigned long)seconds % 60);
}

void deck(const player::View &v, Ink ink)
{
  char line[48], elapsed[8], duration[8] = "--:--";
  snprintf(line, sizeof(line), "%03d/%03d%s", v.index+1, v.count, v.limited ? "+" : "");
  text(line, 12, 39, 2, ink);
  if (v.index != lastIndex) { shownAt = millis(); lastIndex = v.index; }
  int spill = textWidth(v.name, 2) - 342;
  int offset = 0;
  if (spill > 0) {
    int t = ((millis() - shownAt) / 36) % (spill + 90);
    offset = constrain(t - 40, 0, spill);
  }
  clip(118, 34, 462, 58);
  text(v.name, 118-offset, 39, 2, ink);
  noClip();

  counter(elapsed, v.elapsed);
  if (v.duration) counter(duration, v.duration);
  snprintf(line, sizeof(line), "%s / %s", elapsed, duration);
  text(line, 12, 65, 2, label);
  const char *ext = strrchr(v.name, '.');
  int x = text(v.folder ? "DIR" : ext ? ext+1 : "", 205, 65, 2, ink);
  if (v.mode == Mode::Invalid) text("INVALID TRACK", x+14, 65, 2, ink);
  else if (v.mode == Mode::Ended) text("END", x+14, 65, 2, ink);
  else if (v.mode == Mode::Paused) text("PAUSED", x+14, 65, 2, ink);
  else if (v.mode == Mode::Playing) {
    if (v.bitrate >= 1000 && v.bitrate < 10000000) {
      snprintf(line, sizeof(line), "%lu KBPS", (unsigned long)v.bitrate/1000);
      x = text(line, x+8, 65, 2, label);
    }
    if (v.rate && v.rate < 1000000) {
      snprintf(line, sizeof(line), "%lu HZ", (unsigned long)v.rate);
      text(line, x+8, 65, 2, label);
    }
  } else text("BROWSE", x+14, 65, 2, label);

  int progress = v.duration ? uint64_t(min(v.elapsed, v.duration))*56/v.duration : 0;
  for (int i = 0; i < 56; ++i) rect(12+8*i, 94, 6, 6, i < progress ? ink.c : edge);
  uint8_t levels[RADIO_BANDS]{};
  if (v.mode == Mode::Playing) Radio_Levels(levels);
  for (int i = 0; i < RADIO_BANDS; ++i)
    for (int j = 0; j < 10; ++j)
      rect(477+11*i, 96-6*j, 8, 4, j < levels[i] ? ink.c : rgb(22, 43, 45));

  const char *buttons[] = {"PREV", v.folder ? "OPEN" : v.mode == Mode::Playing ? "PAUSE" : "PLAY", "NEXT", "STOP", "VOL-", "VOL+"};
  for (int i = 0; i < 6; ++i) transport(i).draw(buttons[i], ink, i == 1);
}

constexpr Key library{350,0,105,30};
Key option(int i) { return {10+156*(i%4), 65+52*(i/4), 150, 46}; }
constexpr Action choices[] = {Action::Up, Action::Back, Action::Forward, Action::Root,
                              Action::Library, Action::Update, Action::Rebuild, Action::None};
bool enabledOption(int i, const media::Details &d)
{
  constexpr media::Nav nav[] = {media::Nav::Up, media::Nav::Back, media::Nav::Forward,
    media::Nav::Root, media::Nav::Library, media::Nav::Update, media::Nav::Rebuild};
  return i == 7 || media::available(nav[i],d);
}

void catalog(const player::View &v, Ink ink)
{
  const auto &d = v.details;
  char line[80];
  snprintf(line,sizeof(line),"%s  PAGE %d   %lu/%lu MIB FREE AT MOUNT",d.indexed ? "LIBRARY" : "FOLDERS",
           d.page+1,(unsigned long)d.available,(unsigned long)d.capacity);
  if (!d.capacity) snprintf(line,sizeof(line),"PAGE %d   SPACE N/A",d.page+1);
  text(line,12,9,2,ink);
  snprintf(line,sizeof(line),"%s%d TRACKS  %d DIR  %d SKIP",d.problem ? "CHECK INDEX  " : "",
           d.tracks,d.folders,d.skipped);
  text(line,12,35,2,label);
  const char *names[] = {"UP","PAGE -","PAGE +","ROOT","LIBRARY","UPDATE",
                         d.tracks ? "REBUILD" : "CREATE","CLOSE"};
  for (int i=0; i<8; ++i)
    if (enabledOption(i,d)) option(i).draw(names[i],ink,i==4);
}

void draw(const DateTime &)
{
  clear(glass);
  auto v = player::snapshot();
  meterLive = v.mode == Mode::Playing;
  Ink ink = phosphor();
  text("PHOSPHOR", 12, 11, 2, label);
  text("MD-349", 124, 11, 2, ink);
  const char *order[] = {"SEQUENCE", "REPEAT ONE", "REPEAT ALL", "SHUFFLE"};
  text("DIGITAL AUDIO SYSTEM", 215, 2, 1, label);
  text(order[int(v.order)], 215, 14, 2, ink);
  if (v.card != State::Ready && v.card != State::Empty) libraryPage = false;
  if (libraryPage) { clear(glass); return catalog(v,ink); }
  if (v.card == State::Ready || v.card == State::Empty)
    library.draw(v.details.problem ? "INDEX !" : "LIBRARY",ink);
  if (storagePage) {
    clear(glass);
    Key{12,52,170,54}.draw("BACK", ink);
    player::drawStorage();
    return;
  }
  Key{463,0,66,30}.draw("SD", ink);
  char volume[12];
  snprintf(volume, sizeof(volume), "VOL %03d", Radio_Volume());
  text(volume, 545, 11, 2, ink);
  rect(11, 30, 618, 1, edge);

  if (v.card != State::NoCard || v.mode == Mode::Unavailable) confirming = false;
  if (v.mode == Mode::Unavailable) center("AUDIO BUSY - REOPEN", 320, 86, 2, label);
  else if (confirming) {
    center("Restart MP3 player?", 320, 56, 3, ink);
    yes.draw("Yes", ink);
    no.draw("No", ink);
  } else if (v.card == State::Checking) {
    char line[64];
    snprintf(line,sizeof(line),"%d TRACKS  %d DIR  %d SKIP",v.details.tracks,v.details.folders,v.details.skipped);
    center("LOADING LIBRARY",320,39,2,ink);
    center(line,320,63,2,ink);
    yes.draw("CANCEL",ink);
  } else if (v.card == State::Ready) deck(v, ink);
  else {
    lastIndex = -1;
    center(v.card == State::Empty && v.details.problem ? "INDEX ERROR" : cardText(v.card), 320, 72, 3, ink);
    if (canRetry(v.card)) {
      frame(retry.x, retry.y, retry.w, retry.h, edge);
      center("TAP TO RETRY", 320, 111, 2, label);
    }
  }
}

bool gesture(Gesture g, int x, int y)
{
  if (g != Gesture::Tap) return false;
  auto v = player::snapshot();
  if (libraryPage) {
    for (int i=0; i<8; ++i) if (option(i).hit(x,y)) {
      if (!enabledOption(i,v.details)) return true;
      libraryPage = false;
      if (i<7) player::request(choices[i]);
      break;
    }
    return true;
  }
  if (storagePage) {
    if (Key{12,52,170,54}.hit(x,y)) storagePage = false;
    else player::tapStorage(x,y);
    return true;
  }
  if (!confirming && Key{463,0,66,30}.hit(x,y)) {
    player::resetStorageUI();
    storagePage = true;
    return true;
  }
  if (v.mode == Mode::Unavailable) return true;
  if (confirming) {
    if (no.hit(x,y)) confirming = false;
    else if (yes.hit(x,y)) {
      confirming = false;
      if (v.card == State::NoCard) player::request(Action::Retry);
    }
    return true;
  }
  if (v.card == State::Checking && yes.hit(x,y)) {
    player::request(Action::Root);
    return true;
  }
  if ((v.card == State::Ready || v.card == State::Empty) && library.hit(x,y)) {
    libraryPage = true;
    return true;
  }
  if (v.card == State::Ready && Key{205,0,140,30}.hit(x,y)) {
    player::request(Action::Cycle);
    return true;
  }
  if (v.card != State::Ready) {
    if (retry.hit(x,y) && canRetry(v.card)) {
      if (v.card == State::NoCard) confirming = true;
      else player::request(Action::Retry);
    }
    return true;
  }
  for (int i = 0; i < 6; ++i) {
    if (!transport(i).hit(x,y)) continue;
    constexpr Action controls[] = {Action::Previous, Action::Toggle, Action::Next, Action::Stop};
    if (i < 4) player::request(controls[i]);
    else Radio_SetVolume(Radio_Volume() + (i == 4 ? -5 : 5));
    break;
  }
  return true;
}
uint32_t interval() { return meterLive ? 66 : 150; }
}

namespace player {
namespace {
constexpr Key mountKey{226,108,190,52}, ejectKey{426,108,194,52};

bool mounted(State s)
{
  return s == State::Ready || s == State::Mounted || s == State::Empty || s == State::Checking;
}

bool actionable(State s)
{
  return s != State::Locked && s != State::Delayed && s != State::Unsupported &&
         s != State::Mounting && s != State::Ejecting;
}
}

bool modal() { return confirming || (confirmStorage != Storage::Idle && millis() - confirmTime <= 5000); }
void resetStorageUI() { confirmStorage = Storage::Idle; }

void drawStorage()
{
  View v = snapshot();
  if (millis() - confirmTime > 5000 || confirmEpoch != v.generation) resetStorageUI();
  text("SD CARD", 226, 12, 2, label);
  text(cardText(v.card), 226, 40, 2, phosphor());
  if (!actionable(v.card)) return;
  if (confirmStorage != Storage::Idle) text("TAP AGAIN TO CONFIRM", 226, 74, 2, label);
  mountKey.draw(mounted(v.card) ? "REMOUNT" : "MOUNT", phosphor(), confirmStorage == Storage::Mount);
  if (mounted(v.card)) ejectKey.draw("EJECT", phosphor(), confirmStorage == Storage::Eject);
}

void tapStorage(int x, int y)
{
  View v = snapshot();
  if (!actionable(v.card)) return;
  Storage next = mountKey.hit(x,y) ? Storage::Mount :
    mounted(v.card) && ejectKey.hit(x,y) ? Storage::Eject : Storage::Idle;
  if (next != Storage::Idle && next == confirmStorage && confirmEpoch == v.generation &&
      millis() - confirmTime <= 5000) {
    storage(next, v.generation);
    resetStorageUI();
  } else {
    confirmStorage = next;
    confirmTime = millis();
    confirmEpoch = v.generation;
  }
}
}

const App APP_MD349 = {"md349", "MD-349", "MD-349", icon, false, true, enter, leave, draw, gesture, nullptr, interval};
#endif
