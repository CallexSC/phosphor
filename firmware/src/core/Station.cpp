#include "Station.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include "Diagnostics.h"

namespace {
// Temporary development backend. Use disposable credentials only.
Preferences store;
Credential saved, candidate;
uint32_t started;
bool ready;

bool commitEntry(const Credential &entry)
{
  return store.putBytes("station", &entry, sizeof(entry)) == sizeof(entry);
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
  bool ok = esp_wifi_set_config(WIFI_IF_STA, &cfg) == ESP_OK && esp_wifi_connect() == ESP_OK;
  mbedtls_platform_zeroize(&cfg, sizeof(cfg));
  return ok;
}
}

bool Station_Begin(const char *hostname)
{
  WiFi.persistent(false);
  WiFi.setHostname(hostname);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA) || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
      !store.begin("phos-net", false)) return false;
  if (store.isKey("station")) {
    if (store.getBytes("station", &saved, sizeof(saved)) != sizeof(saved) ||
        saved.ssid[32] || saved.password[63]) {
      saved.clear();
      return false;
    }
  }
  // Import the driver's legacy config before clearing it. A committed
  // record wins if power failed between the two operations.
  wifi_config_t legacy{};
  bool ok = esp_wifi_get_config(WIFI_IF_STA, &legacy) == ESP_OK;
  if (ok && legacy.sta.ssid[0]) {
    if (!saved.ssid[0]) {
      memcpy(saved.ssid, legacy.sta.ssid, 32);
      memcpy(saved.password, legacy.sta.password, 63);
      ok = !legacy.sta.password[63] && commitEntry(saved);
    }
    if (ok) ok = esp_wifi_restore() == ESP_OK && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK;
  }
  mbedtls_platform_zeroize(&legacy, sizeof(legacy));
  ready = ok;
  return ok;
}

bool Station_Reset()
{
  esp_wifi_disconnect();
  return esp_wifi_restore() == ESP_OK && store.clear();
}

bool Station_Retry() { return ready && connectEntry(saved); }

bool Station_Try(const Credential &entry)
{
  if (!ready || candidate.ssid[0] || !entry.ssid[0] || (entry.password[0] && strlen(entry.password) < 8)) return false;
  candidate = entry;
  started = millis();
  if (connectEntry(candidate)) return true;
  Station_Cancel();
  return false;
}

void Station_Cancel()
{
  if (!candidate.ssid[0]) return;
  candidate.clear();
  esp_wifi_disconnect();
  if (!Station_Retry()) {
    wifi_config_t empty{};
    esp_wifi_set_config(WIFI_IF_STA, &empty);
  }
}

int Station_Result()
{
  if (!candidate.ssid[0]) return -1;
  wifi_ap_record_t ap{};
  if (WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP()) &&
      esp_wifi_sta_get_ap_info(&ap) == ESP_OK && !strcmp((char *)ap.ssid, candidate.ssid)) {
    if (commitEntry(candidate)) {
      saved = candidate;
      candidate.clear();
      return 1;
    }
  } else if (millis() - started < 20000) return 0;
  Station_Cancel();
  return -1;
}
