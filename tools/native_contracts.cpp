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
namespace player {
bool yielded;
void yieldToRadio(Audio &) { yielded = true; }
void serviceStorage(Audio &) {}
bool pump(Audio &) { return false; }
}
std::atomic<bool> want_on;
bool cmd_pending, shutdownAudio;
std::atomic<uint32_t> playIntent;
uint32_t ramp_ms;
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
constexpr int NVS_READONLY = 0, ESP_ERR_NVS_NOT_INITIALIZED = 3;
int nvs_open(const char *ns, int mode, int *out) {
  if (mode == NVS_READONLY && (!strcmp(ns, "phos-net") || !db.count("check"))) return ESP_ERR_NVS_NOT_FOUND;
  *out = 1;
  return 0;
}
void nvs_close(int) {}
#define PHOSPHOR_HMAC_ID 0
using esp_efuse_block_t = int;
using hmac_key_id_t = int;
constexpr int EFUSE_BLK_KEY0 = 0, ESP_EFUSE_KEY_PURPOSE_HMAC_UP = 8;
constexpr int ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_NVS = 2;
struct nvs_sec_cfg_t { uint8_t eky[32], tky[32]; };
struct Part { int address = 0xff0000, size = 65536; bool encrypted = false; } part;
bool absent, unlocked, mounted, initFail, missingKey, protectedPurpose;
bool esp_efuse_find_purpose(int, int *) { return protectedPurpose; }
Part *esp_partition_find_first(int, int, const char *) { return absent ? nullptr : &part; }
bool esp_efuse_key_block_unused(int) { return missingKey; }
int esp_efuse_get_key_purpose(int) { return 8; }
bool esp_efuse_get_key_dis_read(int) { return !unlocked; }
bool esp_efuse_get_key_dis_write(int) { return !unlocked; }
bool esp_efuse_get_keypurpose_dis_write(int) { return !unlocked; }
int esp_hmac_calculate(int, const char *s, size_t n, uint8_t *out) { memset(out, s[n-1], 32); return 0; }
int available = 120;
int nvs_get_stats(const char *p, nvs_stats_t *s) {
  CHECK(!strcmp(p, "secure_nvs"));
  s->available_entries = available;
  return mounted ? 0 : ESP_ERR_NVS_NOT_INITIALIZED;
}
int nvs_get_stats(std::nullptr_t, nvs_stats_t *) { return 0; }
int failMode=-1, deinitializations;
bool failDeinit;
int nvs_flash_secure_init_partition(const char *, nvs_sec_cfg_t *) {
  if(initFail)return -1;
  mounted=true;return 0;
}
int nvs_flash_deinit_partition(const char *p) {
  CHECK(mounted && !strcmp(p,"secure_nvs"));
  ++deinitializations;
  if(failDeinit)return -1;
  mounted=false;return 0;
}
int nvs_open_from_partition(const char *p, const char *ns, int mode, int *out) {
  CHECK(!strcmp(p, "secure_nvs") && !strcmp(ns, "phos-net"));
  *out = 2;
  if(mode==failMode)return -1;
  return 0;
}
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

#include <io.h>
#define fsync _commit
#define fileno _fileno
bool failRename;
extern "C" __declspec(dllimport) int __stdcall MoveFileExA(const char *, const char *, unsigned long);
int replaceFile(const char *from, const char *to) {
  if (failRename) return -1;
  return MoveFileExA(from, to, 1) ? 0 : -1;
}
uint32_t esp_crc32_le(uint32_t crc, const uint8_t *p, size_t n) {
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    for (int i = 0; i < 8; ++i) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
  }
  return ~crc;
}
#define strncasecmp _strnicmp
constexpr int MSG_DONTWAIT = 0;
bool acknowledged;
int send(int, const char *data, size_t n, int) {
  acknowledged = !strncmp(data, "HTTP/1.1 204 ", 13);
  return int(n);
}
namespace migrationTest {
struct String : std::string {
  using std::string::string;
  bool concat(const char *p, size_t n) { append(p, n); return true; }
};
const char *PATH = "settings.txt";
bool fs_ok, mountOk, done, markerFailure;
struct Preferences {
  bool begin(const char *, bool) { return true; }
  bool getBool(const char *, bool) { return done; }
  int putBool(const char *, bool value) {
    if (markerFailure) return 0;
    done = value;
    return 1;
  }
};
using Values = String;
Values cur;
struct { void println(const char *) {} } Serial;
void defaults(Values &v) { v.clear(); }
void publish() {}
bool mountSettings() { return mountOk; }
String rescueOldSettings() { return "legacy"; }
bool parse(const String &body, Values &v, String &) { v = body; return !v.empty(); }
}
void closeSocket(int &fd) { fd = -1; }
void esp_fill_random(char *p, size_t n) {
  static unsigned counter;
  for (size_t i = 0; i < n; ++i) p[i] = char(++counter);
  ++counter;
}
// Windows CRT has no POSIX rule parser. Supply known 2027 Berlin UTC
// transitions to exercise production inverse conversion and storage.
#include <ctime>
static int fixedMinutes = -1;
static tm *gmtime_r(const time_t *utc, tm *t) { return gmtime_s(t,utc) ? nullptr : t; }
static tm *localtime_r(const time_t *utc, tm *t) {
  time_t local = *utc + (fixedMinutes >= 0 ? fixedMinutes*60 :
      *utc >= 1806195600 && *utc < 1824944400 ? 7200 : 3600);
  return gmtime_r(&local,t);
}
// PRODUCTION

