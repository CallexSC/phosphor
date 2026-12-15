#pragma once
#include <esp_efuse.h>
#include <esp_hmac.h>
#include <nvs_flash.h>

// Only called once on the network worker, before any protected namespace
// opens. Enrollment is external. Never repair, erase or create a missing seal.
namespace protectedStore {
constexpr char label[] = "secure_nvs";
constexpr int keyId = PHOSPHOR_HMAC_ID;
static_assert(keyId >= 0 && keyId <= 5);

struct Material {
  nvs_sec_cfg_t config{};
  uint8_t expected[32]{}, actual[32]{};
  ~Material() { mbedtls_platform_zeroize(this, sizeof(*this)); }
};

inline bool derive(const char *domain, uint8_t *out)
{
  return esp_hmac_calculate(hmac_key_id_t(keyId), domain, strlen(domain), out) == ESP_OK;
}

inline bool open(nvs_handle_t &result)
{
  const auto *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, label);
  const auto block = esp_efuse_block_t(EFUSE_BLK_KEY0 + keyId);
  if (!part || part->address != 0xff0000 || part->size != 65536 || part->encrypted ||
      esp_efuse_key_block_unused(block) ||
      esp_efuse_get_key_purpose(block) != ESP_EFUSE_KEY_PURPOSE_HMAC_UP ||
      !esp_efuse_get_key_dis_read(block) || !esp_efuse_get_key_dis_write(block) ||
      !esp_efuse_get_keypurpose_dis_write(block)) return false;

  // Refuse an already mounted store, including an ordinary initialization.
  nvs_stats_t stats{};
  if (nvs_get_stats(label, &stats) != ESP_ERR_NVS_NOT_INITIALIZED) return false;
  nvs_handle_t h{};
  esp_err_t legacy = nvs_open("phos-net", NVS_READONLY, &h);
  if (legacy == ESP_OK) nvs_close(h);
  if (legacy != ESP_ERR_NVS_NOT_FOUND) return false;

  Material m;
  if (!derive("Phosphor/v1/check", m.expected) ||
      nvs_open("phos-enroll", NVS_READONLY, &h) != ESP_OK) return false;
  size_t len = sizeof(m.actual);
  bool ok = nvs_get_blob(h, "check", m.actual, &len) == ESP_OK &&
            len == sizeof(m.actual) && !memcmp(m.expected, m.actual, len);
  nvs_close(h);
  if (!ok || !derive("Phosphor/v1/data", m.config.eky) ||
      !derive("Phosphor/v1/tweak", m.config.tky) ||
      !memcmp(m.config.eky, m.config.tky, 32) ||
      nvs_flash_secure_init_partition(label, &m.config) != ESP_OK) return false;

  // This worker owns the newly initialized partition exclusively. Publish
  // a handle only after both validation and writable open succeed.
  if (nvs_open_from_partition(label, "phos-net", NVS_READONLY, &h) == ESP_OK) {
    uint8_t schema{};
    ok = nvs_get_u8(h, "schema", &schema) == ESP_OK && schema == 1;
    nvs_close(h);
    if (ok && nvs_open_from_partition(label, "phos-net", NVS_READWRITE, &h) == ESP_OK) {
      result = h;
      return true;
    }
  }
  // Best effort only. Station stays offline until reboot even if deinit
  // fails. Never erase, retry initialization or open a fallback namespace.
  (void)nvs_flash_deinit_partition(label);
  return false;
}
}
