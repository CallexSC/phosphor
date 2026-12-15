#include "Station.h"
#include "ProfileStore.h"
#include "Portal.h"
#include "net.h"
#include "Diagnostics.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <atomic>

namespace {
struct Command {
  NetAction action = NetAction::None;
  int slot = -1;
  Credential entry;
  uint8_t priority = 5;
  bool automatic = true;
};

enum class Job { None, Scan, AutoScan, AutoJoin, Select, Save };
Job job = Job::None;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
Command pending;
NetworkStatus statusNow, published;
ProfileInfo slots[PROFILE_LIMIT], publicSlots[PROFILE_LIMIT];
Nearby nearby[SCAN_LIMIT], publicNearby[SCAN_LIMIT];
std::atomic<bool> scanDone{false};
std::atomic<uint32_t> ipGeneration{0};
uint32_t started, joinGeneration, retryAt, stableSince;
uint32_t backoff = 5000, retries;
uint32_t attempted;
int target = -1, previous = -1, unstable = -1;
bool ready, wasConnected, inPortal;
bool acceptingCommands;  // published under mux together with the status
uint8_t hiddenCursor;
Credential candidate;
ProfileInfo proposed;

bool valid(int i) { return unsigned(i) < PROFILE_LIMIT && slots[i].ssid[0]; }

void publish(NetResult result)
{
  statusNow.result = result;
  statusNow.count = 0;
  for (const auto &slot : slots) if (slot.ssid[0]) ++statusNow.count;
  ++statusNow.revision;
  portENTER_CRITICAL(&mux);
  published = statusNow;
  acceptingCommands = ready;
  memcpy(publicSlots, slots, sizeof(slots));
  memcpy(publicNearby, nearby, sizeof(nearby));
  portEXIT_CRITICAL(&mux);
  Diag_Event(DiagEvent::Profiles, statusNow.count, statusNow.active);
}

bool enableRadio()
{
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  return WiFi.mode(WIFI_STA) && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK;
}

void disconnect()
{
  esp_wifi_disconnect();
  wifi_config_t blank{};
  esp_wifi_set_config(WIFI_IF_STA, &blank);
  statusNow.active = -1;
  wasConnected = false;
}

bool connectEntry(const Credential &entry)
{
  if (!entry.ssid[0]) return false;
  wifi_config_t cfg{};
  memcpy(cfg.sta.ssid, entry.ssid, sizeof(cfg.sta.ssid));
  memcpy(cfg.sta.password, entry.password, sizeof(entry.password));
  cfg.sta.threshold.authmode = entry.password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
  cfg.sta.pmf_cfg.capable = true;
  cfg.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  esp_wifi_disconnect();
  joinGeneration = ipGeneration.load();
  started = millis();
  bool ok = esp_wifi_set_config(WIFI_IF_STA, &cfg) == ESP_OK && esp_wifi_connect() == ESP_OK;
  mbedtls_platform_zeroize(&cfg, sizeof(cfg));
  return ok;
}

bool joined(const char *ssid)
{
  wifi_ap_record_t ap{};
  return joinGeneration != ipGeneration.load() && WiFi.status() == WL_CONNECTED &&
         uint32_t(WiFi.localIP()) && esp_wifi_sta_get_ap_info(&ap) == ESP_OK &&
         !strcmp((char *)ap.ssid, ssid);
}

void linked(int slot, NetResult result)
{
  Diag_Memory(DiagPhase::JoinEnd);
  statusNow.active = slot;
  statusNow.paused = false;
  stableSince = millis();
  wasConnected = true;
  previous = -1;
  job = Job::None;
  publish(result);
}

bool joinSaved(int slot, Job kind)
{
  Credential entry;
  ProfileInfo info;
  if (!valid(slot) || !profiles::read(slot, entry, info) || !connectEntry(entry)) return false;
  job = kind;
  target = slot;
  statusNow.active = -1;
  wasConnected = false;
  return true;
}

void schedule()
{
  retryAt = millis() + backoff;
  Diag_Event(DiagEvent::Retry, ++retries, backoff);
  backoff = min<uint32_t>(backoff * 2U, 120000U);
}

// Do not spend 16 association timeouts probing absent SSIDs. Rotate one
// non-broadcast candidate per recovery pass, after visible networks.
void nextKnown()
{
  job = Job::None;
  for (int pass = 0; pass < 2; ++pass) {
    for (int priority = 9; priority >= 0; --priority) {
      for (int i = 0; i < PROFILE_LIMIT; ++i) {
        const auto &p = slots[i];
        if (!valid(i) || !p.automatic || p.priority != priority || (attempted & (1U << i))) continue;
        if (!p.visible || (!pass && i == unstable)) continue;
        attempted |= 1U << i;
        if (joinSaved(i, Job::AutoJoin)) return;
      }
    }
  }
  if (!(attempted & (1U << PROFILE_LIMIT))) {
    for (int n = 0; n < PROFILE_LIMIT; ++n) {
      int i = hiddenCursor++ % PROFILE_LIMIT;
      if (!valid(i) || !slots[i].automatic || slots[i].visible || (attempted & (1U << i))) continue;
      attempted |= (1U << PROFILE_LIMIT) | (1U << i);
      if (joinSaved(i, Job::AutoJoin)) return;
      break;
    }
  }
  schedule();
}

void restore()
{
  job = Job::None;
  candidate.clear();
  disconnect();
  if (inPortal) return;
  int old = previous;
  previous = -1;
  if (valid(old) && joinSaved(old, Job::AutoJoin)) attempted = 1U << old;
  else retryAt = millis() + 5000;
}

void stopScan()
{
  esp_wifi_scan_stop();
  esp_wifi_clear_ap_list();
  scanDone = false;
}

void interrupt()
{
  if (job == Job::Scan || job == Job::AutoScan) stopScan();
  if (job == Job::AutoJoin || job == Job::Select || job == Job::Save) disconnect();
  candidate.clear();
  job = Job::None;
}

int findSlot(const char *ssid)
{
  for (int i = 0; i < PROFILE_LIMIT; ++i) if (!strcmp(slots[i].ssid, ssid)) return i;
  return -1;
}

bool stage(const Credential &entry, int slot, const ProfileInfo *policy)
{
  if (!ready || !statusNow.enabled || !entry.ssid[0] || entry.ssid[32] || entry.password[63] ||
      (entry.password[0] && strlen(entry.password) < 8)) return false;
  int match = findSlot(entry.ssid);
  if (slot >= 0 && (!valid(slot) || (match >= 0 && match != slot))) return false;
  if (slot < 0) slot = match >= 0 ? match : findSlot("");
  if (slot < 0) {
    publish(NetResult::Full);
    return false;
  }
  if (job == Job::Save || job == Job::Select || job == Job::Scan) return false;
  interrupt();
  if (valid(statusNow.active)) previous = statusNow.active;
  statusNow.active = -1;
  wasConnected = false;
  candidate = entry;
  proposed = policy ? *policy : slots[slot];
  memcpy(proposed.ssid, entry.ssid, sizeof(entry.ssid));
  target = slot;
  if (!connectEntry(candidate)) {
    restore();
    publish(NetResult::Failed);
    return false;
  }
  job = Job::Save;
  publish(NetResult::Joining);
  Diag_Memory(DiagPhase::JoinStart);
  return true;
}

void execute(const Command &cmd)
{
  int i = cmd.slot;
  if (!ready) return publish(NetResult::Storage);
  if (cmd.action == NetAction::Enable) {
    if (!statusNow.enabled && (!enableRadio() || !profiles::enable(true))) {
      WiFi.mode(WIFI_OFF);
      return publish(NetResult::Storage);
    }
    statusNow.enabled = true;
    statusNow.paused = false;
    retryAt = millis();
    return publish(NetResult::Idle);
  }
  if (cmd.action == NetAction::Disable || cmd.action == NetAction::Disconnect ||
      cmd.action == NetAction::Erase) {
    interrupt();
    previous = -1;
    disconnect();
    statusNow.paused = true;
    if (cmd.action == NetAction::Disable) {
      if (!profiles::enable(false) || !WiFi.mode(WIFI_OFF)) return publish(NetResult::Storage);
      statusNow.enabled = false;
    } else if (cmd.action == NetAction::Erase) {
      if (!profiles::clear()) return publish(NetResult::Storage);
      for (auto &slot : slots) slot = {};
    }
    statusNow.found = 0;
    return publish(NetResult::Idle);
  }
  if (cmd.action == NetAction::Cancel) {
    if (job == Job::Save || job == Job::Select) restore();
    else interrupt();
    return publish(NetResult::Idle);
  }
  if (job == Job::Save || job == Job::Select || job == Job::Scan) return;
  if (cmd.action == NetAction::Policy || cmd.action == NetAction::Remove) {
    if (!valid(i)) return publish(NetResult::Invalid);
    if (job == Job::AutoJoin || job == Job::AutoScan) interrupt();
    if (cmd.action == NetAction::Remove) {
      if (!profiles::remove(i)) return publish(NetResult::Storage);
      slots[i] = {};
      if (statusNow.active == i) disconnect();
      if (previous == i) previous = -1;
    } else {
      Credential entry;
      ProfileInfo info;
      if (!profiles::read(i, entry, info)) return publish(NetResult::Storage);
      info.priority = cmd.priority;
      info.automatic = cmd.automatic;
      if (!profiles::save(i, entry, info)) return publish(NetResult::Storage);
      info.visible = slots[i].visible;
      slots[i] = info;
    }
    retryAt = millis();
    return publish(cmd.action == NetAction::Remove ? NetResult::Removed : NetResult::Saved);
  }
  if (!statusNow.enabled) return publish(NetResult::Invalid);
  if (cmd.action == NetAction::Scan) {
    if (!Station_Scan()) publish(NetResult::ScanFailed);
  } else if (cmd.action == NetAction::Select && valid(i)) {
    interrupt();
    previous = statusNow.active;
    if (joinSaved(i, Job::Select)) publish(NetResult::Joining);
    else { restore(); publish(NetResult::Failed); }
  } else if (cmd.action == NetAction::Save) {
    ProfileInfo policy{};
    policy.priority = cmd.priority;
    policy.automatic = cmd.automatic;
    uint32_t before = statusNow.revision;
    if (!stage(cmd.entry, i, &policy) && statusNow.revision == before) publish(NetResult::Invalid);
  } else publish(NetResult::Invalid);
}
}

