#ifdef BOARD_TOUCH349

#include "SettingsUi.h"
#include "RadioDancers.h"
#include "AccessPanel.h"
#include "DiagnosticsPanel.h"
#include "Startup.h"
#include "Saver.h"
#include "../../../core/Release.h"
#include "../../../hw/CivilTime.h"
#include "WifiUi.h"
#include "LocalPlayer.h"
#include "BoundedBody.h"
#include "Location.h"
#include <atomic>
#include "RetryPrefs.h"
#include <WiFi.h>
#include <ricmoo_qrcode.h>
#include "../../../core/Portal.h"
#include <mbedtls/platform_util.h>
#include "ClockFaces.h"
#include "../../../core/net.h"
#include "../../../core/Board.h"
#include "../../../core/state.h"
#include "../../../core/UpdateCheck.h"
#include "Gadget.h"
#include "Settings.h"
#include "Theme.h"
#include "Vfd.h"

using namespace vfd;

// ---------------------------------------------------------------------------------------------------------------------
// Items and texts
// ---------------------------------------------------------------------------------------------------------------------

enum Item : uint8_t { THEME, CLOCK, UNITS, LANG, BRIGHT, CITY, CYCLE, HOLIDAYS, NIGHT, PAGES, HELP, WIFI, ABOUT, SD_CARD, SET_TIME, TIME_ZONE, STARTUP, DEVICE_NAME, SAVER, DIAGNOSTICS, LOCK_SCREEN, RADIO_DANCERS, ITEM_COUNT };

struct ItemText {
  const char *en, *tr;            // in the list
  const char *what_en, *what_tr;  // above the value
};

static const ItemText ITEMS[ITEM_COUNT] = {
  { "THEME", "TEMA", "LOOK OF EVERY PAGE", "TÜM SAYFALARIN GÖRÜNÜMÜ" },
  { "CLOCK", "SAAT", "CLOCK STYLE", "SAAT BİÇİMİ" },
  { "UNITS", "BİRİM", "TEMPERATURE", "SICAKLIK" },
  { "LANGUAGE", "DİL", "TEXT ON SCREEN", "EKRANDAKİ YAZILAR" },
  { "BRIGHTNESS", "PARLAKLIK", "SCREEN LIGHT", "EKRAN IŞIĞI" },
  { "CITY", "ŞEHİR", "WEATHER LOCATION", "HAVA DURUMU" },
  { "AUTO PAGE", "OTO SAYFA", "AMBIENT PAGES TURN BY THEMSELVES", "SAHNELER KENDİLİĞİNDEN DÖNER" },
  { "HOLIDAYS", "YILBAŞI", "WINTER LIGHTS ON THE SNOW PAGE", "KAR SAYFASINDA YILBAŞI IŞIKLARI" },
  { "NIGHT DIM", "GECE KISMA", "SCREEN DIMS AT NIGHT", "EKRAN GECE KISILIR" },
  { "ENABLED", "ETKİN", "TAP THE NAME: SHOW OR HIDE", "İSME DOKUN: GÖSTER YA DA GİZLE" },
  { "HELP", "YARDIM", nullptr, nullptr },
  { "WI-FI", "WI-FI", nullptr, nullptr },
  { "ABOUT", "HAKKINDA", nullptr, nullptr },
  { "SD CARD", "SD KART", nullptr, nullptr },
  { "SET TIME", "SAAT AYARI", nullptr, nullptr },
  { "TIME ZONE", "SAAT DİLİMİ", "LOCAL CLOCK", "YEREL SAAT" },
  { "STARTUP", "AÇILIŞ", nullptr, nullptr },
  { "DEVICE NAME", "CİHAZ ADI", nullptr, nullptr },
  { "SCREENSAVER", "KORUYUCU", nullptr, nullptr },
  { "DIAGNOSTICS", "TANILAMA", nullptr, nullptr },
  { "LOCK SCREEN", "KİLİT EKRANI", nullptr, nullptr },
  { "RADIO DANCERS", "RADYO DANSÇILARI", nullptr, nullptr },
};

// The tutorial, one screen per page of it. Lines fit the panel (33 glyphs at size 2).
struct HelpPage {
  const char *title_en, *title_tr;
  const char *en[4], *tr[4];
};

