#ifdef BOARD_TOUCH349

#include "Settings.h"
#include <LittleFS.h>
#include <atomic>
#include <Preferences.h>
#include <esp_littlefs.h>
#include <esp_partition.h>
#include <errno.h>
#include <unistd.h>
#include "Stations.h"
#include "../../../core/net.h"

namespace settings {

static const char *PATH = "/fs/settings.txt";

struct Values {
  String city = "Istanbul";
  float lat = 41.01f, lon = 28.98f;
  bool tr = false;
  bool h24 = true;
  bool fahr = false;
  int focus = 25, short_b = 5, long_b = 15;
  int night = 0;  // night dim window, index into NIGHTS (0 = off)
  String hide;    // comma list of hidden page keys
  RadioGroup groups[MAX_GROUPS];
  int n_groups = 0;
  RadioStation stations[MAX_STATIONS];
  int n_stations = 0;
};

static Values cur;
static bool fs_ok = false;
static std::atomic<uint32_t> ver{1};
static portMUX_TYPE zoneLock = portMUX_INITIALIZER_UNLOCKED;
static int pending_off = 0x7fffffff;
static int applied_off = 0x7fffffff;

static void defaults(Values &v)
{
  v = Values();
  v.n_groups = DEFAULT_GROUP_COUNT;
  for (int i = 0; i < v.n_groups; i++) v.groups[i] = { DEFAULT_GROUPS[i].key, DEFAULT_GROUPS[i].name };
  v.n_stations = min(DEFAULT_STATION_COUNT, MAX_STATIONS);
  for (int i = 0; i < v.n_stations; i++)
    v.stations[i] = { DEFAULT_STATIONS[i].genre, DEFAULT_STATIONS[i].name, DEFAULT_STATIONS[i].url };
}

static String clean(String s, int max_len)
{
  s.replace("\r", "");
  s.replace("\n", " ");
  s.replace("|", "/");
  s.trim();
  if ((int)s.length() > max_len) s = s.substring(0, max_len);
  return s;
}

static String serialize(const Values &v)
{
  String out;
  out.reserve(256 + v.n_stations * 96);
  out += "city=" + v.city + "\n";
  out += "lat=" + String(v.lat, 4) + "\n";
  out += "lon=" + String(v.lon, 4) + "\n";
  out += String("lang=") + (v.tr ? "tr" : "en") + "\n";
  out += String("h24=") + (v.h24 ? "1" : "0") + "\n";
  out += String("unit=") + (v.fahr ? "f" : "c") + "\n";
  out += "night=" + String(v.night) + "\n";
  out += "hide=" + v.hide + "\n";
  out += "focus=" + String(v.focus) + "\n";
  out += "short=" + String(v.short_b) + "\n";
  out += "long=" + String(v.long_b) + "\n";
  for (int i = 0; i < v.n_groups; i++) out += "group=" + v.groups[i].key + "|" + v.groups[i].name + "\n";
  for (int i = 0; i < v.n_stations; i++)
    out += "station=" + String(v.stations[i].group) + "|" + v.stations[i].name + "|" + v.stations[i].url + "\n";
  return out;
}

// Parses the file format into v. Unknown keys are skipped; groups and stations replace the lists when present.
static bool parse(const String &body, Values &v, String &err)
{
  bool any_group = false, any_station = false;
  int start = 0;
  while (start < (int)body.length()) {
    int end = body.indexOf('\n', start);
    if (end < 0) end = body.length();
    String line = body.substring(start, end);
    start = end + 1;
    line.replace("\r", "");
    int eq = line.indexOf('=');
    if (eq <= 0) continue;
    String k = line.substring(0, eq), val = line.substring(eq + 1);
    k.trim();
    if (k == "city") v.city = clean(val, 48);
    else if (k == "lat") v.lat = val.toFloat();
    else if (k == "lon") v.lon = val.toFloat();
    else if (k == "lang") v.tr = val.startsWith("tr");
    else if (k == "h24") v.h24 = val.toInt() != 0;
    else if (k == "unit") v.fahr = val.startsWith("f");
    else if (k == "night") v.night = constrain(val.toInt(), 0, NIGHT_MODES - 1);
    else if (k == "hide") {
      val.trim();
      val.toLowerCase();
      v.hide = clean(val, 120);
    }
    else if (k == "focus") v.focus = val.toInt();
    else if (k == "short") v.short_b = val.toInt();
    else if (k == "long") v.long_b = val.toInt();
    else if (k == "group") {
      if (!any_group) v.n_groups = 0, any_group = true;
      if (v.n_groups >= MAX_GROUPS) { err = "at most 7 radio groups"; return false; }
      int bar = val.indexOf('|');
      String key = clean(bar < 0 ? val : val.substring(0, bar), 6), name = clean(bar < 0 ? val : val.substring(bar + 1), 16);
      if (!key.length()) { err = "a radio group has no label"; return false; }
      v.groups[v.n_groups++] = { key, name.length() ? name : key };
    } else if (k == "station") {
      if (!any_station) v.n_stations = 0, any_station = true;
      if (v.n_stations >= MAX_STATIONS) { err = "at most 60 stations"; return false; }
      int b1 = val.indexOf('|'), b2 = b1 < 0 ? -1 : val.indexOf('|', b1 + 1);
      if (b2 < 0) { err = "station line needs group|name|url"; return false; }
      int g = val.substring(0, b1).toInt();
      String name = clean(val.substring(b1 + 1, b2), 16), url = clean(val.substring(b2 + 1), 240);
      if (!url.startsWith("http://") && !url.startsWith("https://")) { err = "station URL must start with http"; return false; }
      v.stations[v.n_stations++] = { (uint8_t)max(g, 0), name.length() ? name : String("STATION"), url };
    }
  }
  if (v.lat < -90 || v.lat > 90 || v.lon < -180 || v.lon > 180) { err = "latitude/longitude out of range"; return false; }
  v.focus = constrain(v.focus, 1, 180);
  v.short_b = constrain(v.short_b, 1, 60);
  v.long_b = constrain(v.long_b, 1, 120);
  if (v.n_groups < 1) { err = "need at least one radio group"; return false; }
  if (v.n_stations < 1) { err = "need at least one station"; return false; }
  for (int i = 0; i < v.n_stations; i++)
    if (v.stations[i].group >= v.n_groups) { err = "station '" + v.stations[i].name + "' points at a missing group"; return false; }
  return true;
}

enum class FileResult { Missing, Error, Ok };

static FileResult readSettings(const char *path, String &body)
{
  FILE *f = fopen(path, "rb");
  if (!f) return errno == ENOENT ? FileResult::Missing : FileResult::Error;
  char buf[256];
  size_t n;
  bool ok = true;
  while ((n = fread(buf, 1, sizeof(buf), f)) != 0) {
    if (body.length()+n > 32768 || memchr(buf, 0, n) || !body.concat(buf, n)) {
      ok = false;
      break;
    }
  }
  ok = ok && !ferror(f) && body.length();
  return fclose(f) == 0 && ok ? FileResult::Ok : FileResult::Error;
}

static bool matches(const char *path, const String &expected)
{
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  char buf[256];
  size_t pos = 0, n;
  bool ok = true;
  while ((n = fread(buf, 1, sizeof(buf), f)) != 0) {
    if (pos+n > expected.length() || memcmp(buf, expected.c_str()+pos, n)) {
      ok = false;
      break;
    }
    pos += n;
  }
  ok = ok && !ferror(f) && pos == expected.length();
  return fclose(f) == 0 && ok;
}

static bool replaceSettings(const String &body)
{
  constexpr const char *tmp = "/fs/settings.tmp";
  if (!body.length() || body.length() > 32768) return false;
  FILE *f = fopen(tmp, "wb");
  if (!f) return false;
  bool ok = fwrite(body.c_str(), 1, body.length(), f) == body.length() && !fflush(f) && !fsync(fileno(f));
  return fclose(f) == 0 && ok && matches(tmp, body) && rename(tmp, PATH) == 0;
}

static bool migrateSettings(const String &body)
{
  return replaceSettings(body) && matches(PATH, body);
}

static bool save(const Values &v)
{
  return fs_ok && replaceSettings(serialize(v));
}

// v1.1 moved "ffat" (partitions.csv). The first boot on the new table reads settings.txt from where the old 9.9 MB
// LittleFS was (0x610000), read-only, before anything writes there; the installer leaves most of that flash as it was.
// Done once (NVS flag); a file the old table never had, or one the installer overwrote, just leaves the defaults.
static String rescueOldSettings()
{
  static const uint32_t OLD_ADDR = 0x610000, OLD_SIZE = 0x9E0000;
  const esp_partition_t *now = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "ffat");
  if (!now || now->address == OLD_ADDR) return "";  // still the old table: nothing moved yet

