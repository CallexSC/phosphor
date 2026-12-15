#pragma once
#include <FS.h>

// All calls, including reads of names, belong to the existing radio task.
// Close the engine's file BEFORE release, failure or a new open.
namespace media {
enum class State : uint8_t { Checking, Mounting, Ejecting, Delayed, Safe, Locked, Mounted, NoCard, Error, Empty, Ready, Unsupported };
enum class Nav : uint8_t { Enter, Up, Back, Forward, Root, Library, Update, Rebuild };
struct Details {
  int page, folders, skipped, tracks;
  uint32_t capacity, available;
  bool indexed, problem, more;
};
Details details();
void navigate(Nav nav, int index);
bool directory(int index);
bool fresh(int index);
bool advance(int &index, bool loop, bool shuffle);
void boot(bool v2);
void open(bool remount);
void eject();
void remount();
uint32_t generation();
void browseStep();
bool healthy(bool force = false);
void fail();
void release();
State state();
int count();
bool truncated();
const char *path(int index);
fs::FS &filesystem();
}
