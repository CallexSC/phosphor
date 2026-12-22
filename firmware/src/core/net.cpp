// Wi-Fi setup portal, mDNS name, NTP time and the HTTP API.
//
//   GET  /         control page (send text or an image from any browser)
//   GET  /status   JSON status
//   GET  /screen   what is on screen now, local pages too, in the board's format (RGB565)
//   POST /text     text=..., title=..., ttl=seconds
//   POST /image    multipart file in the board's frame format (RGB565 640x172), ttl=seconds
//   POST /clock    back to the clock page
//   POST /page     name=clock|radio|weather|timer|aquarium|...: show that page
//   POST /cmd      name=..., arg=...: board commands (radio, vol, alarm, timer, state)
//   GET  /settings      settings page for boards that have one (city, language, radio list...)
//   GET  /api/settings  the settings as text, one key=value per line
//   POST /api/settings  the same text in the body (needs header X-Phosphor: 1); saved and applied at once
//   POST /beep     f=Hz, ms=duration, vol=0-100: test tone on the speaker
//   POST /update   multipart firmware .bin            (X-Token header)
//   POST /assets   multipart asset pack (build/assets.bin), restarts (X-Token header)
//   POST /name     name=phosphor-desk, applies on next boot          (X-Token header)
//   POST /wifi-reset  forget Wi-Fi, restarts offline (X-Token header)

#include <WiFi.h>
#include <atomic>
#include "Portal.h"
#include "Station.h"
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <esp_sntp.h>
#include "../hw/RtcCalendar.h"
#include "../hw/i2c_equipment.h"
#include "net.h"
#include "Diagnostics.h"
#include "Board.h"
#include "Assets.h"
#include "Audio.h"
#include "Improv.h"
#include "Watchdog.h"
#include "state.h"
#include "UpdateCheck.h"
#ifdef BOARD_TOUCH349
#include "../boards/touch349/gadget/Motion.h"
#endif
#if __has_include("../../secrets.h")
#include "../../secrets.h"
#endif
#ifndef OTA_TOKEN
#define OTA_TOKEN ""  // no secrets.h: OTA and the admin endpoints stay disabled
#endif

#define TZ_ISTANBUL "TRT-3"
static String activeZone;



static WebServer server(80);
static Preferences prefs;
static bool services_started = false;
enum class Source { Unset, RTC, Manual, Network };
static Source source = Source::Unset;
static bool retained = false, retry = false, maintenance = false;
static uint32_t lastAttempt;
static portMUX_TYPE clockLock = portMUX_INITIALIZER_UNLOCKED;
static struct timeval pendingTime{};
static int64_t sampleAt;

bool Clock_Usable() { return source != Source::Unset && rtcCalendar::supported(time(nullptr)); }
bool Net_ClockSynced() { return source == Source::Network && Clock_Usable(); }
const char *Clock_Status()
{
  if (!Clock_Usable()) return "UNSET";
  if (!retained) return "RTC UNSAVED";
  return source == Source::RTC ? "RTC" : source == Source::Manual ? "MANUAL" : "NTP";
}

// Override the SDK weak hook. Never let an invalid packet set system time first.
extern "C" void sntp_sync_time(struct timeval *tv)
{
  if (!tv || !rtcCalendar::supported(tv->tv_sec) || tv->tv_usec < 0 || tv->tv_usec >= 1000000) return;
  portENTER_CRITICAL(&clockLock);
  pendingTime = *tv;
  sampleAt = esp_timer_get_time();
  portEXIT_CRITICAL(&clockLock);
}



// Arduino event callback runs in task context; numeric data only.
static void diagnosticWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED: Diag_Event(DiagEvent::LinkUp); break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: Diag_Event(DiagEvent::LinkDown, info.wifi_sta_disconnected.reason); break;
    case ARDUINO_EVENT_WIFI_SCAN_DONE: Station_ScanDone(); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: Station_GotIp(); Diag_Event(DiagEvent::GotIp); break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP: Diag_Event(DiagEvent::LostIp); break;
    default: break;
  }
}

