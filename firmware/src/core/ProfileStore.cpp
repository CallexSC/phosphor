#include "ProfileStore.h"
#include "Diagnostics.h"
#include <Preferences.h>
#include <esp_wifi.h>
#include <nvs.h>

namespace profiles {
namespace {
Preferences prefs;
struct Record {
  uint8_t version = 1, priority = 5, automatic = 1;
  char ssid[33]{};
  char password[64]{};
  ~Record() { mbedtls_platform_zeroize(this, sizeof(*this)); }
};
static_assert(sizeof(Record) == 100);

const char *key(int slot)
{
  static char name[] = "p0";
  name[1] = "0123456789abcdef"[slot];
  return name;
}

bool valid(const Credential &c)
{
  return c.ssid[0] && !c.ssid[32] && !c.password[63] &&
         (!c.password[0] || strlen(c.password) >= 8);
}
}

bool read(int slot, Credential &entry, ProfileInfo &info)
{
  if (unsigned(slot) >= PROFILE_LIMIT) return false;
  entry.clear();
  info = {};
  if (!prefs.isKey(key(slot))) return true;
  Record r;
  if (prefs.getBytes(key(slot), &r, sizeof(r)) != sizeof(r) ||
      r.version != 1 || r.priority > 9 || r.automatic > 1) return false;
  memcpy(entry.ssid, r.ssid, sizeof(r.ssid));
  memcpy(entry.password, r.password, sizeof(r.password));
  if (!valid(entry)) return false;
  memcpy(info.ssid, r.ssid, sizeof(r.ssid));
  info.priority = r.priority;
  info.automatic = r.automatic;
  return true;
}

bool save(int slot, const Credential &entry, const ProfileInfo &info)
{
  if (unsigned(slot) >= PROFILE_LIMIT || !valid(entry) || info.priority > 9) return false;
  nvs_stats_t stats{};
  if (nvs_get_stats(nullptr, &stats) != ESP_OK) return false;
  Diag_Event(DiagEvent::Nvs, stats.used_entries, stats.available_entries);
  if (stats.available_entries < 6) return false;
  Record r;
  r.priority = info.priority;
  r.automatic = info.automatic;
  memcpy(r.ssid, entry.ssid, sizeof(r.ssid));
  memcpy(r.password, entry.password, sizeof(r.password));
  return prefs.putBytes(key(slot), &r, sizeof(r)) == sizeof(r);
}

bool remove(int slot) { return unsigned(slot) < PROFILE_LIMIT && prefs.remove(key(slot)); }
bool enable(bool on) { return prefs.putBool("enabled", on) == 1; }
bool clear()
{
  // Keep erase intent durable until all indexed records have gone.
  if (!prefs.putBool("erasing", true)) return false;
  for (int i = 0; i < PROFILE_LIMIT; ++i) {
    if (prefs.isKey(key(i)) && !prefs.remove(key(i))) return false;
  }
  if (prefs.isKey("station") && !prefs.remove("station")) return false;
  return prefs.remove("erasing");
}

bool begin(bool &enabled)
{
  if (!prefs.begin("phos-net", false)) return false;
  if (prefs.getBool("erasing", false) && !clear()) return false;
  enabled = prefs.getBool("enabled", true);
  Credential entry;
  wifi_config_t legacy{};
  bool ok = esp_wifi_get_config(WIFI_IF_STA, &legacy) == ESP_OK;
  bool old = prefs.isKey("station");
  // A4 slot zero wins on a retry after power loss. Never remove the
  // source until the destination is durable and validates.
  if (ok && !prefs.isKey(key(0)) && (old || legacy.sta.ssid[0])) {
    if (old) ok = prefs.getBytes("station", &entry, sizeof(entry)) == sizeof(entry);
    else {
      memcpy(entry.ssid, legacy.sta.ssid, 32);
      memcpy(entry.password, legacy.sta.password, 63);
      ok = !legacy.sta.password[63];
    }
    ok = ok && save(0, entry, {});
  }
  ProfileInfo info;
  if (ok && (old || legacy.sta.ssid[0])) {
    ok = read(0, entry, info) && entry.ssid[0];
    if (ok && old) ok = prefs.remove("station");
    if (ok && legacy.sta.ssid[0])
      ok = esp_wifi_restore() == ESP_OK && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK;
  }
  mbedtls_platform_zeroize(&legacy, sizeof(legacy));
  return ok;
}
}
