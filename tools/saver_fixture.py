"""Build the Round 4 host fixture as part of check_native.py."""
import os
from pathlib import Path
import subprocess
import struct
import zlib


def png(path, data):
    def chunk(tag, b):
        return struct.pack(">I", len(b)) + tag + b + struct.pack(">I", zlib.crc32(tag+b))

    pixels = bytearray()
    for i, (v,) in enumerate(struct.iter_unpack("<H", data)):
        if not i % 640:
            pixels.append(0)
        pixels.extend(((v >> 11)*255//31, ((v >> 5) & 63)*255//63, (v & 31)*255//31))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 640, 172, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))


def run_saver(root, work, args, body):
    src = root / "firmware/src"
    g = src / "boards/touch349/gadget"

    def part(file, start="", end=""):
        s = body(g / file)
        a = s.index(start)
        return s[a:s.index(end, a) if end else None]

    def gadget(a, b):
        return part("Gadget.cpp", a, b)

    def ui(a, b):
        return part("SettingsUi.cpp", a, b)

    for game in ("GameBlackjack.cpp", "GameFener.cpp", "GameRunner.cpp"):
        assert "millis()" not in part(game) and "gameTime::now()" in part(game)
    assert "gameTime::display(on);" in part("../Touch349Board.cpp")
    assert "setBrightness(pct, BrightnessRequest::Manual, true)" in part("../../../core/net.cpp")
    assert "BrightnessRequest::Manual" in ui("case BRIGHT: {", "case TIME_ZONE:")
    prod = [
        part("../../../core/state.h", "enum class Mode", "struct DeviceState"),
        "struct { Mode mode; bool dirty; uint32_t mode_until_ms; String name;",
        "bool charging; int batt_pct; float batt_v; } state;",
        part("../BootButton.h"), part("DisplayAccess.h"), part("Saver.h"), part("Vfd.h"), part("VfdFont.h"), part("Vfd.cpp"),
        '#define FW_VERSION "ROUND 12 PREVIEW"', part("../../../core/Release.h"),
        "namespace assets { bool ok(){return false;} const uint8_t *find(const char*,uint32_t*) { return nullptr; } }",
        "void *ps_malloc(size_t){return nullptr;}",
        "uint32_t esp_crc32_le(uint32_t,const uint8_t*,size_t){return 0;}",
        part("StartupMovie.h"),
        part("Startup.h"), part("Startup.cpp", "namespace startup", "void measure()"),
        "void measure() {}", part("Startup.cpp", "void center(", "#endif"),
        "namespace px {", part("Px.h", "constexpr uint16_t rgb", "\n"),
        part("Px.h", "enum class Theme", "\n"), "void setTheme(Theme) {} }",
        part("Theme.h", "namespace theme", "Id fromName"), "}",
        part("Theme.cpp", "namespace theme", "void begin("),
        part("Theme.cpp", "Id current()", "Id fromName("), part("Theme.cpp", "void decorate()", "#endif"),
        part("Gadget.h", "enum class Gesture", "void Gadget_Begin"),
        part("Apps.h", "struct App {", "// Menu pages:"),
        "namespace md { using player::Action;",
        part("Md349.cpp", "bool confirming", "const char *cardText"),
        "void icon(int,int,uint16_t){} void draw(const DateTime&){}",
        "bool gesture(Gesture,int,int){return false;} uint32_t interval(){return 150;}",
        part("Md349.cpp", "const App APP_MD349", "#endif"), "}",
        "using md::APP_MD349; int agendaCalls; Gesture received;",
        "namespace agenda {", part("Agenda.cpp", "enum class View", "struct Editor"),
        "struct {struct {View view;} editor;} book; auto *session=&book;",
        part("Agenda.cpp", "bool editing()", "bool gesture("), "}",
        "bool recordAgenda(Gesture g,int,int){++agendaCalls;received=g;return true;}",
        'const App APP_AGENDA={"agenda","Agenda","Ajanda",nullptr,false,false,nullptr,nullptr,nullptr,recordAgenda,nullptr,nullptr,nullptr,agenda::editing};',
        part("GameTime.h"), part("Apps.cpp", "static const App *cur", "static const App *find"),
        part("Apps.cpp", "static void finish()", "void Apps_Draw("),
        part("Apps.cpp", "bool Apps_Gesture(", "bool Apps_TouchDown("),
        part("Apps.cpp", "void Apps_Tick()", "void Apps_Touch("),
        "using namespace vfd;", "#define PAGES ringPages", gadget("struct PageInfo", "// Whether"),
        gadget("saver::Engine saver::engine", "// Volume overlay"),
        gadget("static String banner;", "// First-visit hints"),
        part("../../../hw/adc_bsp.h"), part("Brightness.h"),
        "BatterySample reading{32,0,5006,0,1880,1227,3681,3687,18,8,false}; const BatterySample &Adc_Snapshot(){return reading;}",
        gadget("static void dimTick(", "void Gadget_Tick("),
        gadget("static bool ambient(", "static void hintTick()"),
        part("DisplayTime.h"),
        gadget("static bool alarm_on", "saver::Engine saver::engine"),
        gadget("static void stopAlarm()", "static int32_t eggLeftMs"),
        gadget("static void savePrefs()", '  prefs.putUChar("st2"'), "}",
        "void loadAlarm(){", gadget('  alarm_on = prefs.getBool', '  egg_set_s = constrain'), "}",
        gadget("static void tapClock(", "static void tapRadio("),
        gadget("static void timerTick()", "static void timerStartPause()"),
        "void pageTick(){", gadget("  saverTick();", "  Study_Tick();"), "}",
        "#undef PAGES", part("RadioDancers.h"), ui("enum Item", "struct HelpPage"), "static int sel = ITEM_COUNT;",
        part("../Touch349Ui.cpp", "static void brightnessPanel", "void Touch349Board::drawLevelOverlay"),
        # ESP32 size_t is 32 bits. Only peripheral reads are simulated.
        part("AccessPanel.h"), part("StorageRevision.h"), part("DiagnosticsPanel.h").replace("size_t used, total", "uint32_t used, total"),
        "static radioDancers::Style dancerDraft;", ui("static constexpr int LIST_X", "// A line of text"),
        ui("static void drawLines", "namespace manual"),
        'const char *Net_Hostname(){return "lab";} const char *UpdateCheck_Newer(){return "";}',
        'const char *UpdateCheck_Site(){return "";} void about(){',
        ui("    String host = String(Net_Hostname())", "  } else {\n    drawValue();"), "}",
        ui("static void centered", "// A title"),
        "void panel() {", ui("  const ItemText &it", "  String value"),
        "centered(sel == THEME ? theme::def().name : L(\"24 HOUR\",\"24 SAAT\"), VALUE_Y, 4, LIT_INK); }",
        "void tapAt(int x,int y) {", ui("  if (x < DIV_X)", "  if (sel == WIFI)"), "}",
        part("Weather.h"), "WeatherNow sample; WeatherNow Weather_Get(){return sample;}",
        "const char *Weather_SkyName(Sky){return \"CLEAR\";}",
        gadget("static constexpr int SKY_X", "static const int8_t COUNT_STEPS").replace(
            "Forecast_Draw(w, days);", "").replace(gadget("    WeatherFace f;", "    WeatherFaces_Draw(f);")
            + "    WeatherFaces_Draw(f);", "assert(false);"),
        part("Motion.cpp", "static bool ok", "static bool writeReg"),
        part("Motion.cpp", "static void toScreen", "static void sampleTask"),
        part("Motion.cpp", "bool Motion_Ok()", "uint32_t Motion_KnockCount"),
        "void move(uint8_t *b) {", part("Motion.cpp", "  float g[3]", "  TickType_t"),
        part("Motion.cpp", "    uint32_t now", "    uint32_t sec"), "}",
        part("Snowglobe.cpp", "static void update()", "  int sx, sy, px_"), "}",
        "bool Apps_TouchDown(int,int){++leaks;return consumeDown;}",
        part("TouchKeys.h"), "namespace wifiui {",
        "struct Credential {char ssid[33],password[64]; void clear(){*this={};}};",
        "enum class NetAction {Save}; struct Status {int revision;}; Status Net_Status(){return {};}",
        "bool Net_Submit(NetAction,int,const Credential*,int,bool){return true;}",
        "int saves; std::string savedName;",
        "const char *Net_SaveName(const char *s){++saves;savedName=s;return nullptr;}",
        part("WifiUi.cpp", "enum class Screen", "U8g2Canvas *page"),
        part("WifiUi.cpp", "Credential draft;", "void label("),
        part("WifiUi.cpp", "void submit(", "void keyGrid("),
        part("WifiUi.cpp", "bool typing()", "void tick("),
        part("WifiUi.cpp", "void type(", "void list("),
        "using namespace vfd;", part("WifiUi.cpp", "void tap(", "  if (screen == Screen::Wait)"), "}}",
        "void SettingsUi_Tap(int x,int y){if(wifiui::active())return wifiui::tap(x,y);++settingsTaps;tapAt(x,y);}",
        gadget("bool Gadget_TouchDown(", "  switch (g) {").replace(
            "bool physical)", "bool physical=true)"),
        "++leaks; lastGesture=int(g); if(g==Gesture::Tap) switch(state.mode){",
        gadget("        case Mode::Settings: SettingsUi_Tap", "        case Mode::Tools:"),
        "default: break;} }",
        part("../Touch349Board.cpp", "void Touch349Board::trackGesture", "// PWR:").replace("Touch349Board::", ""),
        "bool isolate_; uint32_t level_until_ms_,pwr_down_ms_; BootButton boot_;",
        gadget("bool Gadget_Alert()", "#endif"),
        "void setDisplayOn(bool on){gameTime::display(on);display_on_=on;}",
        part("../../../core/Board.h","enum class BrightnessRequest","class Board"),
        part("../Backlight.h"),
        "int &dim_pct_=board().dim; constexpr int LEVEL_SHOW_MS=1000;",
        "int now(){return 0;} void render(int){} void delay(int){}",
        "constexpr int LEDC_LOW_SPEED_MODE=0, LEDC_CHANNEL_1=1; int duty;",
        "void ledc_set_duty(int,int,int n){duty=n;} void ledc_update_duty(int,int){}",
        part("../Touch349Board.h","int lightPct()", "int brightness_pct_").replace(" const",""),
        part("../Touch349Board.cpp","void Touch349Board::setDuty","// Dims").replace("Touch349Board::",""),
        "void remoteBrightness(const std::string &value){",
        part("../../../core/net.cpp", "      int pct = 0;", "      board().setBrightness(pct,").replace(
            'server.send(400, "text/plain", "expected 5..100\\n");', ""),
        "setBrightness(pct, BrightnessRequest::Manual, true);}",
        part("ToolApps.cpp", "struct LampColor", "// hue 0..359").replace("board().setBrightness","setBrightness"),
        part("../Touch349Board.cpp","void Touch349Board::isolateContact","void Touch349Board::tick").replace("Touch349Board::",""),
        # Lamp lifecycle with the board driver and app lookup boundaries mocked.
        'const App APP_LAMP={"lamp","Lamp","Lamp",nullptr,false,true,lampEnter,lampExit,nullptr,lampGesture,lampTick,nullptr};',
        'const App other={"other","Other","Other",nullptr,false,true,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr};',
        'const App *find(const char *key, Mode &menu){menu=Mode::Tools; return !strcmp(key,"lamp") ? &APP_LAMP : &other;}',
        part("Apps.cpp", "bool Apps_Open(", "// Ends the app"),
        "bool unfold_next_,anim_,shown_,latch=true,drained;",
        "void collapse(bool){} void setPowerLatch(bool b){latch=b;} void Radio_Drain(){drained=true;}",
        part("../Touch349Board.cpp","void Touch349Board::setDisplayOn","void Touch349Board::deliberateWake")
            .replace("Touch349Board::","").replace("setDisplayOn(", "lampDisplay(").replace("powerOff(", "lampPowerOff("),
        part("../Touch349Board.cpp","void Touch349Board::setDim","void Touch349Board::isolateContact")
            .replace("Touch349Board::setDim","lampDim"),
        part("../Touch349Board.cpp","void Touch349Board::checkButtons","// A tap on the glass").replace("Touch349Board::",""),
        "void Gadget_Tick(const DateTime& now){",
        "if(!now.year && Gadget_Alert()) display_on_=true;",  # Pre-injected alerts in the access tests.
        gadget("  SettingsUi_Tick();", "  for (int i = 0; i < PAGE_COUNT;").replace("  SettingsUi_Tick();",""),
        "}",
        part("../Touch349Board.cpp","void Touch349Board::tick","void Touch349Board::accessTouch").replace("Touch349Board::",""),
        part("../Touch349Board.cpp","void Touch349Board::accessTouch","// Off:").replace("Touch349Board::",""),
        "bool poll(bool down,int x,int y){uint32_t now_ms=millis();{",
        part("../Touch349Board.cpp", "    auto &control = displayAccess::ui;\n    if (isolate_", "  return false;  // the gadget"),
        "return false;}"
    ]
    recovery = (root/"tools/prefs_transition.cpp").read_text()
    prod.append(recovery.replace("// PREFS",part("RetryPrefs.h"))
        .replace("// UI",ui("static const uint8_t CYCLES","\n") + "\n" + ui("static uint8_t startupOptions","bool SettingsUi_Holidays()") + ui("static void tapDancers","// A line of text"))
        .replace("// CYCLE",ui("    case CYCLE: {","    case HOLIDAYS:"))
        .replace("// GAME",part("GameRunner.cpp","void openPrefs()","void startRun()")
            + "bool new_hi; void score(uint32_t score){openPrefs();"
            + part("GameRunner.cpp","  if (prefs.ready && score","  Radio_Beep(ToneSource::RunnerHit") + "}")
        .replace("// LEVEL",part("ToolApps.cpp","static RetryPrefs tools_prefs","// Tilt of")
            + part("ToolApps.cpp","static bool levelGesture","// A builder")))
    fixture = (root / "tools/saver_contracts.cpp").read_text(encoding="utf8")
    Path(work, "test.cpp").write_text(fixture.replace("// PRODUCTION", "\n".join(prod)), encoding="utf8")
    subprocess.run(args[:1] + ["/DBOARD_TOUCH349"] + args[1:], cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=15)
    out = os.getenv("PHOSPHOR_PREVIEWS")
    if out:
        Path(out).mkdir(parents=True, exist_ok=True)
        for file in Path(work).glob("*.raw"):
            png(Path(out, file.stem+".png"), file.read_bytes())