// HTTP and display remain on the loop. The network task can enter AP
// mode only after the loop stops its listener and publishes a request.
enum class Setup { Idle, Requested, Active, Finished };
static std::atomic<Setup> setupState{Setup::Idle};
static std::atomic<bool> reset_requested{false}, reset_failed{false};
static std::atomic<bool> worker_ready{false}, portal_error{false};
static char saved_setup_name[32];

static bool ota_authorized = false;
static bool assets_ok = false;  // the asset pack upload so far
static uint8_t *upload_buf = nullptr;
static size_t upload_len = 0;
static bool upload_overflow = false;

static String macSuffix()
{
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char text[8];
  snprintf(text, sizeof(text), "%02x%02x", mac[4], mac[5]);
  return text;
}

static String defaultName()
{
  return "phosphor-" + macSuffix();
}

static String apName()
{
  String suffix = macSuffix();
  suffix.toUpperCase();
  return "Phosphor-Setup-" + suffix;
}

// Keep DHCP and mDNS on the same immutable name through reconnects.
static String bootName;
const char *Net_Hostname() { return bootName.c_str(); }

// Lowercase a-z, 0-9 and '-' only, as mDNS names need.
static bool normalizeName(const char *raw, char (&out)[32])
{
  size_t len = 0;
  for (; *raw && len < 31; ++raw) {
    char c = *raw;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out[len++] = c;
    else if ((c == '-' || c == '_' || c == ' ') && len && out[len-1] != '-') out[len++] = '-';
  }
  if (len && out[len-1] == '-') --len;
  out[len] = 0;
  return len != 0;
}

// Main loop only. A LAN proposal cannot write NVS or change an open draft.
static char proposal[32];
static uint32_t proposedAt;
const char *Net_NameProposal()
{
  if (millis() - proposedAt >= 120000) proposal[0] = 0;
  return proposal;
}

const char *Net_SaveName(const char *raw)
{
  char name[32];
  if (!normalizeName(raw, name)) return "Use letters or digits";
  if (state.name != name) {
    if (!state.name.reserve(31) || prefs.putString("name", name) != strlen(name) ||
        prefs.getString("name", "") != name) return "Name save failed";
    state.name = name;
  }
  proposal[0] = 0;
  state.dirty = true;
  return nullptr;
}

static bool authorized()
{
  return strlen(OTA_TOKEN) > 0 && server.header("X-Token") == OTA_TOKEN;
}

static void setTimeout()
{
  uint32_t ttl = server.arg("ttl").toInt();
  state.mode_until_ms = ttl ? millis() + ttl * 1000 : 0;
}