int main() {
  int secure = 0;
  for (bool *fault : {&absent, &missingKey, &unlocked, &mounted, &initFail}) {
    db["schema"] = {1};
    db["check"].assign(32, 'k');
    *fault = true;
    CHECK(!protectedStore::open(secure) && !secure);
    *fault = false;
  }
  db["check"][0] ^= 1;
  CHECK(!protectedStore::open(secure));
  db["check"][0] ^= 1;
  db["schema"] = {2};
  CHECK(!protectedStore::open(secure) && !mounted && !secure && deinitializations==1);
  db["schema"] = {1};
  for(int mode:{NVS_READONLY,NVS_READWRITE}){
    failMode=mode;
    CHECK(!protectedStore::open(secure) && !mounted && !secure);
  }
  CHECK(deinitializations==3);
  failMode=-1;
  CHECK(protectedStore::open(secure) && secure == 2);
  mounted=false; // fresh boot
  bool devEnabled;
#ifdef PHOSPHOR_REQUIRE_PROTECTED_NVS
  db.erase("schema");
  auto untouched=db;
  failDeinit=true;
  CHECK(!Station_Begin("") && mounted && !Net_Status().enabled && !profiles::opened());
  CHECK(!Station_Reset() && db==untouched && deinitializations==4);
  CHECK(!protectedStore::open(secure) && deinitializations==4);
  mounted=failDeinit=false; // simulate reboot
  db["schema"]={1};
  db.erase("check");
  CHECK(!profiles::begin(devEnabled));
  db["check"].assign(32, 'k');
  CHECK(profiles::begin(devEnabled));
  mounted = true;
  Credential fixture;
  strcpy(fixture.ssid, "fixture");
  available = 5;
  CHECK(!profiles::save(0, fixture, {}));
  available = 120;
  for (int i=0; i<16; ++i) CHECK(profiles::save(i, fixture, {}));
  writeFailure = true;
  CHECK(!profiles::save(1, fixture, {}) && !profiles::clear());
  writeFailure = false;
  eraseFailure = true;
  CHECK(!profiles::clear() && db.count("erasing"));
  eraseFailure = mounted = false;
  CHECK(profiles::begin(devEnabled) && db.size()==2 && db.count("schema") && db.count("check"));
  return 0;
#endif
  CHECK(!profiles::begin(devEnabled));
  db.clear();
  protectedPurpose = true;
  CHECK(!Station_Begin("") && !Net_Status().enabled && !Station_Reset());
  protectedPurpose = false;
  {
    using namespace migrationTest;
    begin();
    CHECK(!done);
    mountOk = failRename = true;
    begin();
    CHECK(!done && cur == "legacy");
    failRename = false;
    markerFailure = true;
    begin();
    CHECK(!done && matches(PATH, "legacy"));
    CHECK(replaceSettings("updated"));
    markerFailure = false;
    begin();
    CHECK(done && cur == "updated" && matches(PATH, "updated"));
  }
  using namespace agenda;
  CHECK(instant("2027-03-28T02:05") < 0 && instant("2027-10-31T02:15") < 0);
  CHECK(instant("2027-03-28T03:00") - instant("2027-03-28T01:59") == 60);
  CHECK(instant("2027-10-31T03:00") - instant("2027-10-31T01:59") == 7260);
  CHECK(instant("2028-02-29T00:00") > 0 && instant("2027-02-29T00:00") < 0);
  auto fold = civil::resolve(2027,10,31,2,15);
  CHECK(fold.count == 2 && fold.utc[1]-fold.utc[0]==3600);
  CHECK(civil::resolve(2027,3,28,2,15).count==0);
  CHECK(civil::resolve(2027,2,29,12,0).count==0);
  fixedMinutes = 330;
  CHECK(instant("2027-01-01T00:00")==rtcCalendar::seconds(2026,12,31,18,30,0));
  Store changed{};
  Item gap{"2027-03-28T02:05","Example"};
  CHECK(changed.open() && changed.change(0,&gap));
  fixedMinutes = -1;
  CHECK(changed.open() && !changed.needsConsent && !changed.change(0,&gap));
  bool conflict;
  CHECK(firstVisible(changed.current,2000000000,&conflict)==0 && conflict);
  CHECK(!std::remove(Store::path(0)) && !std::remove(Store::path(1)));
  Store store{};
  Item first{"2027-01-02T00:00", "A"}, second{"2027-01-01T00:00", "B"};
  CHECK(store.open() && store.change(0, &first));
  CHECK(store.open() && !store.needsConsent && store.change(1, &second));
  CHECK(store.current.rows[0].title[0] == 'B');
  int64_t start = instant(second.when);
  CHECK(firstVisible(store.current, -1) == 0);
  CHECK(firstVisible(store.current, start+59) == 0);
  CHECK(firstVisible(store.current, start+60) == 1);
  CHECK(firstVisible(store.current, instant(first.when)+60) == 2);
  failRename = true;
  CHECK(!store.change(0, nullptr));
  failRename = false;
  Store reopened{};
  CHECK(reopened.open() && reopened.current.count == 2);
  CHECK(reopened.change(0, &first) && reopened.change(1, nullptr));
  CHECK(!std::remove(Store::path(reopened.active)));
  Store lost{};
  CHECK(lost.open() && lost.needsConsent && lost.current.count == 2);
  CHECK(!lost.change(0, nullptr));
  lost.needsConsent = false;
  CHECK(lost.change(1, nullptr));
  CHECK(reopened.open() && !reopened.needsConsent && reopened.current.count == 1);
  for (int i = 1; i < 16; ++i) CHECK(reopened.change(i, &first));
  CHECK(!reopened.change(16, &first));
  FILE *bad = fopen(Store::path(reopened.active), "wb");
  CHECK(bad && !fclose(bad));
  Store recovered{};
  CHECK(recovered.open() && recovered.recovered && recovered.needsConsent && recovered.current.count == 15);
  for (size_t size : {4u, 1024u}) {
    auto future = std::vector<uint8_t>(size, 0);
    future[0] = 2;
    FILE *f = fopen(Store::path(reopened.active), "wb");
    CHECK(f && fwrite(future.data(), 1, size, f) == size && !fclose(f));
    CHECK(!recovered.open() && !recovered.change(0, nullptr));
  }
  CHECK(!std::remove(Store::path(0)) && !std::remove(Store::path(1)));
  Session web{};
  CHECK(web.store.open());
  web.listener = 1;
  web.rotate();
  strcpy_s(web.host, "127.0.0.1:8081");
  auto post = [&](std::string code, std::string command, bool origin = true) {
    web.drop();
    std::string data = code + "\n" + command;
    std::string wire = "POST /agenda HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n";
    if (origin) wire += "Origin: http://127.0.0.1:8081\r\n";
    wire += "Content-Length: " + std::to_string(data.size()) + "\r\n\r\n" + data;
    strcpy_s(web.request, wire.c_str());
    web.used = wire.size();
    web.parse(strstr(web.request, "\r\n\r\n"));
    return web.length != 0;
  };
  std::string initial = web.token;
  CHECK(!post(initial, "L", false));
  CHECK(!post(initial, "D0"));
  CHECK(post(initial, "L") && web.paired);
  CHECK(!post(initial, "L"));
  CHECK(post(web.token, "A\n2027-01-03T08:30\nZ") && web.store.current.count == 1);
  CHECK(post(web.token, "E0\n2027-10-31T02:15\nY") && web.store.current.rows[0].title[0] == 'Z');
  CHECK(post(web.token, "E0\n2027-10-31T03:15\nY") && web.store.current.rows[0].title[0] == 'Y');
  CHECK(post(web.token, "D0") && !web.store.current.count);
  for (int i = 0; i < 3; ++i) CHECK(!post(initial, "L"));
  CHECK(web.listener < 0 && !web.paired);
  web.listener = 1;
  web.rotate();
  CHECK(post(web.token, "L"));
  CHECK(!post(web.token, "X") && acknowledged && web.listener < 0 && !web.paired && !web.token[0]);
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
  rstate = RadioState::Playing;
  ++playIntent;
  int beforeTake = engine.stops;
  CHECK(!Radio_TakeLocal(0) && engine.stops == beforeTake && want_on);
  CHECK(Radio_TakeLocal(1) && engine.stops == beforeTake+1 && !want_on && rstate == RadioState::Off);
  for (int h = 0; h < 24; ++h) {
    CHECK(displayTime::hour(h, true) == h && !*displayTime::suffix(h, true));
    CHECK(displayTime::hour(h, false) == (h+11)%12+1);
    CHECK(!strcmp(displayTime::suffix(h, false), h < 12 ? " AM" : " PM"));
  }

  Credential c;
  c.ssid[0] = 'A';
  db["station"].resize(sizeof(c));
  memcpy(db["station"].data(), &c, sizeof(c));
  writeFailure = true;
  CHECK(!Station_Begin("") && db.count("station"));
  CHECK(!Net_Submit(NetAction::Scan) && !Net_Submit(NetAction::Save, 0, &c));
  CHECK(pending.action == NetAction::None && !pending.entry.ssid[0]);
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
  db["enabled"] = {2};
  CHECK(!profiles::begin(enabled) && db.size() == 1 && db.count("enabled"));
  db.erase("enabled");
  CHECK(profiles::begin(enabled) && db.empty());
}
