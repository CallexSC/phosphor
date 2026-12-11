#pragma once

#include <Arduino.h>

// Starts background provisioning; never waits for a Wi-Fi connection.
void Net_Begin(bool force_portal);
void Net_Loop();
bool Net_Connected();
// Captive portal status and SSID for the local Wi-Fi settings page.
bool Net_SetupActive();
String Net_SetupApName();
String Net_Ip();
int Net_Rssi();
// Forgets Wi-Fi credentials and restarts into the setup portal.
void Net_ResetWifi();
// POSIX TZ string, e.g. "<+03>-3"; kept in NVS for the next boot, the RTC is resynced.
void Net_SetTimezone(const char *posix_tz);
