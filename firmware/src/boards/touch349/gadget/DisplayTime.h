#pragma once

namespace displayTime {
constexpr int hour(int h, bool h24) { return h24 ? h : h % 12 ? h % 12 : 12; }
constexpr const char *suffix(int h, bool h24) { return h24 ? "" : h < 12 ? " AM" : " PM"; }
}
