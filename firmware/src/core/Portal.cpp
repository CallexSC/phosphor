#include "Portal.h"
#include "Station.h"
#include "Diagnostics.h"
#include "Improv.h"
#include <atomic>
#include <esp_wifi.h>
#include <esp_random.h>
#include <esp_netif.h>
#include <lwip/sockets.h>

namespace {
constexpr uint32_t idleMs = 300000, limitMs = 900000;
constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
static_assert(sizeof(alphabet) == 33);
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
char key[21];
std::atomic<bool> cancel{false}, failed{false};

void randomText(char *out)
{
  esp_fill_random(out, 20);
  for (int i = 0; i < 20; ++i) out[i] = alphabet[uint8_t(out[i]) & 31];
  out[20] = 0;
}

// WiFi.softAP enables AP mode before setting credentials. Stop the radio
// first so even the first beacon uses this session's configuration.
bool startRadio(const char *ssid)
{
  if (!*ssid || strlen(ssid) > 32) return false;
  wifi_config_t cfg{};
  randomText((char *)cfg.ap.password);  // STA radio running for entropy
  memcpy(cfg.ap.ssid, ssid, strlen(ssid));
  cfg.ap.ssid_len = strlen(ssid);
  cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
  cfg.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
  cfg.ap.channel = 1;
  cfg.ap.max_connection = 1;
  cfg.ap.beacon_interval = 100;
  bool ok = esp_wifi_stop() == ESP_OK && esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK &&
            esp_wifi_set_config(WIFI_IF_AP, &cfg) == ESP_OK && esp_wifi_start() == ESP_OK;
  if (ok) {
    portENTER_CRITICAL(&lock);
    memcpy(key, cfg.ap.password, sizeof(key));
    portEXIT_CRITICAL(&lock);
  }
  mbedtls_platform_zeroize(&cfg, sizeof(cfg));
  return ok;
}

void closeFd(int &fd)
{
  if (fd >= 0) close(fd);
  fd = -1;
}

int openSocket(int type, uint16_t port)
{
  auto ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  struct ifreq iface{};
  if (!ap || esp_netif_get_netif_impl_name(ap, iface.ifr_name) != ESP_OK) return -1;
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  address.sin_addr.s_addr = inet_addr("192.168.4.1");
  int fd = socket(AF_INET, type, 0);
  int yes = 1;
  if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, &iface, sizeof(iface)) ||
      setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) ||
      fcntl(fd, F_SETFL, O_NONBLOCK) || bind(fd, (sockaddr *)&address, sizeof(address)) ||
      (type == SOCK_STREAM && listen(fd, 1))) closeFd(fd);
  return fd;
}

void dnsPoll(int fd)
{
  uint8_t packet[320];
  sockaddr_in peer{};
  socklen_t len = sizeof(peer);
  int n = recvfrom(fd, packet, sizeof(packet), 0, (sockaddr *)&peer, &len);
  if (n < 17 || (packet[2] & 0xf8) || packet[4] || packet[5] != 1) return;
  int p = 12;
  while (p < n && packet[p] && packet[p] <= 63) p += 1 + packet[p];
  if (p > 266 || p + 5 > n || packet[p] || packet[p+3] || packet[p+4] != 1) return;
  bool ipv4 = packet[p+1] == 0 && packet[p+2] == 1;
  packet[2] = 0x84;
  packet[3] = 0;
  memset(packet + 6, 0, 6);
  packet[7] = ipv4;
  p += 5;
  if (ipv4) {
    static const uint8_t answer[] = {192,12,0,1,0,1,0,0,0,0,0,4,192,168,4,1};
    memcpy(packet + p, answer, sizeof(answer));
    p += sizeof(answer);
  }
  sendto(fd, packet, p, 0, (sockaddr *)&peer, len);
}

