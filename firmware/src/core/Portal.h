#pragma once
#include <Arduino.h>

enum class PortalStop { Saved, Cancel, Idle, Limit, Error, Usb };
PortalStop Portal_Run(const char *ssid, char name[32]);
void Portal_Cancel();
void Portal_Prepare();
bool Portal_Key(char key[21]);
bool Portal_Failed();