static const char CONTROL_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Phosphor</title>
<style>
body{font:16px/1.5 -apple-system,system-ui,sans-serif;max-width:460px;margin:24px auto;padding:0 16px;color:#1d1c1a;background:#f4f2ec}
h1{font-size:20px;margin:0 0 4px}small{color:#6b6860}
section{background:#fff;border:1px solid #dedbd2;border-radius:10px;padding:14px;margin:16px 0}
textarea,input[type=text]{width:100%;box-sizing:border-box;font:inherit;padding:8px;border:1px solid #cfccc2;border-radius:6px}
button{font:inherit;padding:8px 14px;border:0;border-radius:6px;background:#1d1c1a;color:#fff;margin-top:8px;cursor:pointer}
#msg{min-height:1.5em;color:#6b6860}
a{color:#1d1c1a}
</style></head><body>
<h1 id="name">Phosphor</h1><small id="info"></small>
<section><b>Send text</b>
<input type="text" id="title" placeholder="Title (optional)" style="margin-top:8px">
<textarea id="text" rows="4" placeholder="What should the screen say?" style="margin-top:8px"></textarea>
<button onclick="sendText()">Send</button> <button onclick="post('/clock')">Back to clock</button></section>
<section><b>Settings</b><br><small>City, language, clock, timers, radio stations, pages</small><br><a href="/settings">Open the settings page</a></section>
<div id="msg"></div>
<script>
const $=id=>document.getElementById(id);
function say(t){$('msg').textContent=t}
async function post(url,body){const r=await fetch(url,{method:'POST',body});say(r.ok?'Sent':'Error: '+await r.text())}
function sendText(){const p=new URLSearchParams({text:$('text').value,title:$('title').value});post('/text',p)}
fetch('/status').then(r=>r.json()).then(s=>{$('name').textContent=s.name;
$('info').textContent=`${s.ip} · ${s.temp_c.toFixed(1)}° · ${Math.round(s.humidity)}% humidity · firmware ${s.fw}`});
</script></body></html>)HTML";

static void sendStatus()
{
  char json[960];
  static const char *MODE_NAMES[] = { "clock", "info", "message", "image", "aquarium", "aquarium-night", "radio", "weather", "timer", "snow", "fire", "sea", "study", "wave", "lava", "hourglass", "settings", "tools", "play", "app", "md349", "agenda" };
  const char *mode = MODE_NAMES[(int)state.mode];
  uint32_t uh0, uh1;
  UpdateCheck_Heap(uh0, uh1);
  char knock[64] = "";
#ifdef BOARD_TOUCH349
  // knock diagnostics: knocks since boot, and the biggest jump off the baseline (g) in the last ~4 s
  snprintf(knock, sizeof(knock), ",\"knock_n\":%lu,\"knock_peak\":%.3f", (unsigned long)Motion_KnockCount(), Motion_KnockPeak());
#endif
  snprintf(json, sizeof(json),
           "{\"name\":\"%s\",\"fw\":\"%s\",\"ip\":\"%s\",\"rssi\":%d,\"mode\":\"%s\","
           "\"temp_c\":%.2f,\"humidity\":%.1f,\"battery_v\":%.2f,\"uptime_s\":%lu,"
           "\"heap_free\":%u,\"psram_free\":%u,\"update\":\"%s\",\"update_heap\":[%u,%u],\"update_code\":%d,"
           "\"model\":\"%s\",\"width\":%d,\"height\":%d,\"format\":\"%s\",\"speaker\":%s,\"volume\":%d,\"inverted\":%s,\"display\":%d,\"brightness\":%d,\"dim\":%d,\"reset\":\"%s\",\"board_rev\":\"%s\"%s}",
           state.name.c_str(), FW_VERSION, Net_Ip().c_str(), Net_Rssi(), mode,
           isnan(state.temp_c) ? 0.0 : state.temp_c, isnan(state.humi) ? 0.0 : state.humi, state.batt_v,
           (unsigned long)(millis() / 1000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram(), UpdateCheck_Newer(), (unsigned)uh0, (unsigned)uh1, UpdateCheck_Code(),
           board().model(), board().width(), board().height(), board().frameFormat(),
           Audio_Ready() ? "true" : "false", Audio_Volume(), state.inverted ? "true" : "false", board().displayOn(), board().brightness(), board().dimLevel(),
           Watchdog_ResetReason(), board().boardRevision(), knock);
  server.send(200, "application/json", json);
}

static void restartSoon(const char *reply)
{
  server.send(200, "text/plain", reply);
  delay(300);
  ESP.restart();
}

static void setupRoutes()
{
  static const char *header_keys[] = { "X-Token", "X-Phosphor" };
  server.collectHeaders(header_keys, 2);

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", CONTROL_PAGE);
  });

  server.on("/status", HTTP_GET, sendStatus);

  server.on("/screen", HTTP_GET, []() {
    const uint8_t *buf = state.mode == Mode::Image ? state.image : nullptr;
    static uint8_t *shot = nullptr;
    if (!buf) {
      if (!shot) {
        shot = (uint8_t *)ps_malloc(board().frameBytes());
      }
      if (shot && board().snapshot(shot)) {
        buf = shot;
      }
    }
    if (!buf) {
      server.send(404, "text/plain", "local page on screen, no frame\n");
      return;
    }
    server.setContentLength(board().frameBytes());
    server.send(200, "application/octet-stream", "");
    server.sendContent((const char *)buf, board().frameBytes());
  });

  server.on("/text", HTTP_POST, []() {
    String text = server.hasArg("text") ? server.arg("text") : server.arg("plain");
    text.trim();
    if (!text.length()) {
      server.send(400, "text/plain", "text missing\n");
      return;
    }
    state.message = text;
    state.message_title = server.arg("title");
    setTimeout();
    state.mode = Mode::Message;
    state.dirty = true;
    server.send(200, "text/plain", "OK\n");
  });

  server.on(
    "/image", HTTP_POST,
    []() {
      bool ok = !upload_overflow && upload_buf && state.image && board().acceptFrame(upload_buf, upload_len, state.image);
      if (!ok) {
        server.send(400, "text/plain", "not a frame for this board\n");
        return;
      }
      setTimeout();
      state.mode = Mode::Image;
      state.dirty = true;
      server.send(200, "text/plain", "OK\n");
    },
    []() {
      HTTPUpload &up = server.upload();
      const size_t cap = board().frameBytes() + 512;
      if (up.status == UPLOAD_FILE_START) {
        if (!upload_buf) {
          upload_buf = (uint8_t *)ps_malloc(cap);
        }
        upload_len = 0;
        upload_overflow = false;
      } else if (up.status == UPLOAD_FILE_WRITE && upload_buf) {
        if (upload_len + up.currentSize > cap) {
          upload_overflow = true;
        } else {
          memcpy(upload_buf + upload_len, up.buf, up.currentSize);
          upload_len += up.currentSize;
        }
      }
    });

  // Backlight: POST /brightness?pct=5..100; GET reads it. Boards without a backlight answer 501.
  server.on("/brightness", HTTP_ANY, []() {
    if (board().brightness() < 0) {
      server.send(501, "text/plain", "no backlight\n");
      return;
    }
    if (server.hasArg("pct")) {
      String value = server.arg("pct");
      int pct = 0;
      for (size_t i = 0; i < value.length() && pct <= 100; ++i) {
        if (value[i] < '0' || value[i] > '9') { pct = -1; break; }
        pct = pct * 10 + value[i] - '0';
      }
      if (pct < 5 || pct > 100) {
        server.send(400, "text/plain", "expected 5..100\n");
        return;
      }
      board().setBrightness(pct, BrightnessRequest::Manual, true);
    }
    server.send(200, "text/plain", String(board().brightness()) + "\n");
  });

  // Screen off/on (the board keeps running): POST /display?on=0|1; GET reads it. 501 where the board cannot.
  server.on("/display", HTTP_ANY, []() {
    if (board().displayOn() < 0) {
      server.send(501, "text/plain", "no display control\n");
      return;
    }
    if (server.hasArg("on")) {
      board().setDisplayOn(server.arg("on").toInt() != 0);
    }
    server.send(200, "text/plain", String(board().displayOn()) + "\n");
  });

  server.on("/beep", HTTP_POST, []() {
    if (!Audio_Ready()) {
      server.send(501, "text/plain", "no speaker\n");
      return;
    }
    if (server.hasArg("vol")) {
      Audio_SetVolume(server.arg("vol").toInt());
    }
    Audio_Beep(server.hasArg("f") ? server.arg("f").toInt() : 880, server.hasArg("ms") ? server.arg("ms").toInt() : 300);
    server.send(200, "text/plain", "OK\n");
  });

  // Any page by name (see MODE_NAMES); the board's own pages included.
  server.on("/page", HTTP_POST, []() {
    static const char *NAMES[] = { "clock", "info", "message", "image", "aquarium", "aquarium-night", "radio", "weather", "timer", "snow", "fire", "sea", "study", "wave", "lava", "hourglass", "settings", "tools", "play", "app", "md349", "agenda" };
    String name = server.arg("name");
    for (int i = 0; i < (int)(sizeof(NAMES) / sizeof(NAMES[0])); i++) {
      if (name == NAMES[i]) {
        if ((Mode)i == Mode::Agenda || (Mode)i == Mode::Md349) {
          server.send(403, "text/plain", "local only");
          return;
        }
        state.mode = (Mode)i;
        state.mode_until_ms = 0;
        state.dirty = true;
        server.send(200, "text/plain", "OK\n");
        return;
      }
    }
    server.send(400, "text/plain", "unknown page\n");
  });

  // Board commands (the bar gadget: radio, vol, alarm, timer); the board answers with JSON or an error line.
  server.on("/settings", HTTP_GET, []() {
    const char *page = board().settingsPage();
    if (!page) {
      server.send(404, "text/plain", "no settings on this board\n");
      return;
    }
    server.send_P(200, "text/html; charset=utf-8", page);
  });

  server.on("/api/settings", HTTP_GET, []() {
    server.send(200, "text/plain; charset=utf-8", board().settingsText());
  });

  server.on("/api/settings", HTTP_POST, []() {
    // A custom header cannot be sent cross-site without a CORS preflight (which this server never approves), so a web
    // page on some other site cannot rewrite the settings through the visitor's browser.
    if (!server.hasHeader("X-Phosphor")) {
      server.send(403, "text/plain", "missing X-Phosphor header\n");
      return;
    }
    String err;
    if (board().applySettings(server.arg("plain"), err)) {
      state.dirty = true;
      server.send(200, "text/plain; charset=utf-8", "OK\n");
    } else {
      server.send(400, "text/plain; charset=utf-8", (err.length() ? err : String("not supported")) + "\n");
    }
  });

  server.on("/cmd", HTTP_POST, []() {
    // Synthetic input must never authorize setup, reset or password display.
    if (state.mode == Mode::Settings && server.arg("name") == "touch") {
      server.send(403, "text/plain", "physical touch required");
      return;
    }
    String reply = board().command(server.arg("name"), server.arg("arg"));
    if (reply.length()) {
      server.send(200, "application/json", reply + "\n");
    } else {
      server.send(400, "text/plain", "unknown command\n");
    }
  });

  server.on("/clock", HTTP_POST, []() {
    state.mode = state.home;
    state.mode_until_ms = 0;
    state.dirty = true;
    server.send(200, "text/plain", "OK\n");
  });

  server.on(
    "/update", HTTP_POST,
    []() {
      if (!ota_authorized) {
        server.send(401, "text/plain", "unauthorized\n");
        return;
      }
      if (Update.hasError()) {
        server.send(500, "text/plain", String(Update.errorString()) + "\n");
        state.dirty = true;
        return;
      }
      restartSoon("OK, restarting\n");
    },
    []() {
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        ota_authorized = authorized();
        if (ota_authorized) {
          board().showNotice("Updating", "Installing new firmware...");
          Update.begin(UPDATE_SIZE_UNKNOWN);
        }
      } else if (up.status == UPLOAD_FILE_WRITE && ota_authorized) {
        Watchdog_Feed();  // a firmware upload keeps loop() inside the handler for many seconds
        Update.write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END && ota_authorized) {
        Update.end(true);
      }
    });

  server.on(
    "/assets", HTTP_POST,
    []() {
      if (!ota_authorized) {
        server.send(401, "text/plain", "unauthorized\n");
        return;
      }
      if (!assets_ok) {
        server.send(500, "text/plain", "asset pack not written (no assets partition, or the pack is invalid)\n");
        state.dirty = true;
        return;
      }
      restartSoon("OK, restarting\n");
    },
    []() {
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        ota_authorized = authorized();
        assets_ok = false;
        if (ota_authorized) {
          board().showNotice("Updating", "Installing pictures...");
          assets_ok = assets::writeBegin();
        }
      } else if (up.status == UPLOAD_FILE_WRITE && ota_authorized) {
        Watchdog_Feed();
        if (assets_ok) assets_ok = assets::write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END && ota_authorized) {
        assets_ok = assets_ok && assets::writeEnd();
      }
    });

  server.on("/name", HTTP_POST, []() {
    if (!authorized()) {
      server.send(401, "text/plain", "unauthorized\n");
      return;
    }
    const char *error = Net_SaveName(server.arg("name").c_str());
    server.send(error ? 400 : 200, "text/plain", error ? error : "Saved. Hostname after restart.");
  });

#ifdef BOARD_TOUCH349
  server.on("/api/device-name", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", state.name);
  });
  server.on("/api/device-name", HTTP_POST, []() {
    if (server.header("X-Phosphor") != "1") {
      server.send(403, "text/plain", "Request denied");
      return;
    }
    const String raw = server.arg("plain");
    char name[32];
    if (raw.length() > 31 || raw.length() != strlen(raw.c_str()) || !normalizeName(raw.c_str(), name)) {
      server.send(400, "text/plain", "Use 1-31 bytes including letters or digits");
      return;
    }
    strcpy(proposal, name);
    proposedAt = millis();
    state.dirty = true;
    server.send(202, "text/plain", proposal);
  });
#endif

  server.on("/wifi-reset", HTTP_POST, []() {
    if (!authorized()) {
      server.send(401, "text/plain", "unauthorized\n");
      return;
    }
    server.send(200, "text/plain", "OK, restarting offline\n");
    delay(300);
    Net_ResetWifi();
  });

  server.onNotFound([]() {
    server.send(404, "text/plain", "not found\n");
  });
}

static void startServices()
{
  MDNS.begin(Net_Hostname());
  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "device", "phosphor");
  configTzTime(activeZone.c_str(), "pool.ntp.org", "time.google.com");
  static bool registered = false;
  if (!registered) { setupRoutes(); registered = true; }
  server.begin();
  services_started = true;
  Diag_Event(DiagEvent::Services);
}

