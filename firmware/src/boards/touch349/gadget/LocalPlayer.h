#pragma once
#include "MediaCard.h"

class Audio;
struct App;
extern const App APP_MD349;

namespace player {
enum class Mode : uint8_t { Browse, Playing, Paused, Ended, Invalid, Unavailable };
enum class Action : uint8_t { None, Open, Close, Retry, Toggle, Previous, Next, Stop };
struct View {
  media::State card = media::State::Checking;
  Mode mode = Mode::Browse;
  int index = 0, count = 0;
  bool limited = false;
  char name[160]{};
  uint32_t elapsed = 0, duration = 0, bitrate = 0, rate = 0;
};
View snapshot();
void request(Action action);
// Radio task owns the engine, file and directory. No handles reach the UI.
bool pump(Audio &audio);
void yieldToRadio(Audio &audio);
void eof();
}
