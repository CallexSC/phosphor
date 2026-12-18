#pragma once

#include <Arduino.h>

// Starts background provisioning; never waits for a Wi-Fi connection.
void Net_Begin();
const char *Net_Hostname();
const char *Net_NameProposal();
const char *Net_SaveName(const char *raw); // null on success, otherwise a UI error
void Net_Loop();
bool Net_Connected();
bool Clock_Usable();
bool Clock_Manual(time_t utc);
bool Clock_Forget();
const char *Clock_Status();
bool Net_ClockSynced();  // SNTP has actually set UTC during this boot
// Captive portal status and SSID for the local Wi-Fi settings page.
bool Net_SetupActive();
void Net_TogglePortal();
int Net_SetupStatus(); // idle, starting, active, join failed, unavailable
String Net_SetupApName();
String Net_Ip();
int Net_Rssi();
// Forgets Wi-Fi credentials and restarts offline.
void Net_ResetWifi();
const char *Net_Zone();
bool Net_SetTimezone(const char *posix_tz);