static constexpr uint32_t witness = 0x55544332;
static void persistClock()
{
  lastAttempt = millis();
  retained = board().saveClock(time(nullptr));
  uint32_t old = prefs.getUInt("rtcV2", 0);
  uint32_t desired = retained ? witness : 0;
  if (old != desired && (prefs.putUInt("rtcV2", desired) != 4 ||
                         prefs.getUInt("rtcV2", ~desired) != desired)) retained = false;
  retry = !retained;
  Diag_Event(retained ? DiagEvent::TimeSync : DiagEvent::RtcFail);
  state.dirty = true;
}

bool Clock_Forget()
{
  if (prefs.putUInt("rtcV2", 0) != 4 || prefs.getUInt("rtcV2", witness)) return false;
  maintenance = true;
  retry = retained = false;
  source = Source::Unset;
  state.dirty = true;
  return true;
}

static bool correct(struct timeval tv, Source from)
{
  if (!rtcCalendar::supported(tv.tv_sec) || settimeofday(&tv, nullptr)) return false;
  source = from;
  retained = from == Source::RTC;
  if (!retained) persistClock();
  return true;
}

bool Clock_Manual(time_t utc) { return !maintenance && correct({utc, 0}, Source::Manual); }

static void syncTime()
{
  portENTER_CRITICAL(&clockLock);
  auto tv = pendingTime;
  auto at = sampleAt;
  pendingTime = {};
  portEXIT_CRITICAL(&clockLock);
  if (maintenance) return;
  if (tv.tv_sec) {
    int64_t us = tv.tv_usec + esp_timer_get_time() - at;
    tv.tv_sec += us/1000000;
    tv.tv_usec = us%1000000;
    correct(tv, Source::Network);
  }
  if (retry && Clock_Usable() && millis()-lastAttempt >= 60000) persistClock();
}

