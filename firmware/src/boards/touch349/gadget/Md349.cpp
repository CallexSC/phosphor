#ifdef BOARD_TOUCH349
#include "LocalPlayer.h"
#include "Apps.h"
#include "Radio.h"
#include "Vfd.h"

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

void enter() { player::request(Action::Open); }
void leave() { player::request(Action::Close); }

const char *cardText(media::State s)
{
  switch (s) {
    case media::State::NoCard: return "NO CARD";
    case media::State::Error: return "CARD ERROR";
    case media::State::Empty: return "NO TRACKS";
    case media::State::Unsupported: return "V2 REQUIRED";
    default: return "READING...";
  }
}

void draw(const DateTime &)
{
  clear();
  auto v = player::snapshot();
  text("MD-349", 12, 9, 2, HOT_INK);
  if (v.mode == player::Mode::Unavailable) {
    text("AUDIO BUSY - REOPEN", 90, 72, 2, LIT_INK);
    return;
  }
  if (v.card != media::State::Ready) {
    text(cardText(v.card), 110, 56, 3, LIT_INK);
    if (v.card != media::State::Checking) text("TAP TO RETRY", 110, 110, 2, DIM_INK);
    return;
  }
  char line[64];
  snprintf(line, sizeof(line), "%d/%d   %lu:%02lu / %lu:%02lu    VOL %d", v.index + 1, v.count,
           (unsigned long)v.elapsed / 60, (unsigned long)v.elapsed % 60,
           (unsigned long)v.duration / 60, (unsigned long)v.duration % 60, Radio_Volume());
  text(line, 120, 9, 2, DIM_INK);
  text(v.name, 12, 44, 2, LIT_INK);
  if (v.mode == player::Mode::Invalid) text("INVALID TRACK", 12, 77, 2, HOT_INK);
  else if (v.mode == player::Mode::Ended) text("END", 12, 77, 2, HOT_INK);
  const char *buttons[] = {"PREV", v.mode == player::Mode::Playing ? "PAUSE" : "PLAY", "NEXT", "STOP", "VOL-", "VOL+"};
  for (int i = 0; i < 6; ++i) {
    frame(4 + i * 106, 112, 101, 54, DIM);
    text(buttons[i], 12 + i * 106, 130, 2, LIT_INK);
  }
}

bool gesture(Gesture g, int x, int y)
{
  if (g != Gesture::Tap) return false;
  auto v = player::snapshot();
  if (v.mode == player::Mode::Unavailable) return true;
  if (v.card != media::State::Ready) {
    if (v.card != media::State::Checking) player::request(Action::Retry);
    return true;
  }
  if (y < 110) return true;
  switch (x / 106) {
    case 0: player::request(Action::Previous); break;
    case 1: player::request(Action::Toggle); break;
    case 2: player::request(Action::Next); break;
    case 3: player::request(Action::Stop); break;
    case 4: Radio_SetVolume(Radio_Volume() - 5); break;
    case 5: Radio_SetVolume(Radio_Volume() + 5); break;
  }
  return true;
}
uint32_t interval() { return 150; }
}

const App APP_MD349 = {"md349", "MD-349", "MD-349", icon, true, true, enter, leave, draw, gesture, nullptr, interval};
#endif
