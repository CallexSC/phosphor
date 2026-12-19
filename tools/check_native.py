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
production = "\n".join([body(gadget / "DisplayTime.h"), enum, predicate, "void dispatch() { int retries = 0;" + commands + "}",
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
production += session[session.index("struct Session {"):session.index("  bool start()")]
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
    ui = body(gadget / "SettingsUi.cpp")
    net = body(core / "net.cpp")
    identity = net[net.index("static bool normalizeName"):net.index("static bool authorized")]
    startup = "\n".join([identity, body(core / "Release.h"), body(gadget / "Startup.h"),
                         body(gadget / "Startup.cpp"),
                         ui[ui.index("static uint8_t startupOptions"):ui.index("int SettingsUi_CycleMin()")]])
    fixture = (root / "tools/startup_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// PRODUCTION", startup), encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=10)
    # Exercise the actual RGB565 renderer and input paths with deterministic peripherals.
    from saver_fixture import run_saver
    run_saver(root, work, args, body)
    adc = body(src / "hw/adc_bsp.cpp")
    tone = re.search("enum class ToneSource[^;]+;", body(gadget / "Radio.h"))[0]
    lab = "\n".join([tone, radio[radio.index("static portMUX_TYPE beep_mux"):radio.index("// Called by the audio library")],
                     body(gadget.parent / "Backlight.h"), body(gadget.parent / "WakeGuard.h"),
                     body(src / "hw/RtcCalendar.h"), body(gadget / "Location.h"), adc[adc.index("float Adc_GetBatteryVoltage"):]])
    clock = net[net.index("enum class Source"):net.index("// Arduino event callback")]
    clock += net[net.index("static constexpr uint32_t witness"):net.index("static void networkTask")]
    clock += "void boot() {" + net[net.index("  int64_t boot ="):net.index("  Diag_Event(DiagEvent::RtcRead")] + "}"
    lab += (root / "tools/clock_contracts.cpp").read_text().replace("// CLOCK", clock)
    fixture = (root / "tools/lab_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// PRODUCTION", lab), encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=10)
    crc = test[test.index("uint32_t esp_crc32_le"):test.index("#define strncasecmp")]
    media = crc + body(root / "libraries/ESP32-audioI2S/src/LocalDecode.h") + "\n".join(body(gadget / n) for n in
        ("MusicIndex.h", "MediaCard.h", "MediaCard.cpp", "LocalPlayer.h", "LocalPlayer.cpp"))
    fixture = (root / "tools/media_contracts.cpp").read_text(encoding="utf-8")
    Path(work, "test.cpp").write_text(fixture.replace("// PRODUCTION", media), encoding="utf-8")
    subprocess.run(args, cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=30)
print("Native ownership, recovery, storage, civil time and appointment checks passed.")
