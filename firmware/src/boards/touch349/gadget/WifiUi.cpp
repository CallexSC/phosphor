#ifdef BOARD_TOUCH349
#include "WifiUi.h"
#include "TouchKeys.h"
#include "../U8g2Canvas.h"
#include "../../../core/Station.h"
#include "../../../core/net.h"
#include "../../../core/state.h"
#include "Vfd.h"

namespace wifiui {
namespace {
using namespace vfd;
enum class Screen { Closed, Home, Saved, Scan, Profile, DeviceName, SSID, Password, Delete, Erase, Wait };
Screen screen = Screen::Closed;
U8g2Canvas *page;
U8G2 *font;
Credential draft;
int offset, editing = -1;
uint8_t priority = 5, layout;
bool automatic = true, reveal, requireKey;
uint32_t touched, submitted;
const char *message;
constexpr int rows = 4;
void wipe()
{
  draft.clear();
  layout = 0;
  reveal = false;
  requireKey = false;
}

void label(const char *s, int x, int y, int w, bool center = true)
{
  font->setClipWindow(x, y, x + w, y + 30);
  int dx = center ? max(0, (w - int(font->getUTF8Width(s))) / 2) : 0;
  font->drawUTF8(x + dx, y + 21, s);
  font->setMaxClipWindow();
}

void button(int x, int y, int w, int h, const char *s, bool accent = false)
{
  frame(x + 2, y + 2, w - 4, h - 4, accent ? HOT : DIM);
  label(s, x + 5, y + (h - 30) / 2, w - 10);
}

const char *resultText(NetResult result)
{
  switch (result) {
    case NetResult::Joining: return "Connecting...";
    case NetResult::Scanning: return "Scanning...";
    case NetResult::Failed: return "Join failed. Check signal and password.";
    case NetResult::ScanFailed: return "Scan failed. Try again.";
    case NetResult::Full: return "16 saved. Delete a network first.";
    case NetResult::Invalid: return "Check name, duplicate or password.";
    case NetResult::Storage: return "Storage error. Check saved networks.";
    case NetResult::Saved: return "Saved";
    case NetResult::Connected: return "Connected";
    case NetResult::Removed: return "Removed";
    case NetResult::Busy: return "Busy. Try again.";
    default: return "";
  }
}

int slotAt(int row)
{
  for (int i = 0; i < PROFILE_LIMIT; ++i)
    if (Net_Profile(i).ssid[0] && row-- == 0) return i;
  return -1;
}

void submit(NetAction action, const Credential *entry = nullptr)
{
  auto n = Net_Status();
  if (!Net_Submit(action, editing, entry, priority, automatic)) {
    message = "Busy. Try again.";
    return;
  }
  wipe();
  submitted = n.revision;
  screen = Screen::Wait;
}

void keyGrid(int layer)
{
  for (int i = 0; i < 33; ++i) {
    char glyph[] = {touchKeys::keys[layer][i], 0};
    button(1 + i % 11 * 58, 32 + i / 11 * 34, 58, 34, glyph);
  }
}
void keyboard()
{
  const bool naming = screen == Screen::DeviceName;
  bool pass = screen == Screen::Password;
  const char *s = pass ? draft.password : draft.ssid;
  int len = strlen(s);
  char title[32], mask[64]{};
  snprintf(title, sizeof(title), "%s %d/%d", pass ? "Key" : naming ? "Name" : "SSID", len, pass ? 63 : naming ? 31 : 32);
  label(title, 8, 1, 100, false);
  if (pass && !reveal) {
    memset(mask, '*', len);
    s = mask;
  }
  if (!len && pass) s = requireKey ? draft.ssid : "Empty for open Wi-Fi";
  while (*s && font->getUTF8Width(s) > 370) {
    ++s;
    while ((uint8_t(*s) & 0xc0) == 0x80) ++s;
  }
  label(s, 112, 1, 374, false);
  button(490, 0, 150, 32, pass ? (reveal ? "Hide" : "Show") : "Cancel", true);
  keyGrid(layout);
  const char *actions[] = {"Cancel", layout == 1 ? "abc" : "ABC", "123", "#+=", "Space", "Del",
                           pass ? "Join" : naming ? "Save" : "Next"};
  for (int i = 0; i < 7; ++i) button(i * 91, 134, 91, 38, actions[i], i == 6);
}

void type(int x, int y)
{
  const bool naming = screen == Screen::DeviceName;
  bool pass = screen == Screen::Password;
  char *s = pass ? draft.password : draft.ssid;
  int len = strlen(s), limit = pass ? 63 : naming ? 31 : 32;
  if (y < 32) {
    if (x >= 490) {
      if (pass) reveal = !reveal;
      else if (naming) close();
      else open();
    }
    return;
  }
  char ch = 0;
  if (y < 134) {
    if (x < 1 || x >= 639) return;
    ch = touchKeys::at(layout, x, y);
  } else {
    switch (x / 91) {
      case 0: if (naming) close(); else open(); return;
      case 1: layout = layout == 1 ? 0 : 1; return;
      case 2: layout = 2; return;
      case 3: layout = 3; return;
      case 4: ch = ' '; break;
      case 5:
        while (len) {
          uint8_t c = s[--len];
          s[len] = 0;
          if ((c & 0xc0) != 0x80) break;
        }
        return;
      case 6:
        if (naming) {
          message = Net_SaveName(s);
          if (!message) close();
          return;
        }
        if (!pass && len) { screen = Screen::Password; layout = 0; }
        else if (!pass) message = "Enter a network name";
        else if (requireKey && !len) message = "Password required";
        else if (len && len < 8) message = "Use 8-63 bytes or leave empty";
        else submit(NetAction::Save, &draft);
        return;
      default: return;
    }
  }
  if (ch && len < limit) s[len] = ch;
  else if (len == limit) message = "Maximum length reached";
}

void list(const NetworkStatus &n)
{
  bool saved = screen == Screen::Saved;
  int count = saved ? n.count : n.found;
  char title[50];
  snprintf(title, sizeof(title), "%s %d / %d", saved ? "Saved" : "Nearby", count ? offset + 1 : 0, count);
  button(0, 0, 85, 36, "Back");
  label(title, 88, 3, 160);
  button(250, 0, 100, 36, saved ? "Erase all" : "Manual", true);
  if (!saved) button(350, 0, 100, 36, "Rescan");
  button(450, 0, 95, 36, "Prev");
  button(545, 0, 95, 36, "Next");
  if (!saved && n.result == NetResult::Scanning) { label("Scanning...", 0, 82, W); return; }
  if (!count) {
    label(saved ? "No saved networks" : n.result == NetResult::ScanFailed ?
          "Scan failed. Tap Rescan." : "No results. Try Manual or Rescan.", 0, 82, W);
  }
  for (int row = 0; row < rows && offset + row < count; ++row) {
    int y = 36 + row * 34;
    char detail[48];
    rect(8, y, W - 16, 1, DIM);
    if (saved) {
      int i = slotAt(offset + row);
      auto p = Net_Profile(i);
      label(p.ssid, 10, y + 2, 354, false);
      snprintf(detail, sizeof(detail), "%s   P%d   %s", i == n.active ? "Connected" :
               p.visible ? "In range" : "Saved", p.priority, p.automatic ? "Auto" : "Manual");
    } else {
      auto ap = Net_Nearby(offset + row);
      label(ap.ssid, 10, y + 2, 354, false);
      snprintf(detail, sizeof(detail), "%d dBm   %s", ap.rssi, ap.secure ? "Secured" : "Open");
    }
    label(detail, 370, y + 2, 260);
  }
}
}

void begin(U8g2Canvas &canvas) { page = &canvas; }
bool active() { return screen != Screen::Closed; }
void close() { wipe(); screen = Screen::Closed; message = nullptr; }
void editName(const char *name)
{
  close();
  snprintf(draft.ssid, sizeof(draft.ssid), "%.31s", name);
  screen = Screen::DeviceName;
  touched = millis();
}

void open()
{
  wipe();
  screen = Screen::Home;
  offset = 0;
  editing = -1;
  priority = 5;
  automatic = true;
  message = nullptr;
  touched = millis();
}

void tick(bool visible)
{
  if (!active()) return;
  if (!visible || millis() - touched >= 120000) {
    close();
    state.dirty = true;
    return;
  }
  if (message && millis() - touched >= 3000) { message = nullptr; state.dirty = true; }
  auto n = Net_Status();
  if (screen == Screen::Wait && millis() - touched > 24000) {
    open();
    message = "Check connection and try again";
    state.dirty = true;
  }
  if (screen == Screen::Wait && n.revision != submitted &&
      n.result != NetResult::Joining && n.result != NetResult::Scanning) {
    open();
    message = resultText(n.result);
    state.dirty = true;
  }
}

static void beginLabels()
{
  font = page->u8g2();
  font->clearBuffer();
  font->setFontMode(1);
  font->setDrawColor(1);
  font->setFont(u8g2_font_helvB12_te);
}
static void finishLabels()
{
  page->paint(canvas(), LIT);
  font->setFontMode(0);
  font->clearBuffer();
}

// Share the canvas and glyphs only. No Wi-Fi credentials or input state.
void drawTitleKeys(const char *title, int layer, const char *const *actions)
{
  if (!page) return;
  beginLabels();
  char count[12];
  snprintf(count, sizeof(count), "%u/38", unsigned(strlen(title)));
  label(count, 8, 0, 76, false);
  while (*title && font->getUTF8Width(title) > 540) ++title;
  label(title, 88, 0, 548, false);
  keyGrid(layer);
  for (int i = 0; i < 7; ++i) button(i * 91, 134, 91, 38, actions[i], i == 6);
  finishLabels();
}

void draw()
{
  clear();
  if (!page) return;
  beginLabels();
  auto n = Net_Status();
  if (screen == Screen::Home) {
    button(0, 0, 84, 40, "Back");
    char status[96];
    auto p = Net_Profile(n.active);
    if (p.ssid[0] && Net_Connected())
      snprintf(status, sizeof(status), "%s    %d dBm", p.ssid, Net_Rssi());
    else snprintf(status, sizeof(status), "%s", !n.enabled ? "Wi-Fi off" : n.paused ?
                  "Disconnected" : "Offline");
    const char *notice = n.result == NetResult::Storage ? resultText(n.result) : status;
    label(message && *message ? message : notice, 90, 5, 422);
    button(514, 0, 126, 40, n.enabled ? "Turn off" : "Turn on", true);
    char saved[30];
    snprintf(saved, sizeof(saved), "Saved   %d / 16", n.count);
    button(0, 44, 320, 63, saved);
    button(320, 44, 320, 63, "Add network", true);
    button(0, 107, 320, 63, n.paused ? "Resume automatic" : "Disconnect");
    button(320, 107, 320, 63, "Phone setup AP");
  } else if (screen == Screen::Scan || screen == Screen::Saved) list(n);
  else if (screen == Screen::Profile) {
    button(0, 0, 90, 44, "Back");
    auto p = Net_Profile(editing);
    label(p.ssid, 94, 6, 422);
    button(520, 0, 120, 44, "Delete", true);
    char rank[32];
    snprintf(rank, sizeof(rank), "Priority %d  +", priority);
    button(0, 46, 210, 62, rank);
    button(210, 46, 220, 62, automatic ? "Auto on" : "Auto off");
    button(430, 46, 210, 62, "Save policy", true);
    button(0, 109, 320, 62, "Edit name / key");
    button(320, 109, 320, 62, "Connect", true);
  } else if (screen == Screen::DeviceName || screen == Screen::SSID || screen == Screen::Password) keyboard();
  else if (screen == Screen::Wait) {
    label(n.revision == submitted ? "Working..." : resultText(n.result), 0, 34, W);
    button(200, 94, 240, 60, "Cancel");
  } else {
    label(screen == Screen::Erase ? "Forget ALL networks?" : "Forget this network?", 0, 28, W);
    button(30, 90, 280, 62, "No");
    button(330, 90, 280, 62, "Yes", true);
  }
  if (screen != Screen::Home && message && *message) {
    font->setDrawColor(0);
    font->drawBox(0, 0, 480, 31);
    font->setDrawColor(1);
    label(message, 4, 0, 470);
  }
  finishLabels();
}

void step(int direction)
{
  auto n = Net_Status();
  int count = screen == Screen::Saved ? n.count : n.found;
  if (screen == Screen::Scan || screen == Screen::Saved)
    offset = constrain(offset + direction * rows, 0, max(0, (count - 1) / rows * rows));
  touched = millis();
}

void tap(int x, int y)
{
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  touched = millis();
  message = nullptr;
  auto n = Net_Status();
  if (screen == Screen::DeviceName || screen == Screen::SSID || screen == Screen::Password) return type(x, y);
  if (screen == Screen::Wait) {
    if (y >= 94 && x >= 200 && x < 440) {
      if (Net_Submit(NetAction::Cancel)) open();
      else message = "Busy. Try again.";
    }
    return;
  }
  if (screen == Screen::Home) {
    if (y < 44) {
      if (x < 84) close();
      else if (x >= 514) submit(n.enabled ? NetAction::Disable : NetAction::Enable);
    } else if (x < 320 && y < 107) { screen = Screen::Saved; offset = 0; }
    else if (!n.enabled) message = "Turn on Wi-Fi first";
    else if (y < 107) {
      if (Net_Submit(NetAction::Scan)) { screen = Screen::Scan; offset = 0; }
      else message = "Busy. Try again.";
    } else if (x < 320) submit(n.paused ? NetAction::Enable : NetAction::Disconnect);
    else {
      Net_TogglePortal();
      if (Net_SetupActive()) close();
      else message = "Busy. Try again.";
    }
  } else if (screen == Screen::Saved || screen == Screen::Scan) {
    bool saved = screen == Screen::Saved;
    if (y < 36) {
      if (x < 85) open();
      else if (x >= 545) step(1);
      else if (x >= 450) step(-1);
      else if (x >= 350 && !saved) { offset = 0; Net_Submit(NetAction::Scan); }
      else if (x >= 250 && x < 350) screen = saved ? Screen::Erase : Screen::SSID;
      return;
    }
    int row = offset + (y - 36) / 34;
    if (saved) {
      editing = slotAt(row);
      if (editing < 0) return;
      auto p = Net_Profile(editing);
      priority = p.priority;
      automatic = p.automatic;
      screen = Screen::Profile;
    } else if (row < n.found && n.result != NetResult::Scanning) {
      auto ap = Net_Nearby(row);
      requireKey = ap.secure;
      memcpy(draft.ssid, ap.ssid, sizeof(draft.ssid));
      screen = Screen::Password;
    }
  } else if (screen == Screen::Profile) {
    if (y < 46) {
      if (x < 90) screen = Screen::Saved;
      else if (x >= 520) screen = Screen::Delete;
    } else if (y < 109) {
      if (x < 210) priority = (priority + 1) % 10;
      else if (x < 430) automatic = !automatic;
      else submit(NetAction::Policy);
    } else if (!n.enabled) message = "Turn on Wi-Fi first";
    else if (x < 320) {
      auto p = Net_Profile(editing);
      memcpy(draft.ssid, p.ssid, sizeof(draft.ssid));
      screen = Screen::SSID;
    } else submit(NetAction::Select);
  } else if (y >= 90 && y < 152) {
    if (x >= 30 && x < 310) screen = screen == Screen::Erase ? Screen::Saved : Screen::Profile;
    else if (x >= 330 && x < 610) submit(screen == Screen::Erase ? NetAction::Erase : NetAction::Remove);
  }
}
}
#endif
