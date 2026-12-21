#ifdef BOARD_TOUCH349
#include "LocalPlayer.h"
#include "Apps.h"
#include "Radio.h"
#include "Theme.h"
#include "Settings.h"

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

bool confirming, meterLive, storagePage, libraryPage, options, moving;
uint32_t drawn, selected, scrolledAt, libraryEpoch;
player::Storage confirmStorage;
uint32_t confirmEpoch, confirmTime;
int lastIndex;
uint32_t shownAt;

void enter() { options = libraryPage = storagePage = false; player::resetStorageUI(); confirming = false; lastIndex = -1; player::request(Action::Open); }
void leave() { confirming = false; player::resetStorageUI(); }

const char *cardText(media::State s)
{
  switch (s) {
    case media::State::Safe: return L("SAFE TO REMOVE","ÇIKARILABİLİR");
    case media::State::Locked: return L("SD FAULT - RESTART","SD HATASI - YENİDEN BAŞLAT");
    case media::State::Mounting: return L("MOUNTING...","BAĞLANIYOR...");
    case media::State::Ejecting: return L("EJECTING...","ÇIKARILIYOR...");
    case media::State::Delayed: return L("SD STALLED - WAIT","SD MEŞGUL - BEKLE");
    case media::State::Mounted: return L("READY","HAZIR");
    case media::State::Ready: return L("READY","HAZIR");
    case media::State::NoCard: return L("NO CARD","KART YOK");
    case media::State::Error: return L("CARD ERROR","KART HATASI");
    case media::State::Empty: return L("NO TRACKS","PARÇA YOK");
    case media::State::Unsupported: return L("V2 REQUIRED","V2 GEREKLİ");
    default: return L("READING...","OKUNUYOR...");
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
  text(line, 12, 39, v.count >= 1000 ? 1 : 2, ink);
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
  if (v.mode == Mode::Invalid) text(L("INVALID TRACK","GEÇERSİZ"), x+14, 65, 2, ink);
  else if (v.mode == Mode::Ended) text(L("END","SON"), x+14, 65, 2, ink);
  else if (v.mode == Mode::Paused) text(L("PAUSED","DURAKLATILDI"), x+14, 65, 2, ink);
  else if (v.mode == Mode::Cued) text(L("READY","HAZIR"), x+14, 65, 2, ink);
  else if (v.mode == Mode::Playing) {
    if (v.bitrate >= 1000 && v.bitrate < 10000000) {
      snprintf(line, sizeof(line), "%lu KBPS", (unsigned long)v.bitrate/1000);
      x = text(line, x+8, 65, 2, label);
    }
    if (v.rate && v.rate < 1000000) {
      snprintf(line, sizeof(line), "%lu HZ", (unsigned long)v.rate);
      text(line, x+8, 65, 2, label);
    }
  } else text(L("BROWSE","SEÇİM"), x+14, 65, 2, label);

  int progress = v.duration ? uint64_t(min(v.elapsed, v.duration))*56/v.duration : 0;
  for (int i = 0; i < 56; ++i) rect(12+8*i, 94, 6, 6, i < progress ? ink.c : edge);
  uint8_t levels[RADIO_BANDS]{};
  if (v.mode == Mode::Playing) Radio_Levels(levels);
  for (int i = 0; i < RADIO_BANDS; ++i)
    for (int j = 0; j < 10; ++j)
      rect(477+11*i, 96-6*j, 8, 4, j < levels[i] ? ink.c : rgb(22, 43, 45));

  const char *buttons[] = {L("PREV","ÖNCEKİ"), v.folder ? L("OPEN","AÇ") :
    v.mode == Mode::Playing ? L("PAUSE","DURAKLAT") : L("PLAY","ÇAL"),
    L("NEXT","SONRAKİ"), L("STOP","DUR"), "VOL-", "VOL+"};
  for (int i = 0; i < 6; ++i) transport(i).draw(buttons[i], ink, i == 1);
}

constexpr Key library{350,0,105,30};
Key option(int i) { return {10+156*(i%4), 65+52*(i/4), 150, 46}; }
bool enabledOption(int i, const media::Details &d)
{
  constexpr media::Nav nav[] = {media::Nav::Up, media::Nav::Back, media::Nav::Forward,
    media::Nav::Root, media::Nav::Library, media::Nav::Update, media::Nav::Rebuild};
  return i == 7 || media::available(nav[i],d);
}

using player::Browse;
constexpr Key playTree{340,6,162,36}, retryLibrary{135,102,220,54},
              deckKey{510,6,122,36}, menuKey{510,46,122,37},
              parentKey{510,87,122,37}, rootKey{510,128,122,37},
              earlier{440,46,64,57}, later{440,108,64,57};
Key row(int i) { return {8,46+i*41,426,37}; }

bool maintenance(const player::View &v)
{
  return v.mode != Mode::Playing && v.mode != Mode::Paused;
}

void catalog(const player::View &v, const media::Details &d, Ink ink)
{
  char line[80];
  snprintf(line,sizeof(line),L("PAGE %d   %lu/%lu MIB FREE AT MOUNT","SAYFA %d   %lu/%lu MIB BOŞ (BAĞLAMA)"),
           d.page+1,(unsigned long)d.available,(unsigned long)d.capacity);
  text(d.capacity ? line : L("SPACE N/A","ALAN BİLİNMİYOR"),12,9,2,ink);
  snprintf(line,sizeof(line),L("%d TRACKS  %d SKIP","%d PARÇA  %d ATLANDI"),d.tracks,d.skipped);
  text(!maintenance(v) ? L("STOP PLAYBACK TO UPDATE","GÜNCELLEME İÇİN ÇALMAYI DURDUR") :
       d.problem ? L("CHECK INDEX","DİZİNİ KONTROL ET") : line,12,35,2,label);
  const char *names[] = {L("PARENT","ÜST"),L("PAGE -","SAYFA -"),L("PAGE +","SAYFA +"),
    L("ROOT","KÖK"),L("INDEX","DİZİN"),L("UPDATE","GÜNCELLE"),
    d.tracks ? L("REBUILD","YENİLE") : L("CREATE","OLUŞTUR"),L("BACK","GERİ")};
  for (int i=0; i<8; ++i)
    if (enabledOption(i,d) && ((i!=5 && i!=6) || maintenance(v))) option(i).draw(names[i],ink,i==4);
}

int marqueeOffset(int spill, uint32_t elapsed)
{
  if (spill <= 0) return 0;
  int step = int((elapsed/40)%(spill+80))-35;
  if (step >= 0 && step < spill) moving = true;
  return constrain(step,0,spill);
}

void marquee(const char *name, int x, int y, int end, Ink ink)
{
  int spill = textWidth(name,2)-(end-x);
  int offset = marqueeOffset(spill,millis()-scrolledAt);
  clip(x,y-5,end,y+20);
  text(name,x-offset,y,2,ink);
  noClip();
}

void browser(const player::View &v, const player::Listing &b, Ink ink)
{
  if (drawn != b.revision) scrolledAt = millis();
  drawn = b.revision;
  deckKey.draw(L("PLAYER","ÇALAR"),ink,true);
  if (b.failed) {
    center(L("LIBRARY UNAVAILABLE","ARŞİVE ERİŞİLEMİYOR"),245,23,3,ink);
    center(L("UNABLE TO OPEN MUSIC LIBRARY.","MÜZİK ARŞİVİ AÇILAMADI."),245,65,2,label);
    retryLibrary.draw(L("RETRY","TEKRAR DENE"),ink,true);
    return;
  }
  if (!b.ready || b.busy) {
    center(L("READING...","OKUNUYOR..."),245,75,2,ink);
    if (b.busy) rootKey.draw(L("CANCEL","İPTAL"),ink);
    return;
  }
  if (options) { clear(glass); return catalog(v,b.details,ink); }
  text(L("LIBRARY","ARŞİV"),12,16,2,ink);
  rect(106,11,2,22,edge);
  const char *title = b.details.indexed ? L("ALL TRACKS","TÜM PARÇALAR") :
                      *b.folder ? b.folder : L("/ ROOT","/ KÖK");
  using media::TreeResult;
  if (b.tree == TreeResult::LimitReached) title = L("FOLDER LIMIT","KLASÖR SINIRI");
  if (b.tree == TreeResult::Missing) title = L("READ FAILED","OKUMA HATASI");
  if (b.tree == TreeResult::Empty) title = L("NO TRACKS","PARÇA YOK");
  if (!b.details.indexed) playTree.draw(L("PLAY ALL","TÜMÜNÜ ÇAL"),ink,true);
  marquee(b.stale ? L("TRACK MISSING","PARÇA YOK") : title,119,16,b.details.indexed ? 402 : 334,label);
  char number[12];
  snprintf(number,sizeof(number),"%04d",b.details.page*64+b.first+1);
  if (*b.rows[0].name && b.details.indexed) text(number,423,16,2,label);
  if (!*b.rows[0].name) center(L("NO TRACKS","PARÇA YOK"),220,95,2,label);
  menuKey.draw(b.details.problem ? L("INDEX !","DİZİN !") : L("OPTIONS","SEÇENEK"),ink);
  if (media::available(media::Nav::Up,b.details)) parentKey.draw(L("PARENT","ÜST DİZİN"),ink);
  rootKey.draw(media::available(media::Nav::Root,b.details) ? L("ROOT","KÖK") : L("REFRESH","YENİLE"),ink);
  if (b.earlier) earlier.draw("<<",ink);
  if (b.later) later.draw(">>",ink);
  for (int i=0; i<3; ++i) {
    const auto &entry = b.rows[i];
    if (!*entry.name) break;
    auto k = row(i);
    bool active = b.active == i;
    rect(k.x,k.y,k.w,k.h,active ? ink.c : rgb(19,34,39));
    Ink fg = active ? Ink{glass} : ink;
    if (entry.directory) {
      rect(20,k.y+11,12,4,ink.c);
      frame(20,k.y+14,24,14,ink.c);
    } else if (active) center(v.mode == Mode::Paused ? "II" : ">",32,k.y+11,2,fg);
    else {
      snprintf(number,sizeof(number),"%02d",b.first+i+1);
      center(number,32,k.y+11,2,label);
    }
    marquee(entry.name,59,k.y+11,425,fg);
  }
}

void draw(const DateTime &)
{
  clear(glass);
  auto v = player::snapshot();
  meterLive = v.mode == Mode::Playing;
  moving = false;
  Ink ink = phosphor();
  text("PHOSPHOR", 12, 11, 2, label);
  text("MD-349", 124, 11, 2, ink);
  const char *order[] = {L("SEQUENCE","SIRALI"), L("REPEAT ONE","TEK TEKRAR"), L("REPEAT ALL","TÜM TEKRAR"), L("SHUFFLE","KARIŞIK")};
  text("DIGITAL AUDIO SYSTEM", 215, 2, 1, label);
  text(order[int(v.order)], 215, 14, 2, ink);
  if (libraryEpoch != v.generation ||
      (v.card != State::Ready && v.card != State::Empty && v.card != State::Checking)) libraryPage = false;
  if (libraryPage) {
    auto b = player::listing();
    if (b.selection == selected) { clear(glass); return browser(v,b,ink); }
    libraryPage = false;
  }
  if (v.card == State::Ready || v.card == State::Empty)
    library.draw(L("LIBRARY","ARŞİV"),ink);
  if (storagePage) {
    clear(glass);
    Key{12,52,170,54}.draw(L("BACK","GERİ"), ink);
    player::drawStorage();
    return;
  }
  Key{463,0,66,30}.draw("SD", ink);
  char volume[12];
  snprintf(volume, sizeof(volume), "VOL %03d", Radio_Volume());
  text(volume, 545, 11, 2, ink);
  rect(11, 30, 618, 1, edge);

  if (v.card != State::NoCard || v.mode == Mode::Unavailable) confirming = false;
  if (v.mode == Mode::Unavailable) center(L("AUDIO BUSY - REOPEN","SES MEŞGUL - TEKRAR AÇ"), 320, 86, 2, label);
  else if (confirming) {
    center(L("Restart MP3 player?","Çalar yeniden başlasın mı?"), 320, 56, 3, ink);
    yes.draw(L("Yes","Evet"), ink);
    no.draw(L("No","Hayır"), ink);
  } else if (v.card == State::Checking) {
    char line[64];
    snprintf(line,sizeof(line),L("%d TRACKS  %d DIR  %d SKIP","%d PARÇA  %d DİZİN  %d ATLANDI"),v.details.tracks,v.details.folders,v.details.skipped);
    center(L("LOADING LIBRARY","ARŞİV YÜKLENİYOR"),320,39,2,ink);
    center(line,320,63,2,ink);
    yes.draw(L("CANCEL","İPTAL"),ink);
  } else if (v.card == State::Ready) deck(v, ink);
  else {
    lastIndex = -1;
    center(v.card == State::Empty && v.details.problem ? L("INDEX ERROR","DİZİN HATASI") : cardText(v.card), 320, 72, 3, ink);
    if (canRetry(v.card)) {
      frame(retry.x, retry.y, retry.w, retry.h, edge);
      center(L("TAP TO RETRY","TEKRAR DENE"), 320, 111, 2, label);
    }
  }
}

bool gesture(Gesture g, int x, int y)
{
  if (g != Gesture::Tap) return false;
  auto v = player::snapshot();
  if (libraryPage) {
    auto b = player::listing();
    if (b.revision != drawn || selected != b.selection) return true;
    if (!options && deckKey.hit(x,y)) {
      if (b.tree == media::TreeResult::Reading) player::browse(Browse::Root,drawn);
      libraryPage = false;
      return true;
    }
    if (!b.ready) {
      if (b.failed && retryLibrary.hit(x,y)) player::browse(Browse::Open,drawn);
      return true;
    }
    if (options) {
      constexpr Browse commands[] = {Browse::Parent,Browse::PageBack,Browse::PageNext,Browse::Root,Browse::Index};
      for (int i=0; i<8; ++i) if (option(i).hit(x,y) && enabledOption(i,b.details)) {
        if (i<5) player::browse(commands[i],drawn);
        else if (i<7) {
          if (!maintenance(v)) return true;
          libraryPage = false;
          player::request(i==5 ? Action::Update : Action::Rebuild);
        }
        options = false;
        break;
      }
    } else if (rootKey.hit(x,y)) player::browse(Browse::Root,drawn);
    else if (!b.busy) {
      if (!b.details.indexed && playTree.hit(x,y)) player::browse(Browse::PlayTree,drawn);
      else if (menuKey.hit(x,y)) options = true;
      else if (parentKey.hit(x,y)) player::browse(Browse::Parent,drawn);
      else if (earlier.hit(x,y)) player::browse(Browse::Earlier,drawn);
      else if (later.hit(x,y)) player::browse(Browse::Later,drawn);
      else for (int i=0; i<3; ++i)
        if (row(i).hit(x,y) && *b.rows[i].name) player::browse(Browse(int(Browse::First)+i),drawn);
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
    options = false;
    libraryEpoch = v.generation;
    selected = player::listing().selection;
    scrolledAt = millis();
    libraryPage = player::browse(Browse::Open,0);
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
uint32_t interval() { return (libraryPage ? moving : meterLive) ? 66 : 150; }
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
  text(L("SD CARD","SD KART"), 226, 12, 2, label);
  text(cardText(v.card), 226, 40, 2, phosphor());
  if (!actionable(v.card)) return;
  if (confirmStorage != Storage::Idle) text(L("TAP AGAIN TO CONFIRM","ONAY İÇİN TEKRAR DOKUN"), 226, 74, 2, label);
  mountKey.draw(mounted(v.card) ? L("REMOUNT","TEKRAR BAĞLA") : L("MOUNT","BAĞLA"), phosphor(), confirmStorage == Storage::Mount);
  if (mounted(v.card)) ejectKey.draw(L("EJECT","ÇIKAR"), phosphor(), confirmStorage == Storage::Eject);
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