static const HelpPage HELP_PAGES[] = {
  { "GESTURES", "HAREKETLER",
    { "SWIPE LEFT/RIGHT: NEXT PAGE", "SWIPE UP/DOWN: VOLUME", "TAP OR HOLD THINGS ON SCREEN", "IN AN APP: SWIPE SIDEWAYS = BACK" },
    { "SAĞA/SOLA KAYDIR: SAYFA", "YUKARI/AŞAĞI KAYDIR: SES", "EKRANDAKİLERE DOKUN, BASILI TUT", "UYGULAMADA: YANA KAYDIR = GERİ" } },
  { "CLOCK", "SAAT",
    { "TAP THE BELL: ALARM ON/OFF", "TAP ALARM HOURS: +1 HOUR", "TAP ALARM MINUTES: +5 MIN", "HOLD: ALARM ON/OFF" },
    { "ZİLE DOKUN: ALARM AÇ/KAPA", "ALARM SAATİNE DOKUN: +1 SAAT", "DAKİKAYA DOKUN: +5 DAKİKA", "BASILI TUT: ALARM AÇ/KAPA" } },
  { "RADIO", "RADYO",
    { "TAP: PLAY / STOP", "GENRE KEY: PLAY, AGAIN: NEXT", "HOLD THE EQUALIZER: NEW LOOK", "HOLD THE DANCERS: CHANGE" },
    { "DOKUN: ÇAL / DURDUR", "TÜR: ÇAL, TEKRAR: SONRAKİ", "EKOLAYZIRA BASILI TUT: DEĞİŞ", "DANSÇILARA BASILI TUT: DEĞİŞ" } },
  { "TIMERS", "SAYAÇLAR",
    { "TAP: START / PAUSE", "HOLD: RESET", "TIMER KEYS: ADD MINUTES", "HOURGLASS: TILT TO POUR" },
    { "DOKUN: BAŞLAT / DURAKLAT", "BASILI TUT: SIFIRLA", "SAYAÇ TUŞLARI: DAKİKA EKLE", "KUM SAATİ: EĞ, KUM AKSIN" } },
  { "SCENES", "SAHNELER",
    { "FISH TANK: TAP TO FEED", "FIREPLACE: TAP, CAT WAKES", "LIGHTHOUSE: TAP, BIG WAVE", "LAVA LAMP: TAP, NEW COLORS" },
    { "AKVARYUM: DOKUN, YEM AT", "ŞÖMİNE: DOKUN, KEDİ UYANSIN", "FENER: DOKUN, BÜYÜK DALGA", "LAV LAMBASI: DOKUN, YENİ RENK" } },
  { "MORE SCENES", "DAHA FAZLA",
    { "SNOW: TAP OR SHAKE TO STIR", "SNOW: HOLD FOR THE GLOBE", "SHIP: TAP THE WATER", "TILT: WATER AND SAND MOVE" },
    { "KAR: DOKUN YA DA SALLA", "KAR: BASILI TUT, KAR KÜRESİ", "GEMİ: SUYA DOKUN", "EĞ: SU VE KUM AKAR" } },
  { "TOOLS", "ARAÇLAR",
    { "TAP A TILE: OPEN THE APP", "SWIPE LEFT/RIGHT: BACK TO TILES", "LEVEL: TAP SETS ZERO, HOLD CLEARS", "COIN: TAP OR SHAKE TO FLIP" },
    { "KUTUYA DOKUN: UYGULAMA AÇILIR", "SAĞA/SOLA KAYDIR: KUTULARA DÖN", "TERAZİ: DOKUN SIFIR, BASILI SİL", "YAZI-TURA: DOKUN YA DA SALLA" } },
  { "MORE TOOLS", "DAHA FAZLA ARAÇ",
    { "BREATHE: TAP START, HOLD BEEP", "SCORE: TAP +1, HOLD -1", "LAMP: TAP COLOR, UP/DOWN LIGHT", "PAGES > ENABLED: SHOW OR HIDE" },
    { "NEFES: DOKUN BAŞLAT, BASILI BİP", "SKOR: DOKUN +1, BASILI TUT -1", "LAMBA: DOKUN RENK, KAYDIR IŞIK", "SAYFALAR > ETKİN: GÖSTER/GİZLE" } },
  { "PLAY", "OYUN",
    { "KEEPER: TAP A LANE, SAVE SHIPS", "TAP LIGHTS THAT LANE AT ONCE", "HOLD: PAUSE. NO SWIPES IN PLAY", "PAUSE/TITLE: SWIPE SIDEWAYS=BACK" },
    { "FENER: ŞERİDE DOKUN, GEMİ KURTAR", "DOKUN: O ŞERİT HEMEN YANAR", "BASILI TUT: DURAKLAT", "DURAK/BAŞLIK: YANA KAYDIR=GERİ" } },
  { "MORE PLAY", "DAHA FAZLA OYUN",
    { "21: 10 HANDS, MOST WINS TAKES IT", "KNOCK ONCE: STAND, TWICE: HIT", "RUNNER: TOP JUMPS, BOTTOM DUCKS", "SWIPE SIDEWAYS: BACK TO TILES" },
    { "21: 10 EL, EN ÇOK KAZANAN ALIR", "1 VURUŞ: DUR, 2 VURUŞ: KART", "KOŞU: ÜST ZIPLAR, ALT EĞİLİR", "YANA KAYDIR: KUTULARA DÖN" } },
  { "BUTTONS", "TUŞLAR",
    { "BOOT: LOCK / WAKE", "HOLD BOOT 3 S: BRIGHTNESS", "PWR: SCREEN ON/OFF", "WI-FI VIEW: TAP = MANAGE" },
    { "BOOT: KİLİT / UYANDIR", "BOOT 3 SN: PARLAKLIK", "PWR: EKRAN AÇ/KAPA", "WI-FI: DOKUN = YÖNET" } },
};
static constexpr int HELP_COUNT = sizeof(HELP_PAGES) / sizeof(HELP_PAGES[0]);

#include "Cities.h"

static int zoneIndex = -1;
static const char *zoneMessage;
static int currentZone()
{
  for (int i=0; i<CITY_COUNT; i++)
    if (CITIES[i].rule && !strcmp(CITIES[i].rule, Net_Zone())) return i;
  return -1;
}

static const uint8_t CYCLES[] = { 0, 1, 5, 15 };  // auto page, minutes

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------

static RetryPrefs prefs;
static radioDancers::Style dancerDraft;
static int sel = ITEM_COUNT;
static int help_page = 0;
static int page_sel = 1;  // PAGES item: the page the arrows picked (index in Gadget_Page*, 0 = the clock)
static int cycle_min = -1;  // -1 = not read yet
static int xmas = -1;       // holidays: 0 = by the date, 1 = always, 2 = never; -1 = not read yet

static int city_idx = -1;          // city picked from the list, -1 = the saved one
static uint32_t wifi_confirm_until = 0;  // "hold again to forget Wi-Fi" is waiting for the second hold until then

enum class Look : uint8_t { Idle, Running, Found, Failed };
static Look look = Look::Idle;
static uint32_t look_done_ms = 0;
static std::atomic<Look> result{Look::Idle};
static uint32_t lookupVersion, cityVersion;
static String look_city;
static float look_lat = 0, look_lon = 0;
static constexpr uint32_t NOTE_MS = 15000;  // "found" / "not found" stays this long

static uint8_t startupOptions;
static bool startupError;

static void openPrefs()
{
  if (prefs.ready || !prefs.open("ui")) return;
  startupOptions = startup::checked(prefs.getUChar("startup", 0));
  cycle_min = prefs.getUChar("cycle", 0);
  xmas = prefs.getUChar("xmas", 0);
  saver::engine.config = saver::Config::decode(prefs.getUInt("saver", 0));
  dancerDraft = radioDancers::decode(prefs.getUChar("dancers",0));
  radioDancers::selection.set(dancerDraft);
  displayAccess::ui.options = displayAccess::Options::decode(prefs.getUInt("lockUI",0));
  displayAccess::ui.activity = millis();
}

void SettingsUi_LoadSaver()
{
  openPrefs();
  displayAccess::ui.activity = millis();
}

uint8_t SettingsUi_Startup()
{
  openPrefs();
  if (!prefs.ready) return 0;
  startupOptions = startup::checked(prefs.getUChar("startup", 0));
  return startupOptions;
}

void SettingsUi_StartupFallback()
{
  // Show the effective Classic style without overwriting the saved preference.
  startupOptions &= startup::Static | startup::Anonymous;
}

static void startupTap(int y)
{
  uint8_t value = startupOptions;
  if (y < 44) value = startup::next(value);
  else if (!startup::custom(value)) return;
  else if (y < 86) value ^= startup::Static;
  else if (y < 128) {
    if (startup::movie(value)) return;
    value ^= startup::Anonymous;
  }
  else {
    startup::begin(value, true);
    if (!startup::active()) SettingsUi_StartupFallback();
    return;
  }
  startupError = !prefs.ready || prefs.putUChar("startup", value) != 1;
  if (!startupError) startupOptions = value;
}

int SettingsUi_CycleMin()
{
  return prefs.ready ? cycle_min : 0;
}

