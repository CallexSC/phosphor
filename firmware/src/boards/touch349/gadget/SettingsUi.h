#pragma once

// The settings page on the device itself, last in the ring: the items on the left, the chosen one's value on the
// right between two big tap zones (left = back, right = next, the value itself = next, or "find me" for the city).
// Everything takes effect at once; a new theme repaints the page you are looking at. Swipe up/down walks the list.
// Help holds the gesture tutorial; Wi-Fi opens the local network manager. About includes the phone settings address.

#include <Arduino.h>

uint8_t SettingsUi_Startup();
void SettingsUi_StartupFallback();
void SettingsUi_LoadSaver();
void SettingsUi_Draw();
void SettingsUi_Tap(int x, int y);
void SettingsUi_Step(int dir);  // +1 = next item, -1 = previous
void SettingsUi_Select(int item, int help_page = 0);  // HTTP /cmd menu: for screenshots
void SettingsUi_Hold();         // long press: on the Wi-Fi view, "change Wi-Fi" (asks to hold again within 5 s)
// Edge dismissal must leave staged location choices and editors intact.
bool SettingsUi_CanReturn();
bool SettingsUi_Modal();
bool SettingsUi_Busy();         // something changes on its own (a lookup, a note): redraw often
void SettingsUi_Tick();         // main loop: discard stale previews and collect explicit IP lookup results

// Auto page: minutes between the ambient pages, 0 = off.
int SettingsUi_CycleMin();

// Holiday lights on the snow page: by the date (Dec 1 - Jan 6), always or never.
bool SettingsUi_Holidays();
void SettingsUi_SetHolidays(int mode);  // 0 = by date, 1 = always, 2 = never