NetworkStatus Net_Status()
{
  portENTER_CRITICAL(&mux);
  auto copy = published;
  portEXIT_CRITICAL(&mux);
  return copy;
}

ProfileInfo Net_Profile(int i)
{
  portENTER_CRITICAL(&mux);
  auto copy = unsigned(i) < PROFILE_LIMIT ? publicSlots[i] : ProfileInfo{};
  portEXIT_CRITICAL(&mux);
  return copy;
}

Nearby Net_Nearby(int i)
{
  portENTER_CRITICAL(&mux);
  auto copy = unsigned(i) < unsigned(published.found) ? publicNearby[i] : Nearby{};
  portEXIT_CRITICAL(&mux);
  return copy;
}

bool Net_Submit(NetAction action, int slot, const Credential *entry, uint8_t priority, bool automatic)
{
  if (priority > 9 || action == NetAction::None) return false;
  if (Net_SetupActive() && action != NetAction::Disable && action != NetAction::Erase) return false;
  portENTER_CRITICAL(&mux);
  bool stop = action == NetAction::Cancel || action == NetAction::Disable ||
              action == NetAction::Disconnect || action == NetAction::Erase;
  bool busy = published.result == NetResult::Joining || published.result == NetResult::Scanning;
  bool ok = acceptingCommands && published.revision && published.result != NetResult::Busy &&
            pending.action == NetAction::None && (stop || !busy);
  if (ok) {
    pending.action = action;
    pending.slot = slot;
    if (entry) pending.entry = *entry;
    pending.priority = priority;
    pending.automatic = automatic;
  }
  portEXIT_CRITICAL(&mux);
  if (ok && (action == NetAction::Disable || action == NetAction::Erase)) Portal_Cancel();
  return ok;
}

