#if defined(BOARD_TOUCH349) && !defined(PHOSPHOR_NO_AGENDA)
#include "Agenda.h"
#include "Apps.h"
#include "Settings.h"
#include "DisplayTime.h"
#include "Vfd.h"
#include "AgendaData.h"
#include "AgendaPage.h"
#include "../../../core/net.h"
#include <esp_random.h>
#include <lwip/sockets.h>
#include <esp_netif.h>
#include <mbedtls/platform_util.h>
#include <new>
#include <time.h>

namespace agenda {
namespace {
using namespace vfd;
constexpr uint16_t port = 8081;
void closeSocket(int &fd)
{
  if (fd >= 0) close(fd);
  fd = -1;
}

struct Session {
  Store store{};
  bool ready = false, paired = false;
  int listener = -1, client = -1;
  unsigned attempts = 0;
  uint32_t started = 0, last = 0, accepted = 0;
  char host[24]{}, token[17]{}, request[3073]{}, response[5120]{};
  size_t used = 0, sent = 0, length = 0;

  void drop()
  {
    closeSocket(client);
    mbedtls_platform_zeroize(request, sizeof(request));
    mbedtls_platform_zeroize(response, sizeof(response));
    used = sent = length = 0;
  }

  void stop()
  {
    drop();
    closeSocket(listener);
    mbedtls_platform_zeroize(token, sizeof(token));
    paired = false;
    attempts = 0;
  }

  void rotate()
  {
    static constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    esp_fill_random(token, 16);
    for (int i = 0; i < 16; ++i) token[i] = alphabet[uint8_t(token[i]) & 31];
  }

  bool start()
  {
    if (!ready || store.needsConsent || !Net_Connected() || Net_SetupActive()) return false;
    auto sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    struct ifreq iface{};
    esp_netif_ip_info_t ip{};
    if (!sta || esp_netif_get_netif_impl_name(sta, iface.ifr_name) != ESP_OK ||
        esp_netif_get_ip_info(sta, &ip) != ESP_OK || !ip.ip.addr) return false;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = ip.ip.addr;
    snprintf(host, sizeof(host), IPSTR ":%u", IP2STR(&ip.ip), unsigned(port));
    listener = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    if (listener < 0 || setsockopt(listener, SOL_SOCKET, SO_BINDTODEVICE, &iface, sizeof(iface)) ||
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) ||
        fcntl(listener, F_SETFL, O_NONBLOCK) || bind(listener, (sockaddr *)&addr, sizeof(addr)) ||
        listen(listener, 1)) {
      stop();
      return false;
    }
    started = last = millis();
    rotate();
    return true;
  }

  const char *change(char *op)
  {
    if (!strcmp(op, "L")) return store.recovered ? "Recovered previous copy. Verify entries." :
                               store.current.count ? "All appointments" : "No appointments";
    char kind = *op++;
    unsigned index = store.current.count;
    if (kind == 'D' || kind == 'E') {
      if (*op < '0' || *op > '9') return "Invalid row";
      index = *op++ - '0';
      if (*op >= '0' && *op <= '9') index = index*10 + (*op++ - '0');
      if (index >= store.current.count) return "Invalid row";
      if (kind == 'D') return !*op && store.change(index, nullptr) ? "Saved" : "Delete failed";
    } else if (kind != 'A') return "Unknown action";
    if (index >= capacity) return "Agenda full (16)";
    if (*op != '\n' || strlen(op) < 19 || op[17] != '\n' || strlen(op+18) > 38)
      return "Check date, time and title length";
    Item item{};
    memcpy(item.when, op+1, 16);
    strcpy(item.title, op+18);
    const char *result = instant(item.when) < 0 ? "Invalid date or missing/repeated DST hour" :
                         !valid(item) ? "Use a printable ASCII title" :
                         store.change(index, &item) ? "Saved" : "Storage error";
    mbedtls_platform_zeroize(&item, sizeof(item));
    return result;
  }

