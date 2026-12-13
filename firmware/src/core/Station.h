#pragma once
#include <Arduino.h>
#include <mbedtls/platform_util.h>

struct Credential {
  char ssid[33] = {};
  char password[64] = {};
  void clear() { mbedtls_platform_zeroize(this, sizeof(*this)); }
  ~Credential() { clear(); }
};

// Network task only. The driver never owns durable candidate state.
bool Station_Begin(const char *hostname);
bool Station_Reset();
bool Station_Retry();
bool Station_Try(const Credential &entry);
int Station_Result();  // 0 pending, 1 saved, -1 failed
void Station_Cancel();