bool Station_Begin(const char *hostname)
{
  auto unavailable = [] {
    ready = false;
    statusNow.enabled = false;
    for (auto &slot : slots) slot = {};
    WiFi.mode(WIFI_OFF);
    publish(NetResult::Storage);
    return false;
  };
  WiFi.setHostname(hostname);
  if (!enableRadio() || !profiles::begin(statusNow.enabled)) return unavailable();
  for (int i = 0; i < PROFILE_LIMIT; ++i) {
    Credential tmp;
    if (!profiles::read(i, tmp, slots[i])) return unavailable();
  }
  if (!statusNow.enabled && !WiFi.mode(WIFI_OFF)) return false;
  ready = true;
  publish(NetResult::Idle);
  return true;
}

bool Station_Reset()
{
  if (!profiles::opened()) return false;
  interrupt();
  return (statusNow.enabled || enableRadio()) && esp_wifi_restore() == ESP_OK && profiles::clear() && profiles::enable(true);
}

void Station_Interrupt()
{
  inPortal = true;
  interrupt();
  if (valid(statusNow.active)) previous = statusNow.active;
  statusNow.active = -1;
  wasConnected = false;
  publish(NetResult::Idle);
}

void Station_Restore()
{
  inPortal = false;
  restore();
  publish(NetResult::Idle);
}

bool Station_Try(const Credential &entry) { return stage(entry, -1, nullptr); }
void Station_GotIp() { ++ipGeneration; }
void Station_ScanDone() { scanDone = true; }

int Station_Result()
{
  if (job != Job::Save) return -1;
  NetResult error = NetResult::Failed;
  if (joined(candidate.ssid)) {
    if (profiles::save(target, candidate, proposed)) {
      slots[target] = proposed;
      candidate.clear();
      inPortal = false;
      linked(target, NetResult::Saved);
      return 1;
    }
    error = NetResult::Storage;
  } else if (millis() - started < 20000) return 0;
  restore();
  Diag_Memory(DiagPhase::JoinEnd);
  publish(error);
  return -1;
}