  void reply(bool html, const char *message)
  {
    static_assert(sizeof(page) + 384 < sizeof(response));
    int n = snprintf(response, sizeof(response),
      "HTTP/1.1 200 OK\r\nConnection: close\r\nCache-Control: no-store\r\n"
      "Referrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\n"
      "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
      "connect-src 'self'; frame-ancestors 'none'; form-action 'none'\r\n"
      "Content-Type: text/%s; charset=utf-8\r\n\r\n%s", html ? "html" : "plain", html ? page : token);
    if (n <= 0 || n >= int(sizeof(response))) return drop();
    length = n;
    if (html) return;
    length += snprintf(response+length, sizeof(response)-length, "\n%s", message);
    for (unsigned i = 0; i < store.current.count; ++i) {
      auto &row = store.current.rows[i];
      length += snprintf(response+length, sizeof(response)-length, "\n%s %s", row.when, row.title);
    }
  }

  void parse(char *end)
  {
    bool get = !strncmp(request, "GET / HTTP/1.1\r\n", 16);
    if (!get && strncmp(request, "POST /agenda HTTP/1.1\r\n", 23)) return drop();
    char origin[40];
    snprintf(origin, sizeof(origin), "http://%s", host);
    bool gotHost = false, gotOrigin = false;
    int bytes = -1;
    for (char *p = strstr(request, "\r\n")+2; p < end; ) {
      char *eol = strstr(p, "\r\n");
      if (!eol || eol > end || *p == ' ' || *p == '\t') return drop();
      *eol = 0;
      if (!strncasecmp(p, "Host: ", 6)) {
        if (gotHost || strcmp(p+6, host)) return drop();
        gotHost = true;
      } else if (!strncasecmp(p, "Origin: ", 8)) {
        if (gotOrigin || strcmp(p+8, origin)) return drop();
        gotOrigin = true;
      } else if (!strncasecmp(p, "Content-Length: ", 16)) {
        char *tail;
        long value = strtol(p+16, &tail, 10);
        if (bytes >= 0 || value < 1 || value > 96 || *tail) return drop();
        bytes = value;
      } else if (!strncasecmp(p, "Transfer-Encoding:", 18)) return drop();
      *eol = '\r';
      p = eol+2;
    }
    if (!gotHost) return drop();
    if (get) return reply(true, nullptr);
    if (!gotOrigin || bytes < 18) return drop();
    char *body = end+4;
    int received = request+used-body;
    if (received < bytes) return;
    if (received != bytes || body[16] != '\n') return drop();
    unsigned diff = 0;
    for (int i = 0; i < 16; ++i) diff |= uint8_t(body[i] ^ token[i]);
    if (diff || (!paired && strcmp(body+17, "L"))) {
      if (++attempts >= 5) return stop();
      return drop();
    }
    if (!strcmp(body+17, "X")) {
      // Revoke first. The client treats a lost acknowledgement as unconfirmed.
      closeSocket(listener);
      paired = false;
      mbedtls_platform_zeroize(token, sizeof(token));
      static constexpr char ack[] = "HTTP/1.1 204 No Content\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
      send(client, ack, sizeof(ack)-1, MSG_DONTWAIT);
      return stop();
    }
    paired = true;
    last = millis();
    rotate();
    reply(false, change(body+17));
  }

