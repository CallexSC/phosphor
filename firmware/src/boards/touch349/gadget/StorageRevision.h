#pragma once
#include <stdint.h>

// Settings, Agenda and diagnostic sampling run on the application loop.
namespace storageRevision {
inline uint32_t &value() { static uint32_t revision; return revision; }
struct Write {
  ~Write() { ++value(); } // Include failed or partial temporary writes.
};
}