static int xmasMode()
{
  return prefs.ready ? xmas : 0;
}

void SettingsUi_SetHolidays(int mode)
{
  int next = constrain(mode, 0, 2);
  if (prefs.ready && prefs.putUChar("xmas", next) == 1) xmas = next;
}

bool SettingsUi_Holidays()
{
  int m = xmasMode();
  if (m) return m == 1;
  time_t t = time(nullptr);
  if (t < 1700000000) return false;  // clock not set yet
  struct tm tm;
  localtime_r(&t, &tm);
  return tm.tm_mon == 11 || (tm.tm_mon == 0 && tm.tm_mday <= 6);  // Dec 1 - Jan 6
}

static void apply(const String &lines)
{
  String err;
  if (!settings::apply(lines, err)) Serial.println("settings: save failed");
}

// ---------------------------------------------------------------------------------------------------------------------
// City: from the list, or found by the IP address (ip-api.com, plain HTTP, no key)
// ---------------------------------------------------------------------------------------------------------------------

static bool jsonText(const String &b, const char *key, String &out)
{
  String k = String("\"") + key + "\":\"";
  int i = b.indexOf(k);
  if (i < 0) return false;
  i += k.length();
  int j = b.indexOf('"', i);
  if (j < 0) return false;
  out = b.substring(i, j);
  return out.length() > 0;
}

static bool jsonNumber(const String &b, const char *key, float &out)
{
  String k = String("\"") + key + "\":";
  int i = b.indexOf(k);
  if (i < 0) return false;
  i += k.length();
  int j = i;
  while (j < int(b.length()) && b[j] != ',' && b[j] != '}') ++j;
  return j < int(b.length()) && location::number(b.substring(i,j).c_str(), !strcmp(key,"lat") ? 90 : 180, out);
}

static bool lookup()
{
  bool ok = false;
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(6000);
  if (http.begin("http://ip-api.com/json/?fields=status,city,lat,lon")) {
    if (http.GET() == 200) {
      String b;
      ok = BoundedBody(b,1024).receive(http) && b.indexOf("\"success\"") >= 0 && jsonText(b, "city", look_city) && jsonNumber(b, "lat", look_lat) &&
           jsonNumber(b, "lon", look_lon) && look_city.length() <= 48;
      for (char ch : look_city) if ((unsigned char)ch < 32) ok = false;
    }
    http.end();
  }
  return ok;
}

static void lookupTask(void *)
{
  result.store(lookup() ? Look::Found : Look::Failed);
  vTaskDelete(nullptr);
}

static void startLookup()
{
  if (result.load() != Look::Idle) return;
  if (look == Look::Found && lookupVersion == settings::version() && millis()-look_done_ms < 15000) {
    String err;
    look = settings::apply(String("city=")+look_city+"\nlat="+String(look_lat,4)+"\nlon="+String(look_lon,4)+"\n",err)
      ? Look::Idle : Look::Failed;
    look_done_ms = millis();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    look = Look::Failed;
    look_done_ms = millis();
    return;
  }
  city_idx = -1;
  lookupVersion = settings::version();
  look = Look::Running;
  result = Look::Running;
  if (xTaskCreatePinnedToCore(lookupTask, "iplookup", 6144, nullptr, 1, nullptr, 0) != pdPASS) result = Look::Failed;
}

static int nearestCity()
{
  String cur = settings::city();
  for (int i = 0; i < CITY_COUNT; i++) {
    if (cur.equalsIgnoreCase(CITIES[i].name)) return i;
  }
  float lon = settings::lon(), lat = settings::lat(), best = 1e9;
  int bi = 0;
  for (int i = 0; i < CITY_COUNT; i++) {
    float d = fabsf(CITIES[i].lon - lon) + 0.5f * fabsf(CITIES[i].lat - lat);
    if (d < best) best = d, bi = i;
  }
  return bi;
}

static String cityLine(const char *name, float lat, float lon)
{
  return String("city=") + name + "\nlat=" + String(lat, 4) + "\nlon=" + String(lon, 4) + "\n";
}

void SettingsUi_Tick()
{
  if (!prefs.ready) openPrefs();
  if (state.mode != Mode::Settings || !board().displayOn()) diagnostics::fresh = false;
  wifiui::tick(state.mode == Mode::Settings && (sel == WIFI || sel == DEVICE_NAME) && board().displayOn());
  if (city_idx >= 0 && (cityVersion != settings::version() || state.mode != Mode::Settings || sel != CITY))
    city_idx = -1;
  Look completed = result.load();
  if (completed == Look::Found || completed == Look::Failed) {
    if (look == Look::Running) look = lookupVersion == settings::version() ? completed : Look::Idle;
    result = Look::Idle;
    look_done_ms = millis();
    state.dirty = true;
  }
  if (look == Look::Found && (lookupVersion != settings::version() || millis()-look_done_ms >= 15000))
    look = Look::Idle;
}

static bool wifiConfirming() { return wifi_confirm_until && (int32_t)(wifi_confirm_until - millis()) > 0; }

bool SettingsUi_Busy()
{
  if (sel == SD_CARD) return true;
  return wifiConfirming() || look == Look::Running || ((look == Look::Found || look == Look::Failed) && millis() - look_done_ms < NOTE_MS + 200);
}

// ---------------------------------------------------------------------------------------------------------------------
// Changing values
// ---------------------------------------------------------------------------------------------------------------------

