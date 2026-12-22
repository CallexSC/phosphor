"""Compile production state logic with local MSVC and fake peripheral calls."""
import os
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / "firmware/src"
core = src / "core"
gadget = src / "boards/touch349/gadget"


def body(path):
    return re.sub(r"^#(?:include|pragma).*", "", path.read_text(encoding="utf-8"), flags=re.M)


radio = body(gadget / "Radio.cpp")
commands = radio[radio.index("if (cmd_pending) {"):radio.index("bool streaming = ownsStream")]
predicate = radio[radio.index("static bool ownsStream"):radio.index("void Radio_Drain()")]
enum = re.search("enum class RadioState[^;]+;", body(gadget / "Radio.h"))[0]
production = "\n".join([body(gadget / "StorageRevision.h"), body(gadget / "DisplayTime.h"), enum, predicate, "void dispatch() { int retries = 0;" + commands + "}",
                        body(core / "Station.h"), body(core / "ProtectedStore.h"), body(core / "ProfileStore.cpp"),
                        body(core / "Station.cpp")])
test = (root / "tools/native_contracts.cpp").read_text(encoding="utf-8")
agenda = gadget / "AgendaData.h"
# MSVC rename cannot replace an existing file. Use same-directory replacement.
production += "\n" + body(src / "hw/RtcCalendar.h") + body(src / "hw/CivilTime.h")
production += body(agenda).replace("/fs/", "").replace("rename(tmp,", "replaceFile(tmp,")
settings = body(gadget / "Settings.cpp")
helpers = settings[settings.index("enum class FileResult"):settings.index("static bool save(")]
begin = settings[settings.index("void begin()"):settings.index("String text()")]
production += "\nnamespace migrationTest {\n" + helpers.replace("/fs/", "").replace(
    "rename(tmp,", "replaceFile(tmp,") + begin + "\n}\n"
