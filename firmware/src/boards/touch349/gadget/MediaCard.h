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
  bool indexed, problem, more, nested, back;
};
inline bool available(Nav nav, const Details &d)
{
  switch (nav) {
    case Nav::Back: return d.back;
    case Nav::Forward: return d.more;
    case Nav::Up: return d.indexed || d.nested;
    case Nav::Root: return d.indexed || d.nested || d.page > 0 || d.problem;
    case Nav::Library: return !d.indexed || d.page > 0;
    case Nav::Update: case Nav::Rebuild: return true;
    default: return false;
  }
}
// Scoped access on the radio worker only. Deck selected by default.
enum class TreeResult : uint8_t { Idle, Reading, Empty, LimitReached, Missing, Ready };
TreeResult beginTree();
TreeResult treeResult();
const char *firstTrack();
void discardTree();
void commitTree();
bool openBrowser();
bool hasBrowser();
bool browserPending();
void swapBrowser();
void closeBrowser();
void chooseBrowserPage();
const char *folder();
Details details();
bool canNavigate(Nav nav, int index);
void navigate(Nav nav, int index);
bool directory(int index);
bool fresh(int index);
bool advance(int &index, bool loop, bool shuffle);
void boot(bool v2);
bool captureSpace();
void open(bool remount);
void eject();
void remount();
uint32_t generation();
void browseStep(int &index, bool streaming = false);
bool healthy(bool force = false);
void fail();
void release();
State state();
int count();
bool truncated();
const char *path(int index);
fs::FS &filesystem();
}