static bool startScan(bool automatic)
{
  if (!ready || !statusNow.enabled || job == Job::Save || job == Job::Select) return false;
  if (job == Job::AutoScan) { job = Job::Scan; publish(NetResult::Scanning); return true; }
  if (job == Job::Scan) return false;
  interrupt();
  wifi_scan_config_t cfg{};
  cfg.scan_time.active.min = 60;
  cfg.scan_time.active.max = 150;
  scanDone = false;
  started = millis();
  if (esp_wifi_scan_start(&cfg, false) != ESP_OK) return false;
  Diag_Event(DiagEvent::ScanStart);
  Diag_Memory(DiagPhase::ScanStart);
  // Only an explicit scan owns the foreground result. Automatic recovery
  // carries that result through completion, backoff and reassociation.
  job = automatic ? Job::AutoScan : Job::Scan;
  if (!automatic) publish(NetResult::Scanning);
  return true;
}

bool Station_Scan() { return startScan(false); }

int Station_ScanResult()
{
  if (job != Job::Scan && job != Job::AutoScan) return -1;
  if (!scanDone && millis() - started < 10000) return -2;
  bool automatic = job == Job::AutoScan;
  job = Job::None;
  uint16_t count = 0;
  bool ok = scanDone && esp_wifi_scan_get_ap_num(&count) == ESP_OK;
  // Recovery only needs slot visibility. Keep the foreground list stable
  // between drawing a row and tapping it, including on scan timeout.
  if (!automatic) statusNow.found = 0;
  for (auto &p : slots) p.visible = false;
  if (!ok) stopScan();
  for (int i = 0; ok && i < count && i < 96; ++i) {
    wifi_ap_record_t ap{};
    if (esp_wifi_scan_get_ap_record(&ap) != ESP_OK) { ok = false; break; }
    if (!ap.ssid[0]) continue;
    const char *ssid = (char *)ap.ssid;
    int slot = findSlot(ssid);
    if (slot >= 0) slots[slot].visible = true;
    if (automatic) continue;
    bool duplicate = false;
    for (int j = 0; j < statusNow.found; ++j) if (!strcmp(nearby[j].ssid, ssid)) duplicate = true;
    if (duplicate || statusNow.found >= SCAN_LIMIT) continue;
    Nearby &row = nearby[statusNow.found++];
    memcpy(row.ssid, ap.ssid, sizeof(row.ssid));
    row.ssid[32] = 0;
    row.rssi = ap.rssi;
    row.secure = ap.authmode != WIFI_AUTH_OPEN;
  }
  esp_wifi_clear_ap_list();
  int result = ok ? statusNow.found : -1;
  Diag_Event(DiagEvent::ScanEnd, result, millis() - started);
  Diag_Memory(DiagPhase::ScanEnd);
  publish(automatic ? statusNow.result : ok ? NetResult::Scanned : NetResult::ScanFailed);
  return result;
}

void Station_Tick(bool usbBusy)
{
  if (!ready || usbBusy) return;
  Command cmd;
  portENTER_CRITICAL(&mux);
  if (pending.action != NetAction::None) {
    cmd = pending;
    pending.entry.clear();
    pending.action = NetAction::None;
  }
  portEXIT_CRITICAL(&mux);
  if (cmd.action != NetAction::None) return execute(cmd);
  if (!statusNow.enabled) return;
  uint32_t now = millis();
  if (job == Job::Save) { Station_Result(); return; }
  if (job == Job::AutoScan || job == Job::Scan) {
    bool automatic = job == Job::AutoScan;
    if (Station_ScanResult() != -2 && automatic) nextKnown();
    return;
  }
  if (job == Job::Select || job == Job::AutoJoin) {
    if (joined(slots[target].ssid)) {
      linked(target, job == Job::Select ? NetResult::Connected : statusNow.result);
    } else if (now - started >= (job == Job::Select ? 20000U : 10000U)) {
      disconnect();
      if (job == Job::Select) { restore(); publish(NetResult::Failed); }
      else if (statusNow.paused) job = Job::None;
      else nextKnown();
    }
    return;
  }
  if (WiFi.status() == WL_CONNECTED && statusNow.paused && statusNow.active < 0) {
    disconnect();
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    if (now - stableSince >= 60000) { unstable = -1; backoff = 5000; retries = 0; }
    return;
  }
  if (wasConnected) {
    wasConnected = false;
    if (now - stableSince < 60000) unstable = statusNow.active;
    statusNow.active = -1;
    publish(NetResult::Idle);
    schedule();
  }
  if (statusNow.paused || int32_t(now - retryAt) < 0) return;
  bool eligible = false;
  for (const auto &p : slots) if (p.ssid[0] && p.automatic) eligible = true;
  if (!eligible) { retryAt = now + 30000; return; }
  attempted = 0;
  if (!startScan(true)) schedule();
}