static void networkTask(void *)
{
  uint32_t started = millis();
  Diag_Event(DiagEvent::ProvisionStart);
  Diag_Memory(DiagPhase::ProvisionStart);
  worker_ready = Station_Begin(Net_Hostname());
  portal_error = !worker_ready;
  Diag_Event(DiagEvent::ProvisionEnd, millis() - started, Net_Connected());
  Diag_Memory(DiagPhase::ProvisionEnd);
  uint32_t sample = 0;
  for (;;) {
    if (reset_requested.exchange(false)) {
      if (Station_Reset()) ESP.restart();
      reset_failed = true;
    }
    if (setupState.load() == Setup::Requested && !Improv_Busy()) {
      setupState = Setup::Active;
      PortalStop reason = PortalStop::Error;
      if (Net_Status().enabled) {
        char name[32]{};
        reason = Portal_Run(apName().c_str(), name);
        if (reason == PortalStop::Saved) memcpy(saved_setup_name, name, sizeof(name));
      }
      portal_error = reason == PortalStop::Error;
      setupState = Setup::Finished;
      Diag_Memory(DiagPhase::NetworkCleanup);
    }
    if (worker_ready) {
      Improv_Poll();
      Station_Tick(Improv_Busy());
    }
    if (millis() - sample >= 30000) {
      sample = millis();
      Diag_Stack(DiagTask::WifiSetup);
      if (Net_Connected()) Diag_Event(DiagEvent::Rssi, WiFi.RSSI());
    }
    delay(Improv_Busy() ? 10 : 40);
  }
}