session = body(gadget / "Agenda.cpp")
production += "\nnamespace agenda {\n" + body(gadget / "AgendaPage.h").split("namespace agenda {")[1].rsplit("}", 1)[0]
production += session[session.index("enum class View"):session.index("  bool start()")]
production += session[session.index("  const char *change("):session.index("  void poll()")] + "};\n}\n"
vs = Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio"
vc = sorted(vs.glob("*/*/VC/Tools/MSVC/*"))[-1]
kits = Path(os.environ["ProgramFiles(x86)"]) / "Windows Kits/10"
sdk = sorted((kits / "Include").glob("10.*"))[-1]
lib = kits / "Lib" / sdk.name
with tempfile.TemporaryDirectory() as work:
    Path(work, "test.cpp").write_text(test.replace("// PRODUCTION", production), encoding="utf-8")
    cl = vc / "bin/Hostx64/x64/cl.exe"
    args = [cl, "/nologo", "/utf-8", "/EHsc", "/std:c++17", "/DCORE_DEBUG_LEVEL=0",
                    f"/I{vc}/include", f"/I{sdk}/ucrt", f"/I{sdk}/shared", f"/I{sdk}/um",
                    "test.cpp", "kernel32.lib", "/link", f"/LIBPATH:{vc}/lib/x64", f"/LIBPATH:{lib}/ucrt/x64",
                    f"/LIBPATH:{lib}/um/x64"]
    for flags in ([], ["/DPHOSPHOR_REQUIRE_PROTECTED_NVS"]):
        subprocess.run(args[:1] + flags + args[1:], cwd=work, check=True)
        subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=10)
    vendor = body(root / "libraries/ESP32-audioI2S/src/Audio.cpp")
    def segment(s, start, end):
        return s[s.index(start):s.index(end, s.index(start))]
    watch = segment(radio, "if (decoded.exchange", "\n    }\n    if (beepActive")
    lifecycle = (root / "tools/audio_transition.cpp").read_text()
    for key, code in {
        "STATE": enum + segment(radio,"static std::atomic<bool> cmd_pending","static volatile int volume_pct")
            + "\n" + segment(radio,"#define STALL_RECONNECT_MS","#define AMP_OFF")
            + body(gadget/"RadioDancers.h"),
        "PCM": segment(radio,"static std::atomic<bool> decoded","// ---------- stream"),
        "ENGINE": segment(vendor,"uint32_t Audio::stopSong()", "\n}") + "\n}\n"
            + segment(vendor,"void IRAM_ATTR Audio::playChunk()", "void Audio::loop()")
            + segment(vendor,"void Audio::performAudioTask()", "uint32_t Audio::getHighWatermark"),
        "COMMANDS": segment(radio,"static void connect(int","void Radio_Drain()")
            + segment(radio,"void Radio_Play(int","String Radio_Title()")
            + segment(body(gadget/"RadioFace.cpp"),"static radioDancers::Style currentDancers()", "int RadioFace_TextEnd"),
        "POLL": commands + "if(ownsStream(rstate)){"+watch+"}",
    }.items():
        lifecycle = lifecycle.replace("// "+key,code)
    Path(work,"test.cpp").write_text(lifecycle,encoding="utf-8")
    subprocess.run(args,cwd=work,check=True)
    subprocess.run([Path(work,"test.exe")],cwd=work,check=True,timeout=10)
    snow = body(gadget / "Snowglobe.cpp")
    px = body(gadget/"Px.h") + "\nnamespace px {\n" + segment(body(gadget/"Px.cpp"),"void rect(", "// --- themes") + "}"
    draw = (root/"tools/snow_transition.cpp").read_text().replace("// PX",px)
    Path(work,"test.cpp").write_text(draw.replace("// SNOW",snow.replace("#ifdef BOARD_TOUCH349","#if 1")),encoding="utf-8")
    subprocess.run(args,cwd=work,check=True)
    for position in "123":
        subprocess.run([Path(work,"test.exe"),position],cwd=work,check=True,timeout=10)
    diag = body(core / "Diagnostics.cpp")
    queue = body(core / "Diagnostics.h") + "\n" + diag[:diag.index("bool emit(")] + "}\n"
    queue += diag[diag.index("void Diag_Memory("):diag.index("void Diag_Stack(")]
    fixture = (root / "tools/round10_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// QUEUE", queue)
        .replace("// ALLOCATE", snow[snow.index("struct Flake"):snow.index("static int spawned")])
        .replace("// LIMITS", radio[radio.index("#define STALL_RECONNECT_MS"):radio.index("#define AMP_OFF")])
        .replace("// WATCH", radio[radio.index("if (decoded.exchange"):radio.index("\n    }\n    if (beepActive", radio.index("if (decoded.exchange"))]),
        encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=10)
    ui = body(gadget / "SettingsUi.cpp")
    net = body(core / "net.cpp")
    identity = net[net.index("static bool normalizeName"):net.index("static bool authorized")]
    crc = test[test.index("uint32_t esp_crc32_le"):test.index("#define strncasecmp")]
    startup = "\n".join([identity, body(core / "Release.h"), body(gadget / "Startup.h"),
                         body(gadget / "StartupMovie.h"),
                         body(gadget / "Startup.cpp"),
                         ui[ui.index("static uint8_t startupOptions"):ui.index("static void openPrefs()")] + ui[ui.index("uint8_t SettingsUi_Startup()"):ui.index("int SettingsUi_CycleMin()")]])
    fixture = (root / "tools/startup_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// CRC", crc).replace("// PRODUCTION", startup), encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    gifs = os.getenv("PHOSPHOR_TEST_GIFS")
    if gifs:
        from startup_assets import sources
        from PIL import Image
        import sys
        from struct import unpack_from
        pack = Path(work, "local.bin")
        subprocess.run([sys.executable, "-B", root / "tools/pack_assets.py", root / "assets", pack, "test", gifs], check=True)
        data = pack.read_bytes()
        for i in range(unpack_from("<H", data, 6)[0]):
            name, offset, size = unpack_from("<24sII", data, 28 + i * 32)
            if name.startswith((b"crash", b"cereal")):
                Path(work, name.rstrip(b"\0").decode()).write_bytes(data[offset:offset+size])
    else:
        from startup_assets import encode
        for name, count in (("crash", 52), ("cereal", 25)):
            seq = [((80, 90, 80)[i % 3], bytes([i % 16]) * (640*172)) for i in range(count)]
            Path(work, name).write_bytes(encode(seq, list(range(16)), count//2))
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=30)
    if gifs:
        for name, rgb in sources(gifs):
            output = Path(work, name + ".raw").read_bytes()
            expected = Image.frombytes("RGB", rgb.size, output, "raw", "BGR;16")
            # Compare at panel precision, independent of indexed encoding.
            if any((a >> bits) != (b >> bits) for a, b, bits in
                   zip(rgb.tobytes(), expected.tobytes(), (3, 2, 3) * (640 * 172))):
                raise ValueError(name)
            if name in ("crash26", "cereal12"):
                previews = root / ".git/round11-local"
                previews.mkdir(exist_ok=True)
                expected.save(previews / (name + ".png"))
        print("All 77 production frames match source RGB565")
    # Exercise the actual RGB565 renderer and input paths with deterministic peripherals.
    from saver_fixture import run_saver
    run_saver(root, work, args, body)
    adc = body(src / "hw/adc_bsp.cpp")
    tone = re.search("enum class ToneSource[^;]+;", body(gadget / "Radio.h"))[0]
    lab = "\n".join([tone, radio[radio.index("static portMUX_TYPE beep_mux"):radio.index("// Called by the audio library")],
                     body(gadget.parent / "Backlight.h"), body(gadget.parent / "WakeGuard.h"),
                     body(src / "hw/RtcCalendar.h"), body(gadget / "Location.h"), body(src / "hw/adc_bsp.h"), adc[adc.index("float Adc_GetBatteryVoltage"):]])
    clock = net[net.index("enum class Source"):net.index("// Arduino event callback")]
    clock += net[net.index("static constexpr uint32_t witness"):net.index("static void networkTask")]
    clock += "void boot() {" + net[net.index("  int64_t boot ="):net.index("  Diag_Event(DiagEvent::RtcRead")] + "}"
    lab += (root / "tools/clock_contracts.cpp").read_text().replace("// CLOCK", clock)
    fixture = (root / "tools/lab_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// PRODUCTION", lab), encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=10)
    media = crc + body(root / "libraries/ESP32-audioI2S/src/LocalDecode.h") + "\n".join(body(gadget / n) for n in
        ("MusicIndex.h", "MediaCard.h", "MediaCard.cpp", "LocalPlayer.h", "LocalPlayer.cpp"))
    def section(name, start, end):
        code = body(gadget / name)
        return code[code.index(start):code.index(end, code.index(start))]

    media += "\n".join([body(gadget / name) for name in ("Vfd.h", "VfdFont.h", "Vfd.cpp")] + [
        "namespace px {", section("Px.h", "constexpr uint16_t rgb", "\n"),
        section("Px.h", "enum class Theme", "\n"), "void setTheme(Theme) {} }",
        section("Theme.h", "namespace theme", "Id fromName"), "}",
        section("Theme.cpp", "namespace theme", "void begin("),
        section("Theme.cpp", "Id current()", "Id fromName("),
        section("Theme.cpp", "void decorate()", "}  // namespace theme"), "}",
        section("Gadget.h", "enum class Gesture", "void Gadget_Begin"),
        section("Apps.h", "struct App {", "// Menu pages:"), body(gadget / "Md349.cpp")])
    # Share the production RGB565 renderer and clock with the Agenda viewer.
    view = "\n".join([body(gadget / "DisplayTime.h"), body(src / "hw/RtcCalendar.h"),
                      body(src / "hw/CivilTime.h"), body(gadget / "TouchKeys.h"), body(gadget / "StorageRevision.h"),
                      test[test.index("#include <io.h>"):test.index("uint32_t esp_crc32_le")],
                      body(agenda).replace("/fs/", "view-").replace("rename(tmp,", "replaceFile(tmp,"),
                      "namespace agenda {", section("Agenda.cpp", "enum class View", "struct Session"),
                      "struct Session { Editor editor; Store store;",
                      "bool ready, paired; int listener; char host[24], token[17];",
                      "void stop(){listener=-1;} bool start(){return false;} };",
                      "namespace { using namespace vfd;",
                      section("Agenda.cpp", "Session *session;", "void enter()"),
                      section("Agenda.cpp", "uint32_t interval()", "const App APP_AGENDA"),
                      "namespace agenda {void enter(){} void leave(){} void tick(){}}",
                      "namespace editorDispatch {",
                      section("Agenda.cpp", "const App APP_AGENDA", "#endif"),
                      "auto *cur=&APP_AGENDA; struct {int mode;} state;",
                      "bool pausedGame(){return false;} void syncPage(){} bool Apps_Page(int){return true;} void Apps_Close(){abort();}",
                      section("Apps.cpp", "bool Apps_Gesture(", "bool Apps_TouchDown("), "}"])
    media += (root / "tools/agenda_view.cpp").read_text(encoding="utf-8").replace("// VIEW", view)
    fixture = (root / "tools/media_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// PRODUCTION", media).replace(
        "// DIAGNOSTICS", body(core / "Diagnostics.h")), encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=30)
    if out := os.getenv("PHOSPHOR_PREVIEWS"):
        from saver_fixture import png
        for file in Path(work).glob("*.raw"):
            if not file.name.startswith(("md349-", "agenda-")):
                continue
            png(Path(out, file.stem+".png"), file.read_bytes())
print("Native ownership, recovery, storage, civil time and appointment checks passed.")