  esp_partition_t old = {};
  old.flash_chip = now->flash_chip;
  old.type = ESP_PARTITION_TYPE_DATA;
  old.subtype = ESP_PARTITION_SUBTYPE_DATA_FAT;
  old.address = OLD_ADDR;
  old.size = OLD_SIZE;
  old.erase_size = now->erase_size;
  strcpy(old.label, "ffat_old");
  old.readonly = true;

  esp_vfs_littlefs_conf_t conf = {};
  conf.base_path = "/old";
  conf.partition = &old;
  conf.format_if_mount_failed = false;
  conf.read_only = true;
  String body;
  if (esp_vfs_littlefs_register(&conf) == ESP_OK) {
    if (readSettings("/old/settings.txt", body) != FileResult::Ok) body = "";
    esp_vfs_littlefs_unregister_partition(&old);
  }
  return body;
}

// Initialize only verified virgin media before the first mount. A failed
// read or any non-erased byte excludes formatting, even after a mount fault.
static bool mountSettings()
{
  auto part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "ffat");
  if (!part || part->address != 0xF10000 || part->size != 0xE0000) return false;
  uint8_t bytes[512];
  for (size_t pos = 0; pos < part->size; pos += sizeof(bytes)) {
    if (esp_partition_read(part, pos, bytes, sizeof(bytes)) != ESP_OK) return false;
    for (auto value : bytes) if (value != 0xff) return LittleFS.begin(false, "/fs", 5, "ffat");
  }
  return esp_littlefs_format("ffat") == ESP_OK && LittleFS.begin(false, "/fs", 5, "ffat");
}

