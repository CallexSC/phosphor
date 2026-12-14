// Harness for check_native.py. No device, serial or flash access.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
using std::min;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "failed at line %d\n", __LINE__); exit(1); } } while (0)
#define portENTER_CRITICAL(...)
#define portEXIT_CRITICAL(...)
#define Diag_Event(...)
#define Diag_Memory(...)
using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
uint32_t clockMs;
uint32_t millis() { return clockMs; }
void mbedtls_platform_zeroize(void *p, size_t n) { memset(p, 0, n); }
struct Audio { int stops = 0; void stopSong() { ++stops; } } engine, *audio = &engine;
namespace player { bool yielded; void yieldToRadio(Audio &) { yielded = true; } }
std::atomic<bool> want_on;
bool cmd_pending;
int want_station, last_ok_ms;
char url_cur[2], want_url[2];
enum class RadioState;
RadioState rstate;
void connect(int) { CHECK(player::yielded); }

using nvs_handle_t = int;
using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_ERR_NVS_NOT_FOUND = 1, NVS_READWRITE = 2;
struct nvs_stats_t { int available_entries = 30; };
std::map<std::string, std::vector<uint8_t>> db;
bool writeFailure, readFailure, eraseFailure;
int nvs_get_stats(void *, nvs_stats_t *) { return 0; }
int nvs_open(const char *, int, int *) { return 0; }
int nvs_commit(int) { return 0; }
int nvs_erase_key(int, const char *k) {
  if (eraseFailure) return -1;
  return db.erase(k) ? 0 : ESP_ERR_NVS_NOT_FOUND;
}
int nvs_get_blob(int, const char *k, void *p, size_t *n) {
  if (readFailure) return -1;
  if (!db.count(k)) return ESP_ERR_NVS_NOT_FOUND;
  if (*n < db[k].size()) return -1;
  *n = db[k].size();
  memcpy(p, db[k].data(), *n);
  return 0;
}
int nvs_set_blob(int, const char *k, const void *p, size_t n) {
  if (writeFailure) return -1;
  auto bytes = static_cast<const uint8_t *>(p);
  db[k].assign(bytes, bytes + n);
  return 0;
}
int nvs_get_u8(int h, const char *k, uint8_t *p) {
  size_t n = 1;
  return nvs_get_blob(h, k, p, &n);
}
int nvs_set_u8(int h, const char *k, uint8_t v) { return nvs_set_blob(h, k, &v, 1); }

constexpr int WIFI_IF_STA = 0, WIFI_STA = 1, WIFI_OFF = 0, WIFI_STORAGE_RAM = 1,
              WIFI_AUTH_WPA2_PSK = 3, WIFI_AUTH_OPEN = 0, WPA3_SAE_PWE_BOTH = 1, WL_CONNECTED = 1;
struct wifi_config_t {
  struct {
    uint8_t ssid[32], password[64];
    struct { int authmode; } threshold;
    struct { bool capable; } pmf_cfg;
    int sae_pwe_h2e;
  } sta;
};
struct wifi_ap_record_t { uint8_t ssid[33]; int authmode; int8_t rssi; } seen;
struct wifi_scan_config_t { struct { struct { int min, max; } active; } scan_time; };
struct {
  bool online;
  int status() { return online; }
  int localIP() { return online; }
  void setHostname(const char *) {}
  void persistent(bool p) { CHECK(!p); }
  void setAutoReconnect(bool) {}
  bool mode(int) { return true; }
} WiFi;
int esp_wifi_get_config(int, wifi_config_t *) { return 0; }
int esp_wifi_set_config(int, wifi_config_t *) { return 0; }
int esp_wifi_restore() { return 0; }
int esp_wifi_set_storage(int) { return 0; }
int esp_wifi_disconnect() { WiFi.online = false; return 0; }
int esp_wifi_connect() { return 0; }
int esp_wifi_scan_stop() { return 0; }
int esp_wifi_clear_ap_list() { return 0; }
int esp_wifi_scan_start(wifi_scan_config_t *, bool) { return 0; }
int esp_wifi_scan_get_ap_num(uint16_t *n) { *n = 1; return 0; }
int esp_wifi_scan_get_ap_record(wifi_ap_record_t *ap) { *ap = seen; return 0; }
int esp_wifi_sta_get_ap_info(wifi_ap_record_t *ap) { *ap = seen; return 0; }
bool Net_SetupActive() { return false; }
void Portal_Cancel() {}

// PRODUCTION

int main() {
  for (auto state : {RadioState::Off, RadioState::Failed, RadioState::Playing, RadioState::Connecting}) {
    rstate = state;
    cmd_pending = true;
    engine.stops = 0;
    dispatch();
    CHECK(engine.stops == (state == RadioState::Playing || state == RadioState::Connecting));
    CHECK(rstate == RadioState::Off);
  }
  cmd_pending = want_on = true;
  dispatch();
  CHECK(player::yielded);

  Credential c;
  c.ssid[0] = 'A';
  db["station"].resize(sizeof(c));
  memcpy(db["station"].data(), &c, sizeof(c));
  writeFailure = true;
  CHECK(!Station_Begin("") && db.count("station"));
  writeFailure = false;
  CHECK(Station_Begin("") && !db.count("station"));
  auto before = db["p0"];
  CHECK(before.size() == 100);
  auto tick = [] { Station_Tick(false); };
  tick();
  CHECK(job == Job::AutoScan && Net_Status().result != NetResult::Scanning);
  CHECK(Net_Submit(NetAction::Scan));
  tick();
  seen.ssid[0] = 'B';
  Station_ScanDone();
  tick();
  CHECK(Net_Nearby(0).ssid[0] == 'B');
  tick();
  seen.ssid[0] = 'A';
  Station_ScanDone();
  tick();
  CHECK(job == Job::AutoJoin && Net_Nearby(0).ssid[0] == 'B');
  WiFi.online = true;
  Station_GotIp();
  tick();
  CHECK(Net_Status().active == 0);
  c.ssid[0] = 'C';
  CHECK(Net_Submit(NetAction::Save, 0, &c));
  tick();
  clockMs += 20001;
  tick();
  CHECK(Net_Status().result == NetResult::Failed && db["p0"] == before);
  CHECK(job == Job::AutoJoin && target == 0);
  CHECK(Net_Submit(NetAction::Save, 0, &c));
  tick();
  seen.ssid[0] = 'C';
  WiFi.online = writeFailure = true;
  Station_GotIp();
  tick();
  CHECK(Net_Status().result == NetResult::Storage && db["p0"] == before);
  writeFailure = false;
  readFailure = true;
  ProfileInfo info;
  CHECK(!profiles::read(1, c, info));
  readFailure = false;
  eraseFailure = true;
  CHECK(!profiles::clear() && db.count("erasing") && !profiles::read(0, c, info));
  eraseFailure = false;
  bool enabled;
  CHECK(profiles::begin(enabled) && db.empty());
}
