"""Run in the locked x64 venv with a new, empty output path outside the repo."""
import asyncio
import hashlib
import importlib.metadata as metadata
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zipfile

BASE = Path(__file__).resolve().parent
REPO = BASE.parent
sys.path.insert(0,str(BASE/"src"))
from pst import VERSION
from pst.settings import DEMO
from pst.smoke import exercise


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def copy_resources(dest, mode):
    licenses = dest/"licenses"
    licenses.mkdir()
    shutil.copy(REPO/"LICENSE",licenses/"Phosphor-GPL-3.txt")
    shutil.copy(Path(sys.base_prefix)/"LICENSE.txt",licenses/"Python.txt")
    report = ["PST "+VERSION+" "+mode+" / private evaluation only",
              "Build environment (includes tools and test-only dependencies)",
              "CPython "+sys.version+" https://www.python.org/"]
    for dist in sorted(metadata.distributions(),key=lambda d:d.name.lower()):
        report.append(f"{dist.name} {dist.version} https://pypi.org/project/{dist.name}/{dist.version}/")
        for entry in dist.files or []:
            if entry.name.lower().startswith(("license","copying","notice","authors")):
                if ".." in entry.parts or entry.is_absolute():
                    raise ValueError(entry)
                target = licenses/dist.name/str(entry)
                target.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(dist.locate_file(entry),target)
    if mode=="practice":
        report.append("pyserial and esptool are excluded from the compiled application.")
    (licenses/"inventory.txt").write_text("\n".join(report),encoding="utf8")
    manual = dest/"manual"
    manual.mkdir()
    html = (BASE/"manual/index.html").read_text(encoding="utf8")
    if mode!="practice":
        import re
        notice = ("Identification only • Reads public device information after consent. No installation. "
                  "Use a USB-C data cable and follow the prompts. The installation guide below is for a separate build."
                  if mode=="identify" else "Commissioned edition • Use only with a compatible Wavy and the approved package. "
                  "Screenshots show simulated examples. Use a USB-C data cable, never COM8 by assumption.")
        html = re.sub("<aside>.*?</aside>","<aside>"+notice+"</aside>",html)
        html = html.replace("Practice field guide","Windows field guide").replace(
            "No Python installation, network or cable is needed.","Use a USB-C data cable. No Python installation or network is needed.")
    (manual/"index.html").write_text(html,encoding="utf8")
    shutil.copy(REPO/"docs/pst/case-a.svg",manual)
    asyncio.run(exercise(manual))
    source = dest/"source"
    paths = [BASE/"christmas.py",BASE/"main.py",BASE/"package_windows.py",BASE/"README.md",
             BASE/"windows.lock",BASE/"windows-hashed.lock",BASE/"requirements.txt",BASE/"manual/index.html",
             REPO/"LICENSE",REPO/"docs/pst/case-a.svg",*BASE.glob("src/pst/*.py"),
             *BASE.glob("tests/*.py"),*REPO.glob("docs/pst/*.schema.json")]
    for path in paths:
        target = source/path.relative_to(REPO)
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(path,target)


def main(out, mode="practice", *inputs):
    if (not DEMO or os.name!="nt" or sys.prefix==sys.base_prefix or struct.calcsize("P")!=8
            or sys.version_info[:3]!=(3,14,6) or out.is_relative_to(REPO)):
        raise SystemExit("Use the locked Windows x64 practice venv and output outside checkout.")
    versions = {f"{d.name.lower()}=={d.version}" for d in metadata.distributions()}
    if versions!=set((BASE/"windows.lock").read_text().lower().splitlines()):
        raise SystemExit("Environment differs from windows.lock")
    import re
    from pst.release import stage
    if mode not in ("practice","identify","commissioned"):
        raise SystemExit("Unknown edition")
    out.mkdir()
    pin = None
    if mode=="identify":
        if len(inputs)!=1 or not re.fullmatch("[a-f0-9]{64}",inputs[0]):
            raise SystemExit("Expected independently verified chip digest")
        pin = inputs[0]
    elif mode=="commissioned":
        release,public,signer,unit_digest,manifest_digest = inputs
        pin = stage(Path(release),out/"release",bytes.fromhex(public),signer,unit_digest,manifest_digest)
    elif inputs:
        raise SystemExit("Practice accepts no release inputs")
    (out/"pst_build_pin.py").write_text(f"MODE = {mode!r}\nPIN = {pin!r}\n",encoding="utf8")
    os.environ["PYINSTALLER_CONFIG_DIR"] = str(out/"cache")
    cmd = [sys.executable,"-B","-m","PyInstaller","--onedir","--console","--noupx",
           "--name","PST","--specpath",str(out),"--workpath",str(out/"work"),
           "--distpath",str(out/"dist"),"--paths",str(BASE/"src"),
           "--collect-all","textual","--collect-all","jsonschema_specifications",
           "--collect-all","rich","--collect-all","pygments",
           "--paths",str(out),"--hidden-import","pst_build_pin",
           "--add-data",str(REPO/"docs/pst/*.schema.json")+";docs/pst",str(BASE/"main.py")]
    if mode=="practice":
        cmd[-1:-1] = ["--exclude-module","esptool","--exclude-module","serial"]
    else:
        cmd[-1:-1] = ["--collect-all","esptool","--collect-all","serial","--collect-all","esp_pylib"]
        if mode=="commissioned":
            cmd[-1:-1] = ["--add-data",str(out/"release")+";release"]
    with (out/"build.log").open("w") as log:
        subprocess.run(cmd,cwd=out,stdout=log,stderr=subprocess.STDOUT,check=True)
    dest = out/"dist/PST"
    copy_resources(dest,mode)
    subprocess.run([dest/"PST.exe","--self-test"],cwd=dest,check=True,timeout=100)
    items = sorted(p for p in dest.rglob("*") if p.is_file())
    listing = dest/"SHA256SUMS.txt"
    listing.write_text("".join(sha(p)+"  "+p.relative_to(dest).as_posix()+"\n" for p in items),
                       encoding="utf8")
    archive = out/("PST-"+VERSION+"-"+mode+"-win64.zip")
    with zipfile.ZipFile(archive,"x",compression=zipfile.ZIP_DEFLATED) as z:
        for path in items+[listing]:
            z.write(path,path.relative_to(dest.parent))
    print(archive,archive.stat().st_size,sha(archive))


if __name__=="__main__":
    main(Path(sys.argv[1]).resolve(),*sys.argv[2:])
