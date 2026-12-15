#include "ProfileStore.h"
#include "Diagnostics.h"
#include <esp_wifi.h>
#include <nvs.h>

#if defined(PHOSPHOR_REQUIRE_PROTECTED_NVS)
#include "ProtectedStore.h"
#else
#include <esp_efuse.h>
#endif
#if !defined(CORE_DEBUG_LEVEL) || CORE_DEBUG_LEVEL != 0
#error "Arduino library debug output can disclose request data. Use the pinned DebugLevel=None."
#endif

namespace profiles {
namespace {
// Preserve the Preferences namespace and wire types, but distinguish
// NOT_FOUND from I/O and type failures on every lookup.
nvs_handle_t handle;
bool erasing;

bool flag(const char *name, bool fallback, bool &value)
{
  uint8_t raw;
  esp_err_t result = nvs_get_u8(handle, name, &raw);
  if (result == ESP_ERR_NVS_NOT_FOUND) { value = fallback; return true; }
  if (result != ESP_OK || raw > 1) return false;
  value = raw;
  return true;
}

bool writeFlag(const char *name, bool value)
{
  return nvs_set_u8(handle, name, value) == ESP_OK && nvs_commit(handle) == ESP_OK;
}

bool eraseKey(const char *name)
{
  esp_err_t result = nvs_erase_key(handle, name);
  return result == ESP_ERR_NVS_NOT_FOUND || (result == ESP_OK && nvs_commit(handle) == ESP_OK);
}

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
  if (erasing) return false;
  Record r;
  size_t size = sizeof(r);
  esp_err_t result = nvs_get_blob(handle, key(slot), &r, &size);
  if (result == ESP_ERR_NVS_NOT_FOUND) return true;
  if (result != ESP_OK || size != sizeof(r) ||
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
  if (erasing || unsigned(slot) >= PROFILE_LIMIT || !valid(entry) || info.priority > 9) return false;
  nvs_stats_t stats{};
#if defined(PHOSPHOR_REQUIRE_PROTECTED_NVS)
  if (nvs_get_stats(protectedStore::label, &stats) != ESP_OK || stats.available_entries < 16) return false;
#else
  if (nvs_get_stats(nullptr, &stats) != ESP_OK) return false;
#endif
  Diag_Event(DiagEvent::Nvs, stats.used_entries, stats.available_entries);
  if (stats.available_entries < 6) return false;
  Record r;
  r.priority = info.priority;
  r.automatic = info.automatic;
  memcpy(r.ssid, entry.ssid, sizeof(r.ssid));
  memcpy(r.password, entry.password, sizeof(r.password));
  return nvs_set_blob(handle, key(slot), &r, sizeof(r)) == ESP_OK && nvs_commit(handle) == ESP_OK;
}

bool remove(int slot) { return !erasing && unsigned(slot) < PROFILE_LIMIT && eraseKey(key(slot)); }
bool opened() { return handle != 0; }
bool enable(bool on) { return !erasing && writeFlag("enabled", on); }
bool clear()
{
  // Keep erase intent durable until all indexed records have gone.
  erasing = true;
  if (!writeFlag("erasing", true)) return false;
  for (int i = 0; i < PROFILE_LIMIT; ++i) {
    if (!eraseKey(key(i))) return false;
  }
  if (!eraseKey("station") || !eraseKey("erasing")) return false;
  erasing = false;
  return true;
}

bool begin(bool &enabled)
{
#if defined(PHOSPHOR_REQUIRE_PROTECTED_NVS)
  wifi_config_t prior{};
  bool clean = esp_wifi_get_config(WIFI_IF_STA, &prior) == ESP_OK &&
               !prior.sta.ssid[0] && !prior.sta.password[0];
  mbedtls_platform_zeroize(&prior, sizeof(prior));
  if (!clean || !protectedStore::open(handle)) return false;
#else
  // Default NVS may have been cleared by Arduino before setup. In that case
  // the purpose survives even though the enrollment verifier is gone.
  esp_efuse_block_t block{};
  if (esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, &block)) return false;
  nvs_handle_t enrollment{};
  esp_err_t found = nvs_open("phos-enroll", NVS_READONLY, &enrollment);
  if (found == ESP_OK) nvs_close(enrollment);
  if (found != ESP_ERR_NVS_NOT_FOUND ||
      nvs_open("phos-net", NVS_READWRITE, &handle) != ESP_OK) return false;
#endif
  if (!flag("erasing", false, erasing)) return false;
  if (erasing) {
    // Finish deletion before consulting unrelated policy. A bad enabled
    // flag still blocks startup, but cannot leave the credentials behind.
    return esp_wifi_restore() == ESP_OK && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
           clear() && flag("enabled", true, enabled);
  }
  if (!flag("enabled", true, enabled)) return false;
#if defined(PHOSPHOR_REQUIRE_PROTECTED_NVS)
  return true; // Clean enrollment only. Never import Wi-Fi driver data.
#else
  Credential entry;
  ProfileInfo info;
  if (!read(0, entry, info)) return false;
  size_t size = sizeof(Credential);
  Credential source;
  esp_err_t result = nvs_get_blob(handle, "station", &source, &size);
  bool old = result == ESP_OK;
  if (old ? size != sizeof(source) || !valid(source) : result != ESP_ERR_NVS_NOT_FOUND) return false;
  wifi_config_t legacy{};
  bool ok = esp_wifi_get_config(WIFI_IF_STA, &legacy) == ESP_OK;
  // An interrupted A3 import must have the same destination on retry.
  // Preserve both records for recovery if they disagree.
  if (old && entry.ssid[0] &&
      (strcmp(entry.ssid, source.ssid) || strcmp(entry.password, source.password))) ok = false;
  if (ok && !entry.ssid[0] && (old || legacy.sta.ssid[0])) {
    if (!old) {
      memcpy(source.ssid, legacy.sta.ssid, 32);
      memcpy(source.password, legacy.sta.password, 63);
      ok = !legacy.sta.password[63];
    }
    ok = ok && save(0, source, {}) && read(0, entry, info) &&
         !strcmp(entry.ssid, source.ssid) && !strcmp(entry.password, source.password);
  }
  if (ok && (old || legacy.sta.ssid[0])) {
    if (old) ok = eraseKey("station");
    if (ok && legacy.sta.ssid[0])
      ok = esp_wifi_restore() == ESP_OK && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK;
  }
  mbedtls_platform_zeroize(&legacy, sizeof(legacy));
  return ok;
#endif
}
}
