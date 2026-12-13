#pragma once
#include <FS.h>

// All calls, including reads of names, belong to the existing radio task.
// Close the engine's file BEFORE release, failure or a new open.
namespace media {
enum class State : uint8_t { Checking, Mounted, NoCard, Error, Empty, Ready, Unsupported };
void boot(bool v2);
void open(bool remount);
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
