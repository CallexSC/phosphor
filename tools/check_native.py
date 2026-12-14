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
predicate = radio[radio.index("static bool ownsStream"):radio.index("static void radioTask")]
enum = re.search("enum class RadioState[^;]+;", body(gadget / "Radio.h"))[0]
production = "\n".join([enum, predicate, "void dispatch() { int retries = 0;" + commands + "}",
                        body(core / "Station.h"), body(core / "ProfileStore.cpp"),
                        body(core / "Station.cpp")])
test = (root / "tools/native_contracts.cpp").read_text(encoding="utf-8")
vs = Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio"
vc = sorted(vs.glob("*/*/VC/Tools/MSVC/*"))[-1]
kits = Path(os.environ["ProgramFiles(x86)"]) / "Windows Kits/10"
sdk = sorted((kits / "Include").glob("10.*"))[-1]
lib = kits / "Lib" / sdk.name
with tempfile.TemporaryDirectory() as work:
    Path(work, "test.cpp").write_text(test.replace("// PRODUCTION", production), encoding="utf-8")
    cl = vc / "bin/Hostx64/x64/cl.exe"
    subprocess.run([cl, "/nologo", "/utf-8", "/EHsc", "/std:c++17", "/DCORE_DEBUG_LEVEL=0",
                    f"/I{vc}/include", f"/I{sdk}/ucrt", f"/I{sdk}/shared", f"/I{sdk}/um",
                    "test.cpp", "/link", f"/LIBPATH:{vc}/lib/x64", f"/LIBPATH:{lib}/ucrt/x64",
                    f"/LIBPATH:{lib}/um/x64"], cwd=work, check=True)
    subprocess.run([Path(work, "test.exe")], cwd=work, check=True, timeout=10)
print("Native ownership, foreground recovery, failed save and erase tests passed.")
