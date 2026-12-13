#pragma once
#include "Station.h"

// Development backend only. A single indexed blob is the commit unit.
namespace profiles {
bool begin(bool &enabled);
bool read(int slot, Credential &entry, ProfileInfo &info);
bool save(int slot, const Credential &entry, const ProfileInfo &info);
bool remove(int slot);
bool clear();
bool enable(bool on);
}
