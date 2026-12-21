#pragma once
#include "MediaCard.h"

class Audio;
struct App;
extern const App APP_MD349;

namespace player {
enum class Mode : uint8_t { Browse, Playing, Paused, Ended, Invalid, Unavailable, Cued };
enum class Storage : uint8_t { Idle, Mount, Eject };
enum class Order : uint8_t { Linear, One, Loop, Shuffle };
enum class Action : uint8_t { None, Open, Close, Retry, Toggle, Previous, Next, Stop, Cycle, Up, Back, Forward, Root, Library, Update, Rebuild, Browser };
struct View {
  media::State card = media::State::Checking;
  Mode mode = Mode::Browse;
  Order order = Order::Linear;
  int index = 0, count = 0;
  uint32_t generation = 0;
  bool limited = false;
  media::Details details{};
  bool folder = false;
  char name[240]{};
  uint32_t elapsed = 0, duration = 0, bitrate = 0, rate = 0;
};
enum class Browse : uint8_t { Open, Parent, Root, Earlier, Later, PageBack, PageNext, Index, PlayTree, First, Second, Third };
struct Listing {
  media::TreeResult tree = media::TreeResult::Idle;
  media::Details details{};
  uint32_t revision = 0, selection = 0;
  bool ready = false, busy = false, failed = false, stale = false, earlier = false, later = false;
  int first = 0, active = -1;
  char folder[240]{};
  struct Row { bool directory; char name[240]; } rows[3]{};
};
Listing listing();
bool browse(Browse command, uint32_t revision);
View snapshot();
void storage(Storage action, uint32_t generation);
void booted();
void serviceStorage(Audio &audio);
void drawStorage();
void tapStorage(int x, int y);
bool modal();
void resetStorageUI();
void request(Action action);
// Radio task owns the engine, file and directory. No handles reach the UI.
bool pump(Audio &audio);
void yieldToRadio(Audio &audio);
void shutdown(Audio &audio);
void eof();
}