int digit(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool field(char *&p, const char *prefix, char *out, size_t cap)
{
  if (strncmp(p, prefix, strlen(prefix))) return false;
  p += strlen(prefix);
  while (*p && *p != '&') {
    char ch = *p++;
    if (ch == '+') ch = ' ';
    else if (ch == '%') {
      if (digit(p[0]) < 0 || digit(p[1]) < 0) return false;
      ch = digit(p[0]) * 16 + digit(p[1]);
      p += 2;
    }
    if (uint8_t(ch) < 32 || cap <= 1) return false;
    *out++ = ch;
    --cap;
  }
  *out = 0;
  return true;
}

// One client, one request, no dynamic strings, no synchronous WebServer
// parsing or scan waits. Only a valid, token-bound submission renews idle.
struct Session {
  int dns = -1, http = -1, client = -1;
  uint32_t accepted = 0, activity = millis();
  char request[2049]{}, token[21]{};
  size_t used = 0;
  bool joining = false;
  void drop()
  {
    closeFd(client);
    mbedtls_platform_zeroize(request, sizeof(request));
    used = 0;
  }
  ~Session()
  {
    drop();
    closeFd(http);
    closeFd(dns);
    mbedtls_platform_zeroize(token, sizeof(token));
  }

  void reply(const char *body)
  {
    char response[900];
    int n = snprintf(response, sizeof(response),
      "HTTP/1.1 200 OK\r\nCache-Control: no-store\r\nConnection: close\r\n"
      "Content-Type: text/html; charset=utf-8\r\nReferrer-Policy: no-referrer\r\n"
      "Content-Security-Policy: default-src 'none'; form-action 'self'; frame-ancestors 'none'\r\n\r\n%s", body);
    if (n > 0 && n < int(sizeof(response))) send(client, response, n, MSG_DONTWAIT);
    mbedtls_platform_zeroize(response, sizeof(response));
    drop();
  }

  void poll(char *name)
  {
    dnsPoll(dns);
    if (client < 0) {
      client = accept(http, nullptr, nullptr);
      if (client < 0) return;
      accepted = millis();
      if (fcntl(client, F_SETFL, O_NONBLOCK)) return drop();
    }
    if (millis() - accepted >= 4000 || used == sizeof(request)-1) return drop();
    int n = recv(client, request + used, sizeof(request)-1-used, MSG_DONTWAIT);
    if (n < 0 && errno == EAGAIN) return;
    if (n <= 0 || memchr(request + used, 0, n)) return drop();
    used += n;
    char *end = strstr(request, "\r\n\r\n");
    if (!end) return;
    char *host = strcasestr(request, "\r\nHost: 192.168.4.1\r\n");
    if (!host || host >= end) {
      static constexpr char redirect[] = "HTTP/1.1 303 See Other\r\nLocation: http://192.168.4.1/\r\n"
                                         "Cache-Control: no-store\r\nConnection: close\r\n\r\n";
      send(client, redirect, sizeof(redirect)-1, MSG_DONTWAIT);
      return drop();
    }
    if (!strncmp(request, "GET ", 4)) {
      if (joining) return reply("Joining... Return to Wi-Fi settings to check the result.");
      char form[530];
      snprintf(form, sizeof(form),
        "<meta name=viewport content='width=device-width'><h2>Phosphor Wi-Fi</h2>"
        "<form method=post action=/join autocomplete=off>"
        "<input type=hidden name=t value=%s>Network <input name=s required maxlength=32>"
        "<p>Password <input type=password name=p maxlength=63>"
        "<p>Device name (optional) <input name=n maxlength=31><p><button>Connect</button></form>", token);
      reply(form);
      mbedtls_platform_zeroize(form, sizeof(form));
      return;
    }
    char *length = strcasestr(request, "\r\nContent-Length:");
    if (joining || strncmp(request, "POST /join HTTP/1.", 18) || !length || length >= end ||
        strcasestr(request, "\r\nTransfer-Encoding:")) return drop();
    char *tail;
    long bytes = strtol(length + 17, &tail, 10);
    char *body = end + 4;
    if (bytes < 1 || bytes > 440 || strncmp(tail, "\r\n", 2)) return drop();
    if (request + used - body < bytes) return;
    Credential entry;
    if (bytes < 22 || request + used - body != bytes || strncmp(body, "t=", 2) ||
        strncmp(body + 2, token, 20)) return drop();
    body += 22;
    if (!field(body, "&s=", entry.ssid, sizeof(entry.ssid)) ||
        !field(body, "&p=", entry.password, sizeof(entry.password)) ||
        !field(body, "&n=", name, 32) || *body || !Station_Try(entry)) {
      return reply("Check network and password lengths. <a href=/>Try again</a>");
    }
    joining = true;
    activity = millis();
    failed = false;
    reply("Connecting. Check the display. If setup stays open after 20 seconds, <a href=/>retry</a>.");
  }
};

PortalStop serve(char *name)
{
  Session session;
  const uint32_t start = session.activity;
  randomText(session.token);
  auto ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  while (ap && !esp_netif_is_netif_up(ap) && millis() - start < 1500 && !cancel) delay(10);
  if (!ap || !esp_netif_is_netif_up(ap)) return PortalStop::Error;
  session.dns = openSocket(SOCK_DGRAM, 53);
  session.http = openSocket(SOCK_STREAM, 80);
  if (session.dns < 0 || session.http < 0) return PortalStop::Error;
  Diag_Event(DiagEvent::PortalStart);
  Diag_Memory(DiagPhase::PortalStart);
  uint32_t sampled = start;
  while (!cancel.load()) {
    uint32_t now = millis();
    if (now - start >= limitMs) return PortalStop::Limit;
    if (now - session.activity >= idleMs) return PortalStop::Idle;
    if (now - sampled >= 30000) {
      sampled = now;
      Diag_Stack(DiagTask::WifiSetup);
      Diag_Memory(DiagPhase::Periodic);
    }
    if (session.joining) {
      int result = Station_Result();
      if (result > 0) return PortalStop::Saved;
      if (result < 0) {
        session.joining = false;
        failed = true;
      }
    }
    if (Improv_Requested()) return PortalStop::Usb;
    session.poll(name);
    delay(10);
  }
  return PortalStop::Cancel;
}
}

void Portal_Prepare() { cancel = false; failed = false; }
void Portal_Cancel() { cancel = true; }
bool Portal_Failed() { return failed.load(); }

bool Portal_Key(char out[21])
{
  portENTER_CRITICAL(&lock);
  memcpy(out, key, sizeof(key));
  portEXIT_CRITICAL(&lock);
  return out[0] != 0;
}

PortalStop Portal_Run(const char *ssid, char name[32])
{
  uint32_t start = millis();
  if (cancel.load()) return PortalStop::Cancel;
  PortalStop reason = startRadio(ssid) ? serve(name) : PortalStop::Error;
  portENTER_CRITICAL(&lock);
  mbedtls_platform_zeroize(key, sizeof(key));
  portEXIT_CRITICAL(&lock);
  if (reason != PortalStop::Saved) {
    Station_Cancel();
    if (esp_wifi_stop() != ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK ||
        esp_wifi_start() != ESP_OK) ESP.restart();
    if (reason != PortalStop::Usb) Station_Retry();
  } else if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) ESP.restart();
  Diag_Event(DiagEvent::PortalEnd, millis() - start, int(reason));
  return reason;
}