  void poll()
  {
    if (listener < 0) return;
    uint32_t now = millis();
    if (!Net_Connected() || Net_SetupActive() || now-started >= 600000 || now-last >= 120000) return stop();
    if (client < 0) {
      client = accept(listener, nullptr, nullptr);
      if (client < 0) return;
      accepted = now;
      if (fcntl(client, F_SETFL, O_NONBLOCK)) return drop();
    }
    if (now-accepted >= 4000) return drop();
    if (length) {
      int n = send(client, response+sent, length-sent, MSG_DONTWAIT);
      if (n < 0 && errno == EAGAIN) return;
      if (n <= 0 || (sent += n) == length) drop();
      return;
    }
    if (used == sizeof(request)-1) return drop();
    int n = recv(client, request+used, sizeof(request)-1-used, MSG_DONTWAIT);
    if (n < 0 && errno == EAGAIN) return;
    if (n <= 0 || memchr(request+used, 0, n)) return drop();
    used += n;
    char *end = strstr(request, "\r\n\r\n");
    if (end) parse(end);
  }
};

Session *session;
bool failed;
unsigned selection;
unsigned displayed = capacity;
uint32_t displayedGeneration;
uint32_t started;
uint32_t redraw = 1000;

// The scheduler polls interval() relative to the last frame. Compute the
// next delay once per draw so it cannot shrink while the frame is held.
int titleOffset(uint32_t now, int overflow)
{
  redraw = 1000;
  if (overflow <= 0) return 0;
  constexpr uint32_t hold = 2000, step = 40;
  uint32_t cycle = 2*hold + overflow*step;
  uint32_t t = (now-started) % cycle;
  if (t < hold) {
    redraw = min(redraw, hold-t);
    return 0;
  }
  if (t >= cycle-hold) {
    redraw = min(redraw, cycle-t);
    return overflow;
  }
  redraw = min(uint32_t(80), cycle-hold-t);
  return (t-hold)/step;
}
void enter()
{
  failed = false;
  selection = 0;
  redraw = 1000;
  displayed = capacity;
  void *p = ps_malloc(sizeof(Session));
  if (p) {
    session = new(p) Session{};
    session->ready = settings::mounted() && session->store.open();
  }
}
void leave()
{
  if (!session) return;
  session->stop();
  session->~Session();
  mbedtls_platform_zeroize(session, sizeof(Session));
  free(session);
  session = nullptr;
}
void tick() { if (session) session->poll(); }
uint32_t interval()
{
  if (session && session->listener >= 0) return 250;
  return redraw;
}
void icon(int x, int y, uint16_t color)
{
  frame(x, y+5, 48, 40, color);
  for (int i = 0; i < 3; ++i) rect(x+8, y+14+9*i, 32, 3, color);
}
struct Button {
  int x, w;
  bool hit(int tx, int ty) const { return tx >= x && tx < x+w && ty >= 112 && ty < 158; }
  void draw(const char *s, bool active) const
  {
    frame(x, 112, w, 46, active ? LIT : DIM);
    text(s, x+(w-textWidth(s, 2))/2, 128, 2, active ? LIT_INK : DIM_INK);
  }
};
constexpr Button prev{20, 118}, next{146, 118}, edit{272, 348};

int64_t utcNow()
{
  int64_t now = time(nullptr);
  return Clock_Usable() && now >= 1704067200LL && now < 4102444800LL ? now : -1;
}

void upcoming(const DateTime &today)
{
  auto &book = session->store.current;
  int64_t now = utcNow();
  bool conflict;
  unsigned first = firstVisible(book, now, &conflict);
  unsigned count = book.count - first;
  if (selection < first || selection >= book.count) selection = first;

  char line[48];
  text(L("AGENDA","AJANDA"), 20, 9, 2, LIT_INK);
  if (session->store.recovered) text(L("RECOVERED","KURTARILDI"), 118, 9, 2, HOT_INK);
  if (now < 0) text(L("CLOCK UNVERIFIED","SAAT BELİRSİZ"), 340, 9, 2, HOT_INK);
  else {
    snprintf(line, sizeof(line), "%04d-%02d-%02d", today.year, today.month, today.day);
    text(line, 618-textWidth(line,2), 9, 2, LIT_INK);
  }
  rect(20, 26, 600, 1, DIM);
  if (count) {
    auto &item = book.rows[selection];
    bool h24 = settings::h24();
    auto hour = [](const Item &row) { return (row.when[11]-'0')*10 + row.when[12]-'0'; };
    int h = hour(item);
    snprintf(line, sizeof(line), "%02d:%.2s%s", displayTime::hour(h,h24),
             item.when+14, displayTime::suffix(h,h24));
    text(line, 20, 29, 3, HOT_INK);
    snprintf(line, sizeof(line), "%s%.10s", instant(item.when)<0 ? "! " : "", item.when);
    text(line, 190, 33, 2, LIT_INK);
    snprintf(line, sizeof(line), "%s %u/%u", now < 0 ? L("SAVED","KAYIT") :
             selection == first ? L("NEXT","İLK") : L("ITEM","SIRA"), selection-first+1, count);
    text(line, 618-textWidth(line,2), 33, 2, LIT_INK);

    if (displayed != selection || displayedGeneration != book.generation) {
      displayedGeneration = book.generation;
      displayed = selection;
      started = millis();
    }
    int offset = titleOffset(millis(), textWidth(item.title,3)-592);
    rect(18, 54, 604, 30, LIT);
    clip(24, 54, 616, 84);
    text(item.title, 24-offset, 59, 3, Ink{BG});
    noClip();

    if (conflict) text(L("CHECK LOCAL TIMES","YEREL SAATLERİ KONTROL ET"), 20, 90, 2, HOT_INK);
    else if (selection+1 < book.count) {
      auto &following = book.rows[selection+1];
      h = hour(following);
      snprintf(line, sizeof(line), "> %.10s %02d:%.2s%s", following.when,
               displayTime::hour(h,h24), following.when+14, displayTime::suffix(h,h24));
      int x = text(line, 20, 90, 2, DIM_INK) + 10;
      clip(x, 86, 620, 110);
      text(following.title, x, 90, 2, LIT_INK);
      noClip();
    }
  } else {
    displayed = capacity;
    text(book.count ? L("NO UPCOMING APPOINTMENTS","YAKLAŞAN RANDEVU YOK") :
                      L("NO APPOINTMENTS","RANDEVU YOK"), 20, 57, 3, LIT_INK);
  }
  mbedtls_platform_zeroize(line, sizeof(line));
  prev.draw(L("PREV","ÖNCE"), selection > first);
  next.draw(L("NEXT","SONRA"), selection+1 < book.count);
  edit.draw(failed ? L("CHECK WI-FI / RETRY","WI-FI / TEKRAR DENE") : L("EDIT / TRUSTED LAN","DÜZENLE / GÜVENİLİR AĞ"), true);
}

void draw(const DateTime &today)
{
  clear();
  redraw = 1000;
  if (!session || !session->ready || session->listener >= 0 || session->store.needsConsent) {
    displayed = capacity;
  }
  if (session && session->ready && session->store.needsConsent) {
    text(L("AGENDA / ONE COPY LEFT","AJANDA / TEK KOPYA"), 24, 16, 2, HOT_INK);
    text(L("DELETED ITEMS MAY RETURN","SİLİNENLER GERİ GELEBİLİR"), 24, 52, 2, LIT_INK);
    text(L("SWIPE TO EXIT","ÇIKMAK İÇİN KAYDIR"), 24, 84, 2, DIM_INK);
    edit.draw(L("HOLD TO VIEW COPY","GÖRMEK İÇİN BASILI TUT"), true);
    return;
  }
  if (session && session->ready && session->listener < 0) return upcoming(today);
  text(L("AGENDA","AJANDA"), 24, 16, 3, LIT_INK);
  if (!session || !session->ready) {
    text(L("STORAGE UNAVAILABLE","DEPOLAMA YOK"), 24, 76, 2, HOT_INK);
  } else if (session->listener >= 0) {
    text(session->host, 24, 54, 2, LIT_INK);
    text(session->paired ? L("CONNECTED","BAĞLANDI") : session->token, 24, 87, 3, HOT_INK);
    text(L("TAP TO END EDITING","BİTİRMEK İÇİN DOKUN"), 24, 130, 2, DIM_INK);
  }
}
bool gesture(Gesture g, int x, int y)
{
  if (session && session->ready && session->store.needsConsent) {
    if (g == Gesture::LongPress && edit.hit(x,y)) session->store.needsConsent = false;
    return true;
  }
  if (g == Gesture::Tap && session && session->ready) {
    if (session->listener >= 0) session->stop();
    else if (edit.hit(x,y)) {
      selection = 0;
      failed = !session->start();
    } else if (prev.hit(x,y)) g = Gesture::SwipeDown;
    else if (next.hit(x,y)) g = Gesture::SwipeUp;
  }
  if (session && session->ready && session->listener < 0) {
    auto &book = session->store.current;
    bool conflict;
    unsigned first = firstVisible(book, utcNow(), &conflict);
    // Ignore input for a row that expired since the last frame.
    if (selection < first || selection >= book.count || displayed != selection ||
        displayedGeneration != book.generation) return true;
    if (g == Gesture::Tap && !conflict && x >= 20 && x < 620 && y >= 85 && y < 110)
      g = Gesture::SwipeUp;
    if (g == Gesture::SwipeDown && selection > first) --selection;
    if (g == Gesture::SwipeUp && selection+1 < book.count) ++selection;
  }
  return true;
}
}
}
const App APP_AGENDA = {"agenda", "AGENDA", "AJANDA", agenda::icon, false, false,
                        agenda::enter, agenda::leave, agenda::draw, agenda::gesture, agenda::tick, agenda::interval};
#endif