static void change(int dir)
{
  switch (sel) {
    case THEME: theme::set((theme::Id)((theme::current() + dir + theme::COUNT) % theme::COUNT)); break;
    case CLOCK: apply(settings::h24() ? "h24=0\n" : "h24=1\n"); break;
    case UNITS: apply(settings::fahrenheit() ? "unit=c\n" : "unit=f\n"); break;
    case LANG: apply(settings::tr() ? "lang=en\n" : "lang=tr\n"); break;
    case BRIGHT: {
      int b = board().brightness();
      if (b < 0) break;
      int to = dir > 0 ? (b / 10 + 1) * 10 : ((b + 9) / 10 - 1) * 10;
      board().setBrightness(constrain(to, 5, 100), BrightnessRequest::Manual, false);  // the panel shows the level; no overlay
      break;
    }
    case TIME_ZONE:
      if (zoneIndex < 0) zoneIndex = currentZone();
      do { zoneIndex = (zoneIndex + dir + CITY_COUNT) % CITY_COUNT; } while (!CITIES[zoneIndex].rule);
      zoneMessage = nullptr;
      break;
    case CITY:
      if (city_idx < 0) city_idx = nearestCity();
      city_idx = (city_idx + dir + CITY_COUNT) % CITY_COUNT;
      cityVersion = settings::version();
      look = Look::Idle;
      break;
    case CYCLE: {
      int n = sizeof(CYCLES), i = 0;
      while (i < n && CYCLES[i] != SettingsUi_CycleMin()) i++;
      int next = CYCLES[(i + dir + n) % n];
      if (prefs.ready && prefs.putUChar("cycle", next) == 1) cycle_min = next;
      break;
    }
    case HOLIDAYS: SettingsUi_SetHolidays((xmasMode() + dir + 3) % 3); break;
    case NIGHT: apply((String("night=") + (settings::nightMode() + dir + settings::NIGHT_MODES) % settings::NIGHT_MODES + "\n").c_str()); break;
    case PAGES: page_sel = (page_sel + dir + Gadget_PageCount()) % Gadget_PageCount(); break;
    case HELP: help_page = (help_page + dir + HELP_COUNT) % HELP_COUNT; break;
    default: return;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------------------------------

static constexpr int LIST_X = 16, ROW_Y = 19, ROW_H = 30, ROWS = 5;
static constexpr int DIV_X = 206;               // line between list and panel
static constexpr int PX0 = 226, PX1 = 626;      // the panel
static constexpr int ZONE_L = 300, ZONE_R = 552;  // tap zones: back left of this, next right of that
static constexpr int VALUE_Y = 58;

static const char *const ARROW[] = { "...#", "..##", ".###", "####", ".###", "..##", "...#" };

struct Category {
  const char *en, *tr;
  uint8_t count;
  Item items[4];
  // Pre-wrap at word boundaries for the widest theme font.
  const char *summary[2][3];
};
static constexpr Category categories[] = {
  {"DISPLAY", "EKRAN", 4, {THEME, BRIGHT, NIGHT, SAVER},
   {{"SET THE THEME, BRIGHTNESS,", "NIGHT DIM AND SCREENSAVER."},
    {"TEMAYI, PARLAKLIĞI, GECE", "KARARTMASINI VE EKRAN", "KORUYUCUYU AYARLAYIN."}}},
  {"DATE & TIME", "TARİH SAAT", 3, {CLOCK, SET_TIME, TIME_ZONE},
   {{"SET THE CLOCK FORMAT,", "DATE, TIME AND TIME ZONE."},
    {"SAAT BİÇİMİNİ, TARİHİ,", "SAATİ VE SAAT DİLİMİNİ", "AYARLAYIN."}}},
  {"REGION", "BÖLGE", 4, {LANG, UNITS, CITY, HOLIDAYS},
   {{"CHOOSE LANGUAGE, UNITS,", "WEATHER LOCATION AND", "HOLIDAYS."},
    {"DİLİ, BİRİMLERİ, HAVA", "DURUMU KONUMUNU VE", "TATİLLERİ SEÇİN."}}},
  {"PAGES", "SAYFALAR", 2, {PAGES, CYCLE},
   {{"CHOOSE VISIBLE PAGES AND", "SET THE AUTO PAGE INTERVAL."},
    {"GÖRÜNEN SAYFALARI VE", "OTOMATİK GEÇİŞ SÜRESİNİ", "SEÇİN."}}},
  {"NETWORK", "AĞ", 1, {WIFI},
   {{"CONNECT TO WI-FI AND", "MANAGE SAVED NETWORKS."},
    {"WI-FI AĞINA BAĞLANIN VE", "KAYITLI AĞLARI YÖNETİN."}}},
  {"STORAGE", "DEPOLAMA", 1, {SD_CARD},
   {{"CHECK, MOUNT OR EJECT", "THE SD CARD."},
    {"SD KARTIN DURUMUNA BAKIN,", "KARTI BAĞLAYIN VEYA", "GÜVENLE ÇIKARIN."}}},
  {"PERSONAL", "KİŞİSEL", 4, {DEVICE_NAME, STARTUP, LOCK_SCREEN, RADIO_DANCERS},
   {{"DEVICE NAME, STARTUP,", "LOCK SCREEN AND", "RADIO DANCERS."},
    {"CİHAZ ADI, AÇILIŞ,", "KİLİT EKRANI VE", "RADYO DANSÇILARI."}}},
  {"SYSTEM", "SİSTEM", 3, {ABOUT, HELP, DIAGNOSTICS},
   {{"VIEW DEVICE INFORMATION", "AND GET HELP."},
    {"CİHAZ BİLGİLERİNİ VE", "YARDIMI GÖRÜNTÜLEYİN."}}},
};
static constexpr int roots = sizeof(categories)/sizeof(categories[0]);
static int root, row, top;
static bool inside, choosing, saveError;

static void navigate(int index, bool enter)
{
  diagnostics::selectPage(0);
  choosing = saveError = false;
  if (!inside) {
    root = constrain(index, 0, roots-1);
    // Swipes reveal more rows. Tapping a visible row preserves the exact viewport for Back.
    if (!enter) top = constrain(root - ROWS/2, 0, roots-ROWS);
    else if (root < top || root >= top + ROWS) top = constrain(root, 0, roots-ROWS);
    if (!enter) return;
    inside = true;
    index = 1;
  }
  row = constrain(index, 0, int(categories[root].count));
  if (!row) inside = false;
  sel = row ? categories[root].items[row-1] : ITEM_COUNT;
  if (sel == RADIO_DANCERS) dancerDraft = radioDancers::selection.saved;
  if (sel == DIAGNOSTICS && enter) diagnostics::selectPage(1);
}

static const char *itemName(Item id) { return L(ITEMS[id].en, ITEMS[id].tr); }

static int itemScale(Item id)
{
  return id==RADIO_DANCERS && textWidth(itemName(id),2)>=DIV_X-LIST_X-20 ? 1 : 2;
}

static void drawList()
{
  const auto &cat = categories[root];
  bool diag = diagnostics::page != 0;
  int rows = inside && !diag ? cat.count+1 : ROWS;
  for (int r = 0; r < rows; r++) {
    int i = top + r, y = ROW_Y + r * ROW_H;
    int id = diag ? (r ? diagnostics::offset+r : 0) : inside ? r : i;
    const char *name = diag ? diagnostics::name(id)
                      : inside ? (r ? itemName(cat.items[r-1]) : L("< BACK", "< GERİ"))
                      : L(categories[i].en, categories[i].tr);
    bool focus = id == (diag ? diagnostics::page : inside ? row : root);
    if (focus) sprite(ARROW, 7, LIST_X, y, 2, HOT, true);
    int scale = inside && !diag && id ? itemScale(cat.items[id-1]) : 2;
    text(name, LIST_X + 18, y+(scale==1 ? 4 : 0), scale, focus ? LIT_INK : DIM_INK);
  }
  rect(DIV_X, 12, 1, H - 24, GHOST);
  if (diag) rect(DIV_X-1, 42+17*diagnostics::offset, 3, 67, DIM);
  if (!inside) rect(DIV_X-1, 12+(H-24)*top/roots, 3, (H-24)*ROWS/roots, DIM);
  if (!inside) {
    text(L(cat.en, cat.tr), PX0, 15, 2, HOT_INK);
    rect(PX0, 40, PX1-PX0, 1, GHOST);
    int y = 56;
    for (auto line : cat.summary[settings::tr()]) {
      if (line) text(line, PX0, y, 2, DIM_INK);
      y += 24;
    }
  }
}

namespace saverUI {
constexpr int pitch = 202, height = 40;
static void button(int slot, const char *name, bool lit = false)
{
  int x = PX0 + slot%2*pitch, y = 8 + slot/2*height;
  frame(x, y, pitch-5, height-4, lit ? HOT : DIM);
  text(name, x+(pitch-5-textWidth(name,2))/2, y+11, 2, lit ? HOT_INK : LIT_INK);
}

static void draw()
{
  const auto &c = saver::engine.config;
  if (choosing) {
    int i = 0;
    for (auto scene : saver::scenes) {
      bool on = c.kind == saver::Single ? scene.id == c.single : (scene.id & c.mask);
      button(i++, SaverName(scene.id), on);
    }
    button(7, saveError ? L("SAVE FAILED","KAYIT HATA") : L("DONE","TAMAM"));
    return;
  }
  char value[24];
  button(0, c.enabled ? L("ON","AÇIK") : L("OFF","KAPALI"), c.enabled);
  snprintf(value, sizeof(value), L("IDLE %u MIN","BOŞ %u DK"), unsigned(saver::minutes[c.idle]));
  button(1, value);
  button(2, c.kind == saver::Single ? L("SINGLE","TEK") :
            c.kind == saver::Random ? L("RANDOM","RASTGELE") : L("CYCLE","DÖNGÜ"));
  if (c.kind == saver::Single) button(3, SaverName(c.single), true);
  else {
    button(3, c.selected ? L("SELECTED","SEÇİLİ") : L("ALL","TÜMÜ"));
    if (c.selected) button(5, L("SCENES >","SAHNELER >"));
  }
  if (c.kind == saver::Cycle) {
    unsigned t = saver::seconds[c.interval];
    snprintf(value, sizeof(value), t<60 ? L("EACH %u SEC","HER %u SN") : L("EACH %u MIN","HER %u DK"), t<60 ? t : t/60);
    button(4, value);
  }
  if (saveError) text(L("SAVE FAILED","KAYIT HATA"), PX0, 139, 2, HOT_INK);
  button(7, L("PREVIEW","ÖNİZLE"), true);
}

static void tap(int x, int y)
{
  x -= PX0;
  y -= 8;
  if (x<0 || y<0 || x>=2*pitch || y>=4*height || x%pitch>=pitch-5 || y%height>=height-4) return;
  int slot = 2*(y/height) + x/pitch;
  auto c = saver::engine.config;
  bool close = false;
  if (choosing) {
    if (slot == 7) { choosing = false; return; }
    uint8_t id = saver::scenes[slot].id;
    if (c.kind == saver::Single) {
      c.single = id;
      close = true;
    } else if (c.mask != id) c.mask ^= id;  // the last selected scene stays lit
  } else switch (slot) {
    case 0: c.enabled = !c.enabled; break;
    case 1: c.idle = (c.idle+1)%7; break;
    case 2: c.kind = saver::Kind((c.kind+1)%3); break;
    case 3:
      if (c.kind == saver::Single) { choosing = true; return; }
      c.selected = !c.selected;
      break;
    case 4: if (c.kind == saver::Cycle) c.interval = (c.interval+1)%6; break;
    case 5: choosing = c.kind != saver::Single && c.selected; return;
    case 7: return SaverPreview();
    default: return;
  }
  if (c.encode() != saver::engine.config.encode()) {
    saveError = !prefs.ready || prefs.putUInt("saver", c.encode()) != sizeof(uint32_t);
    if (saveError) return;
    saver::engine.config = c;
  }
  if (close) choosing = false;
}
}  // namespace saverUI

static void drawDancers()
{
  const char *names[] = {L("CLASSIC","KLASİK"), L("MALE/MALE","ERKEK/ERKEK"),
                         L("FEMALE/FEMALE","KADIN/KADIN"), L("RANDOM","RASTGELE"), "SLAY", L("CAT","KEDİ")};
  for (int i=0;i<radioDancers::Count;i++) saverUI::button(i,names[i],i==dancerDraft);
  saverUI::button(6,L("CANCEL","İPTAL"));
  saverUI::button(7,saveError ? L("SAVE FAILED","KAYIT HATA") : L("SAVE","KAYDET"),
                  dancerDraft!=radioDancers::selection.saved);
}

static void tapDancers(int x,int y)
{
  using namespace radioDancers;
  x -= PX0;
  y -= 8;
  constexpr int w=saverUI::pitch, h=saverUI::height;
  if (x<0 || y<0 || x>=2*w || y>=4*h || x%w>=w-5 || y%h>=h-4) return;
  int index = 2*(y/h) + x/w;
  saveError = false;
  if (index<Count) dancerDraft = radioDancers::Style(index);
  else if (index==6) dancerDraft = selection.saved;
  else if (dancerDraft!=selection.saved) {
    saveError = !prefs.ready || prefs.putUChar("dancers",dancerDraft)!=1;
    if (!saveError) selection.set(dancerDraft);
  }
}

// A line of text centered in the panel at the biggest size that fits between the arrows.
static void centered(const char *s, int y, int max_p, const Ink &ink)
{
  int room = ZONE_R - ZONE_L + 40;
  int p = max_p;
  while (p > 2 && textWidth(s, p) > room) p--;
  int w = textWidth(s, p);
  text(s, (PX0 + PX1 - w) / 2, y + (4 - p) * 4, p, ink);
}

// A title and up to four lines; the first line bright when it is the answer (network name, version).
static void drawLines(const char *title, const char *const *lines, int n, bool first_lit, const char *corner = nullptr)
{
  text(title, PX0, 14, 2, HOT_INK);
  if (corner) text(corner, PX1 - textWidth(corner, 2), 14, 2, DIM_INK);
  for (int i = 0; i < n; i++) {
    if (lines[i] && *lines[i]) text(lines[i], PX0, 46 + i * 28, 2, i == 0 && first_lit ? LIT_INK : DIM_INK);
  }
}

namespace manual {
static int fields[5];
static bool editing, confirming, forgetting;
static civil::Choices choices;
static const char *notice;

static void reset()
{
  editing = confirming = forgetting = false;
  notice = nullptr;
}

static void draw()
{
  if (!editing) {
    const char *lines[] = {notice ? notice : Clock_Status(), "TAP TO EDIT LOCAL DATE / TIME",
                           "", "ROLLBACK: FORGET RTC"};
    drawLines(forgetting ? "TAP FORGET AGAIN TO CONFIRM" : "DEVICE TIME", lines, 4, true);
    return;
  }
  const char *names[] = {"YEAR","MON","DAY","HOUR","MIN"};
  for (int i=0; i<5; ++i) {
    int x = PX0 + i*80;
    text(names[i], x, 5, 1, DIM_INK);
    text("+", x+14, 23, 2, HOT_INK);
    char value[10];
    int v = fields[i];
    if (i==3 && !settings::h24()) snprintf(value,sizeof(value),"%02d%s",v%12?v%12:12,v<12?"AM":"PM");
    else snprintf(value,sizeof(value),"%02d",v);
    text(value, x, 51, 2, LIT_INK);
    text("-", x+14, 80, 2, HOT_INK);
  }
  text(notice ? notice : "LOCAL TIME", PX0, 105, 2, DIM_INK);
  text("CANCEL", PX0, 141, 2, HOT_INK);
  text(!confirming ? "REVIEW" : choices.count==2 ? "FIRST      SECOND" : "APPLY",
       PX0+154, 141, 2, LIT_INK);
}

static void tap(int x, int y)
{
  if (!editing) {
    if (y >= 122) {
      if (!forgetting) { forgetting = true; return; }
      notice = Clock_Forget() ? "FORGOTTEN - RESTART" : "FAILED - DO NOT ROLLBACK";
      forgetting = false;
      return;
    }
    reset();
    time_t now = Clock_Usable() ? time(nullptr) : 1767268800LL;
    struct tm t{};
    localtime_r(&now, &t);
    fields[0]=t.tm_year+1900;
    fields[1]=t.tm_mon+1;
    fields[2]=t.tm_mday;
    fields[3]=t.tm_hour;
    fields[4]=t.tm_min;
    editing = true;
    return;
  }
  if (y < 102) {
    constexpr int low[] = {2024,1,1,0,0}, high[] = {2099,12,31,23,59};
    int i = constrain((x-PX0)/80,0,4);
    int &v = fields[i];
    v += y < 53 ? 1 : -1;
    if (v > high[i]) v = low[i];
    if (v < low[i]) v = high[i];
    confirming = false;
    notice = nullptr;
    return;
  }
  if (y < 126) return;
  if (x < PX0+130) return reset();
  if (!confirming) {
    choices = civil::resolve(fields[0],fields[1],fields[2],fields[3],fields[4]);
    confirming = choices.count != 0;
    notice = !confirming ? "INVALID DATE OR DST GAP" :
             choices.count==2 ? "REPEATED TIME - PICK ONE" : "CONFIRM LOCAL TIME";
    return;
  }
  bool ok = Clock_Manual(choices.utc[choices.count==2 && x>=PX0+270]);
  reset();
  notice = ok ? nullptr : "SET FAILED";
}
}

static void drawValue()
{
  const ItemText &it = ITEMS[sel];
  text(L(it.what_en, it.what_tr), PX0, 14, 2, DIM_INK);
  sprite(ARROW, 7, PX0, VALUE_Y + 3, 3, HOT);
  sprite(ARROW, 7, PX1 - 12, VALUE_Y + 3, 3, HOT, true);

  String value, note;
  bool note_hot = false;
  switch (sel) {
    case THEME: value = theme::def().name; break;
    case CLOCK: value = settings::h24() ? L("24 HOUR", "24 SAAT") : L("12 HOUR", "12 SAAT"); break;
    case UNITS:
      value = settings::fahrenheit() ? "°F" : "°C";
      note = settings::fahrenheit() ? "FAHRENHEIT" : L("CELSIUS", "SANTİGRAT");
      break;
    case LANG: value = settings::tr() ? "TÜRKÇE" : "ENGLISH"; break;
    case BRIGHT: {
      int b = board().brightness();
      value = b < 0 ? String("-") : String(b) + "%";
      break;
    }
    case TIME_ZONE: {
      int i = zoneIndex < 0 ? currentZone() : zoneIndex;
      if (zoneIndex >= 0) value = CITIES[i].name;
      else {
        value = Net_Zone();
        int comma = value.indexOf(',');
        if (comma >= 0) value = value.substring(0, comma);
      }
      note = zoneMessage ? zoneMessage : i < 0 ? "FIXED OFFSET - CHECK ZONE" :
             zoneIndex >= 0 ? "TAP NAME TO SAVE" :
             strchr(CITIES[i].rule, ',') ? "ACTIVE - DST RULE" : "ACTIVE - FIXED OFFSET";
      break;
    }
    case CITY:
      value = city_idx >= 0 ? CITIES[city_idx].name : settings::city().c_str();
      if (city_idx >= 0) note = "TAP NAME TO SAVE";
      else if (look == Look::Running) note = L("LOOKING UP...", "ARANIYOR...");
      else if (look == Look::Found) { value = look_city; note = "IP ESTIMATE - TAP TO SAVE"; }
      else if (look == Look::Failed && millis() - look_done_ms < NOTE_MS) note = "FAILED - CHECK OR RETRY";
      else note = L("TAP THE NAME: FIND ME BY IP", "İSME DOKUN: IP İLE BUL");
      break;
    case CYCLE: {
      int m = SettingsUi_CycleMin();
      value = m ? String(m) + L(" MIN", " DK") : String(L("OFF", "KAPALI"));
      break;
    }
    case PAGES: {
      page_sel = constrain(page_sel, 0, Gadget_PageCount() - 1);
      value = Gadget_PageName(page_sel);
      bool shown = Gadget_PageShown(page_sel);
      note_hot = !shown;
      note = !Gadget_PageCanHide(page_sel) ? L("ALWAYS SHOWN", "HEP GÖRÜNÜR") : shown ? L("SHOWN", "GÖRÜNÜR") : L("HIDDEN", "GİZLİ");
      break;
    }
    case HOLIDAYS: {
      static const char *const EN[] = { "BY DATE", "ALWAYS", "OFF" }, *const TR[] = { "TARİHE GÖRE", "HEP AÇIK", "KAPALI" };
      value = L(EN[xmasMode()], TR[xmasMode()]);
      if (xmasMode() == 0) note = L("DEC 1 - JAN 6", "1 ARALIK - 6 OCAK");
      break;
    }
    case NIGHT: {
      int a, b;
      if (!settings::nightWindow(settings::nightMode(), a, b)) {
        value = L("OFF", "KAPALI");
      } else {
        char w[16];
        snprintf(w, sizeof(w), "%02d:%02d-%02d:%02d", a / 60, a % 60, b / 60, b % 60);
        value = w;
        note = String(L("SCREEN TO ", "EKRAN %")) + settings::NIGHT_DIM_PCT + L("%", "");
      }
      break;
    }
    default: break;
  }
  centered(value.c_str(), VALUE_Y, 4, LIT_INK);

  if (sel == BRIGHT && board().brightness() >= 0) {
    int b = board().brightness(), x0 = (PX0 + PX1) / 2 - 119;
    for (int i = 0; i < 20; i++) {
      bool on = b >= (i + 1) * 5;
      rect(x0 + i * 12, 120, 8, 14, on ? LIT : GHOST);
    }
  } else if (note.length()) {
    int w = textWidth(note.c_str(), 2);
    text(note.c_str(), (PX0 + PX1 - w) / 2, 124, 2, look == Look::Running || note_hot ? HOT_INK : sel == PAGES ? LIT_INK : DIM_INK);
  }
}

// Version 5-M fits the WPA payload with a quiet zone on the 172 px panel.
static void drawQr(const char *url)
{
  QRCode qr;
  uint8_t modules[180]{};
  if (qrcode_getBufferSize(5) > sizeof(modules) || qrcode_initText(&qr, modules, 5, ECC_MEDIUM, url) != 0) {
    mbedtls_platform_zeroize(modules, sizeof(modules));
    return;
  }
  const int M = 3, SIDE = 172, X0 = PX1 - SIDE, off = (SIDE - qr.size * M) / 2;
  rect(X0, 0, SIDE, SIDE, 0xFFFF);
  for (int y = 0; y < qr.size; y++) {
    for (int x = 0; x < qr.size; x++) {
      if (qrcode_getModule(&qr, x, y)) rect(X0 + off + x * M, off + y * M, M, M, 0x0000);
    }
  }
  mbedtls_platform_zeroize(modules, sizeof(modules));
}

void SettingsUi_Draw()
{
  if (wifiui::active() && (sel == WIFI || sel == DEVICE_NAME)) return wifiui::draw();
  clear();
  drawList();
  if (!inside) return;
  if (diagnostics::page) return diagnostics::draw();
  if (sel == LOCK_SCREEN) return displayAccess::settingsPanel(saveError);
  if (sel == DIAGNOSTICS) return diagnostics::line(16,itemName(DIAGNOSTICS),L("OPEN >","AÇ >"));
  if (sel == SAVER) return saverUI::draw();
  if (sel == RADIO_DANCERS) return drawDancers();
  clip(PX0 - 4, 0, W, H);
  if (sel == HELP) {
    const HelpPage &h = HELP_PAGES[help_page];
    char corner[8];
    snprintf(corner, sizeof(corner), "%d/%d", help_page + 1, HELP_COUNT);
    drawLines(L(h.title_en, h.title_tr), settings::tr() ? h.tr : h.en, 4, false, corner);
  } else if (sel == WIFI) {
    if (Net_SetupActive()) {
      char key[21];
      if (Portal_Key(key)) {
        String ap = Net_SetupApName();
        char payload[96];
        snprintf(payload, sizeof(payload), "WIFI:T:WPA;S:%s;P:%s;;", ap.c_str(), key);
        text(Portal_Failed() ? "FAILED - RETRY" : "SCAN TO JOIN", PX0, 14, 2, HOT_INK);
        text(ap.c_str(), PX0, 46, 1, LIT_INK);
        text(key, PX0, 70, 1, LIT_INK);
        text("192.168.4.1", PX0, 98, 2, DIM_INK);
        drawQr(payload);
        mbedtls_platform_zeroize(payload, sizeof(payload));
      } else text("STARTING...", PX0, 46, 2, HOT_INK);
      mbedtls_platform_zeroize(key, sizeof(key));
      text(L("TAP TO CANCEL", "IPTAL ICIN DOKUN"), PX0, 130, 2, HOT_INK);
    } else {
      String l[4];
      bool up = WiFi.status() == WL_CONNECTED;
      l[0] = up ? WiFi.SSID() : String(L("NOT CONNECTED", "BAĞLI DEĞİL"));
      if (up && l[0].length() > 17) l[0] = l[0].substring(0, 17);  // the QR code takes the right side
      l[1] = up ? WiFi.localIP().toString() : String();
      l[2] = up ? String(L("SIGNAL ", "SİNYAL ")) + WiFi.RSSI() + " DBM" : String();
      l[3] = Net_SetupStatus() == 4 ? "ERROR: TAP RETRY" : L("TAP: MANAGE", "DOKUN: YONET");
      const char *p[4] = { l[0].c_str(), l[1].c_str(), l[2].c_str(), l[3].c_str() };
      drawLines(up ? L("SCAN FOR SETTINGS", "AYARLAR İÇİN OKUT") : L("NETWORK", "AĞ"), p, 4, true);
      if (up) drawQr(("http://" + l[1] + "/settings").c_str());  // the IP: Android often cannot resolve .local
    }
  } else if (sel == SET_TIME) {
    manual::draw();
  } else if (sel == SD_CARD) {
    player::drawStorage();
  } else if (sel == STARTUP) {
    const char *names[] = {"CLASSIC", "PHOSPHOR SYSTEM", nullptr, L("NONE", "YOK"),
                           "CRASH OVERRIDE", "CEREAL KILLER"};
    text(L("STYLE >", "TÜR >"), PX0, 15, 2, DIM_INK);
    text(names[startup::style(startupOptions)], PX0+120, 15, 2, LIT_INK);
    if (startup::custom(startupOptions)) {
      text(L("ANIMATION", "ANİMASYON"), PX0, 56, 2, DIM_INK);
      const char *off = L("OFF", "KAPALI"), *on = L("ON", "AÇIK");
      text(startupOptions & startup::Static ? off : on, PX0+240, 56, 2, LIT_INK);
      if (!startup::movie(startupOptions)) {
        text(L("GREETING", "KARŞILAMA"), PX0, 98, 2, DIM_INK);
        text(startupOptions & startup::Anonymous ? off : on, PX0+240, 98, 2, LIT_INK);
      }
      frame(PX0, 128, 180, 34, HOT);
      text(L("PREVIEW", "ÖNİZLE"), PX0+24, 138, 2, HOT_INK);
    } else text(L("TAP STYLE TO CHANGE", "TÜRE DOKUN"), PX0, 68, 2, DIM_INK);
    if (startupError) text("SAVE FAILED", PX0+210, 138, 2, HOT_INK);
  } else if (sel == DEVICE_NAME) {
    text(state.name.c_str(), PX0, 12, 2, LIT_INK);
    text(L("HOSTNAME AFTER RESTART", "YENIDEN BASLATINCA AG ADI"), PX0, 42, 2, DIM_INK);
    frame(PX0, 73, 180, 40, HOT);
    text(L("EDIT", "DUZENLE"), PX0+20, 85, 2, HOT_INK);
    const char *pending = Net_NameProposal();
    if (*pending) {
      frame(PX0+190, 73, 210, 40, HOT);
      text(L("REVIEW LAN", "LAN INCELE"), PX0+206, 85, 2, HOT_INK);
      text(pending, PX0, 134, 2, LIT_INK);
    }
  } else if (sel == ABOUT) {
    String host = String(Net_Hostname()) + ".local/settings";
    String news = String(L("NEW: ", "YENİ: ")) + UpdateCheck_Newer();
    const char *p[3] = { "PHOSPHOR " FW_VERSION, L("MORE ON YOUR PHONE:", "TELEFONDAN DAHA FAZLASI:"), host.c_str() };
    if (*UpdateCheck_Newer()) {  // a newer release is out: say so, with where to get it (the device never installs it)
      p[1] = news.c_str();
      p[2] = UpdateCheck_Site();
    }
    drawLines(PHOSPHOR_LABEL, p, 3, true);
    if (*UpdateCheck_Newer()) text(host.c_str(), PX0, 120, 1, DIM_INK);
    // Keep the full fork URL inside the 400 px panel in every theme.
    constexpr char url[] = "https://github.com/CallexSC/phosphor";
    text("https://", PX0, 143, 1, DIM_INK);
    text(url+8, PX0+56, 138, 2, LIT_INK);
    text(PHOSPHOR_CONFIG, PX0, 32, 1, DIM_INK);
  } else {
    drawValue();
  }
  noClip();
  if (sel == WIFI && wifiConfirming()) {
    ClockFaces_Banner(L("HOLD AGAIN: FORGET WI-FI", "TEKRAR BASILI TUT: WI-FI UNUT"));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Touch
// ---------------------------------------------------------------------------------------------------------------------

bool SettingsUi_Modal()
{
  return wifiui::active() || wifiConfirming() || manual::editing || manual::forgetting ||
         manual::confirming || player::modal() || look == Look::Running || choosing;
}

bool SettingsUi_CanReturn()
{
  return !SettingsUi_Modal() && zoneIndex < 0 && city_idx < 0;
}

static void resetPanel()
{
  manual::reset();
  wifi_confirm_until = 0;
  zoneIndex = -1;
  zoneMessage = nullptr;
  player::resetStorageUI();
}

void SettingsUi_Step(int dir)
{
  if (wifiui::active()) return wifiui::step(dir);
  resetPanel();
  if (diagnostics::page) return diagnostics::selectPage(diagnostics::page + dir);
  navigate((inside ? row : root) + dir, false);
}

// Settings reset: notice, then forget the network and restart offline.
void SettingsUi_Hold()
{
  if (sel != WIFI || wifiui::active()) return;
  if (!wifiConfirming()) {
    wifi_confirm_until = millis() + 5000;
    return;
  }
  wifi_confirm_until = 0;
  board().setDisplayOn(true);
  board().showNotice(L("Resetting Wi-Fi", "Wi-Fi sıfırlanıyor"), L("Settings > Network > Wi-Fi", "Ayarlar > Ağ > Wi-Fi"));
  delay(1500);
  Net_ResetWifi();
}

void SettingsUi_Select(int item, int page)
{
  wifiui::close();
  resetPanel();
  item = constrain(item, 0, ITEM_COUNT - 1);
  inside = false;
  for (int i=0; i<roots; ++i) {
    for (int j=0; j<categories[i].count; ++j) {
      if (categories[i].items[j] == item) {
        navigate(i, true);
        navigate(j+1, true);
      }
    }
  }
  help_page = constrain(page, 0, HELP_COUNT - 1);
}

void SettingsUi_Tap(int x, int y)
{
  if (wifiui::active()) return wifiui::tap(x, y);
  if (x < DIV_X) {
    int r = constrain((y - ROW_Y + ROW_H / 4) / ROW_H, 0, ROWS - 1);
    if (diagnostics::page) return diagnostics::selectPage(r ? r+diagnostics::offset : 0);
    if (inside && r > categories[root].count) return;
    resetPanel();
    navigate(inside ? r : top+r, true);
    return;
  }
  if (x < DIV_X + 8 || sel == ITEM_COUNT) return;
  if (diagnostics::page) return;
  if (sel == DIAGNOSTICS) return diagnostics::selectPage(1);
  if (sel == LOCK_SCREEN) {
    if (x < 454 || x >= 622 || y < 43 || y >= 155 || (y-4)%39 >= 34) return;
    auto next = displayAccess::ui.options;
    switch ((y-4)/39) {
      case 1: next.automatic = !next.automatic; break;
      case 2: next.delayIndex = (next.delayIndex+1)%7; break;
      case 3: next.button = !next.button; break;
      default: return;
    }
    saveError = !prefs.ready || prefs.putUInt("lockUI",next.encode()) != 4;
    if (!saveError) displayAccess::ui.options = next;
    return;
  }
  if (sel == SAVER) return saverUI::tap(x,y);
  if (sel == RADIO_DANCERS) return tapDancers(x,y);
  if (sel == WIFI) {
    if (Net_SetupActive()) Net_TogglePortal();
    else wifiui::open();
    return;
  }
  if (sel == DEVICE_NAME) {
    const char *pending = Net_NameProposal();
    if (y >= 73 && y < 113 && x >= PX0 && x < PX0+180) wifiui::editName(state.name.c_str());
    else if (y >= 73 && y < 113 && x >= PX0+190 && x < PX1 && *pending)
      wifiui::editName(pending);
    return;
  }
  if (sel == SET_TIME) return manual::tap(x,y);
  if (sel == SD_CARD) return player::tapStorage(x,y);
  if (sel == STARTUP) return startupTap(y);
  if (sel == ABOUT) return;
  if (sel == HELP) {
    change(x < (PX0 + PX1) / 2 ? -1 : 1);
    return;
  }
  if (x < ZONE_L) change(-1);
  else if (x > ZONE_R) change(1);
  else if (sel == TIME_ZONE) {
    if (zoneIndex >= 0) {
      zoneMessage = Net_SetTimezone(CITIES[zoneIndex].rule) ? "SAVED" : "SAVE FAILED";
      zoneIndex = -1;
    }
  }
  else if (sel == CITY) {
    if (city_idx < 0) return startLookup();
    const City &city = CITIES[city_idx];
    String err;
    if (cityVersion != settings::version() || !settings::apply(cityLine(city.name,city.lat,city.lon),err)) {
      look = Look::Failed;
      look_done_ms = millis();
    }
    city_idx = -1;
  }
  else if (sel == PAGES) Gadget_PageSetShown(page_sel, !Gadget_PageShown(page_sel));
  else change(1);
}

#endif