void Net_Begin()
{
  prefs.begin("rlcd", false);
  int64_t boot = Rtc_Read();
  if (prefs.getUInt("rtcV2", 0) == witness && boot >= 0) correct({time_t(boot), 0}, Source::RTC);
  Diag_Event(DiagEvent::RtcRead, Clock_Usable(), 0);
  state.name = prefs.getString("name", defaultName());
  bootName = state.name;
  state.home = Mode::Clock;
  state.mode = Mode::Clock;
  state.image = (uint8_t *)ps_calloc(1, board().frameBytes());
  activeZone = prefs.getString("tz", TZ_ISTANBUL);
  // Newlib expects alphabetic names. Preserve the old numeric POSIX suffix.
  if (activeZone.startsWith("<") && activeZone.indexOf('>') > 0)
    activeZone = "LOC" + activeZone.substring(activeZone.indexOf('>')+1);
  setenv("TZ", activeZone.c_str(), 1);
  tzset();

  WiFi.onEvent(diagnosticWifiEvent);
  if (xTaskCreatePinnedToCore(networkTask, "network", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
    Diag_Event(DiagEvent::TaskFailed, int(DiagTask::WifiSetup));
    portal_error = true;
  }
  Diag_Memory(DiagPhase::NetworkStarted);
  state.dirty = true;
}

void Net_Loop()
{
  syncTime();
  static int last_status = -1;
  static uint32_t revision = 0;
  auto network = Net_Status();
  int status = Net_SetupStatus();
  if (last_status != status || revision != network.revision) {
    last_status = status;
    revision = network.revision;
    state.dirty = true;
  }
  if (reset_failed.exchange(false)) board().showNotice("Reset failed", "Check storage");
  Setup phase = setupState.load();
  if (phase == Setup::Requested || phase == Setup::Active) return;
  if (phase == Setup::Finished) {
    setupState = Setup::Idle;
    state.dirty = true;
  }
  if (saved_setup_name[0]) {
    const char *error = Net_SaveName(saved_setup_name);
    saved_setup_name[0] = 0;
    board().showNotice(error ? "Device name" : "Saved", error ? error : "Hostname after restart");
  }

  if (!network.enabled || !Net_Connected()) {
    if (services_started) {
      server.client().stop();
      server.stop();
      MDNS.end();
      services_started = false;
    }
    return;
  }
  if (!services_started) startServices();
  server.handleClient();
}

bool Net_SetupActive()
{
  return setupState.load() != Setup::Idle;
}

int Net_SetupStatus()
{
  if (Net_SetupActive()) {
    if (Portal_Failed()) return 3;
    char key[21];
    bool showing = Portal_Key(key);
    mbedtls_platform_zeroize(key, sizeof(key));
    return showing ? 2 : 1;
  }
  return portal_error ? 4 : 0;
}

void Net_TogglePortal()
{
  if (Net_SetupActive()) {
    Portal_Cancel();
    return;
  }
  auto net = Net_Status();
  if (!worker_ready || !net.enabled || net.result == NetResult::Joining ||
      net.result == NetResult::Scanning || reset_requested) return;
  if (services_started) {
    server.client().stop();
    server.stop();
    MDNS.end();
    services_started = false;
  }
  portal_error = false;
  Portal_Prepare();
  setupState = Setup::Requested;
  state.dirty = true;
}

String Net_SetupApName()
{
  return apName();
}

bool Net_Connected()
{
  return WiFi.status() == WL_CONNECTED;
}

String Net_Ip()
{
  return WiFi.localIP().toString();
}

int Net_Rssi()
{
  return WiFi.RSSI();
}

void Net_ResetWifi()
{
  reset_requested = true;
  Portal_Cancel();
}

const char *Net_Zone() { return activeZone.c_str(); }

bool Net_SetTimezone(const char *rule)
{
  if (activeZone == rule) return true;
  if (!prefs.putString("tz", rule) || prefs.getString("tz", "") != rule || setenv("TZ", rule, 1)) {
    Diag_Event(DiagEvent::ZoneFail);
    return false;
  }
  activeZone = rule;
  tzset();
  state.dirty = true;
  Diag_Event(DiagEvent::Timezone);
  return true;
}
