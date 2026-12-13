#pragma once
#include <Arduino.h>
#include <mbedtls/platform_util.h>

struct Credential {
  char ssid[33] = {};
  char password[64] = {};
  void clear() { mbedtls_platform_zeroize(this, sizeof(*this)); }
  ~Credential() { clear(); }
};

constexpr int PROFILE_LIMIT = 16;
constexpr int SCAN_LIMIT = 24;
struct ProfileInfo {
  char ssid[33]{};
  uint8_t priority = 5;
  bool automatic = true, visible = false;
};
struct Nearby {
  char ssid[33]{};
  int8_t rssi = 0;
  bool secure = false;
};
enum class NetAction : uint8_t {
  None, Scan, Save, Select, Policy, Remove, Disconnect, Disable, Enable, Erase, Cancel
};
enum class NetResult : uint8_t {
  Idle, Scanning, Joining, Saved, Connected, Failed, Full, Storage, Invalid, Busy, ScanFailed, Scanned, Removed
};
struct NetworkStatus {
  NetResult result = NetResult::Idle;
  int active = -1, count = 0, found = 0;
  bool enabled = false, paused = false;
  uint32_t revision = 0;
};

// One pending command, copied and wiped by the network worker.
// Only non-secret state is published back to the touchscreen.
bool Net_Submit(NetAction action, int slot = -1, const Credential *entry = nullptr,
                uint8_t priority = 5, bool automatic = true);
NetworkStatus Net_Status();
ProfileInfo Net_Profile(int index);
Nearby Net_Nearby(int index);

// Network worker only
bool Station_Begin(const char *hostname);
bool Station_Reset();
void Station_Tick(bool usbBusy);
void Station_Interrupt();
void Station_Restore();
bool Station_Try(const Credential &entry);
int Station_Result();
bool Station_Scan();
int Station_ScanResult();
void Station_ScanDone();
void Station_GotIp();