bool mounted() { return fs_ok; }

void begin()
{
  defaults(cur);
  Preferences migration;
  bool pending = migration.begin("fsmove", false) && !migration.getBool("done", false);
  String rescued = pending ? rescueOldSettings() : String();
  fs_ok = mountSettings();
  if (!fs_ok) {
    Serial.println("settings: no file system, using defaults");
    return;
  }
  String body;
  auto result = readSettings(PATH, body);
  if (result == FileResult::Error) return;
  bool importing = result == FileResult::Missing;
  if (importing && !rescued.length()) return;
  const String &selected = importing ? rescued : body;
  Values v;
  defaults(v);
  String err;
  if (!parse(selected, v, err)) {
    Serial.println("settings: invalid file, using defaults");
    return;
  }
  cur = v;
  // An existing validated destination also covers a reset after rename
  // but before the marker commit. Never overwrite it with an older source.
  if (importing && !migrateSettings(selected)) {
    Serial.println("settings: migration pending");
    return;
  }
  if (pending && migration.putBool("done", true) != 1) Serial.println("settings: marker pending");
}

String text() { return serialize(cur); }

bool apply(const String &body, String &err)
{
  Values v = cur;
  if (!parse(body, v, err)) return false;
  bool moved = fabsf(v.lat - cur.lat) > 0.0001f || fabsf(v.lon - cur.lon) > 0.0001f;
  if (!save(v)) {
    err = "could not write the settings file";
    return false;
  }
  cur = v;
  portENTER_CRITICAL(&zoneLock);
  ver++;
  if (moved) pending_off = applied_off = 0x7fffffff;
  portEXIT_CRITICAL(&zoneLock);
  return true;
}

uint32_t version() { return ver; }
bool tr() { return cur.tr; }
bool h24() { return cur.h24; }
bool fahrenheit() { return cur.fahr; }
int nightMode() { return cur.night; }
// Window of each night mode as start and end minute of the day (it wraps past midnight when start > end).
bool nightWindow(int mode, int &start_min, int &end_min)
{
  static const int W[NIGHT_MODES][2] = { { 0, 0 }, { 22 * 60, 7 * 60 }, { 23 * 60, 7 * 60 }, { 0, 8 * 60 } };
  mode = constrain(mode, 0, NIGHT_MODES - 1);
  start_min = W[mode][0];
  end_min = W[mode][1];
  return mode > 0;
}
String city() { return cur.city; }
String hiddenPages() { return cur.hide; }
bool pageHidden(const char *key)
{
  int n = strlen(key), i = 0;
  while (i < (int)cur.hide.length()) {  // whole words of the comma list
    int j = cur.hide.indexOf(',', i);
    if (j < 0) j = cur.hide.length();
    if (j - i == n && !strncmp(cur.hide.c_str() + i, key, n)) return true;
    i = j + 1;
  }
  return false;
}
float lat() { return cur.lat; }
float lon() { return cur.lon; }
int focusMin() { return cur.focus; }
int shortMin() { return cur.short_b; }
int longMin() { return cur.long_b; }
int groupCount() { return cur.n_groups; }
const RadioGroup &group(int i) { return cur.groups[constrain(i, 0, cur.n_groups - 1)]; }
int stationCount() { return cur.n_stations; }
const RadioStation &station(int i) { return cur.stations[constrain(i, 0, cur.n_stations - 1)]; }

void setUtcOffset(int seconds, uint32_t revision)
{
  portENTER_CRITICAL(&zoneLock);
  if (revision == ver && seconds >= -43200 && seconds <= 50400 && seconds%900 == 0)
    pending_off = seconds;
  portEXIT_CRITICAL(&zoneLock);
}

void tick()
{
  // Resolve the built-in Berlin location without waiting for weather.
  // Never replace a DST rule with a transient weather offset.
  if (fabsf(cur.lat-52.52f)<0.1f && fabsf(cur.lon-13.40f)<0.1f) {
    if (applied_off != 0x7ffffffe) Net_SetTimezone("CET-1CEST,M3.5.0/2,M10.5.0/3");
    applied_off = 0x7ffffffe;
    return;
  }
  portENTER_CRITICAL(&zoneLock);
  int off = pending_off;
  portEXIT_CRITICAL(&zoneLock);
  if (off == 0x7fffffff || off == applied_off) return;
  applied_off = off;
  int minutes = abs(off)/60;
  char tz[24];
  snprintf(tz, sizeof(tz), "LOC%s%d:%02d", off >= 0 ? "-" : "", minutes/60, minutes%60);
  Net_SetTimezone(tz);
}

}  // namespace settings

#endif
