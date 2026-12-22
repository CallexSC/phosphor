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


def copy_resources(dest):
    licenses = dest/"licenses"
    licenses.mkdir()
    shutil.copy(REPO/"LICENSE",licenses/"Phosphor-GPL-3.txt")
    shutil.copy(Path(sys.base_prefix)/"LICENSE.txt",licenses/"Python.txt")
    report = ["PST "+VERSION+" practice / private evaluation only",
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
    report.append("pyserial and esptool are excluded from the compiled application.")
    (licenses/"inventory.txt").write_text("\n".join(report),encoding="utf8")
    manual = dest/"manual"
    manual.mkdir()
    shutil.copy(BASE/"manual/index.html",manual)
    shutil.copy(REPO/"docs/pst/case-a.svg",manual)
    asyncio.run(exercise(manual))
    source = dest/"source"
    paths = [BASE/"main.py",BASE/"package_windows.py",BASE/"README.md",
             BASE/"windows.lock",BASE/"requirements.txt",BASE/"manual/index.html",
             REPO/"LICENSE",REPO/"docs/pst/case-a.svg",*BASE.glob("src/pst/*.py"),
             *BASE.glob("tests/*.py"),*REPO.glob("docs/pst/*.schema.json")]
    for path in paths:
        target = source/path.relative_to(REPO)
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(path,target)


def main(out):
    if (not DEMO or os.name!="nt" or sys.prefix==sys.base_prefix or struct.calcsize("P")!=8
            or sys.version_info[:3]!=(3,14,6) or out.is_relative_to(REPO)):
        raise SystemExit("Use the locked Windows x64 practice venv and output outside checkout.")
    versions = {f"{d.name.lower()}=={d.version}" for d in metadata.distributions()}
    if versions!=set((BASE/"windows.lock").read_text().lower().splitlines()):
        raise SystemExit("Environment differs from windows.lock")
    out.mkdir()
    os.environ["PYINSTALLER_CONFIG_DIR"] = str(out/"cache")
    cmd = [sys.executable,"-B","-m","PyInstaller","--onedir","--console","--noupx",
           "--name","PST","--specpath",str(out),"--workpath",str(out/"work"),
           "--distpath",str(out/"dist"),"--paths",str(BASE/"src"),
           "--collect-all","textual","--collect-all","jsonschema_specifications",
           "--collect-all","rich","--collect-all","pygments",
           "--exclude-module","esptool","--exclude-module","serial",
           "--add-data",str(REPO/"docs/pst/*.schema.json")+";docs/pst",str(BASE/"main.py")]
    with (out/"build.log").open("w") as log:
        subprocess.run(cmd,cwd=out,stdout=log,stderr=subprocess.STDOUT,check=True)
    dest = out/"dist/PST"
    copy_resources(dest)
    subprocess.run([dest/"PST.exe","--self-test"],cwd=dest,check=True,timeout=100)
    items = sorted(p for p in dest.rglob("*") if p.is_file())
    listing = dest/"SHA256SUMS.txt"
    listing.write_text("".join(sha(p)+"  "+p.relative_to(dest).as_posix()+"\n" for p in items),
                       encoding="utf8")
    archive = out/("PST-"+VERSION+"-practice-win64.zip")
    with zipfile.ZipFile(archive,"x",compression=zipfile.ZIP_DEFLATED) as z:
        for path in items+[listing]:
            z.write(path,path.relative_to(dest.parent))
    print(archive,archive.stat().st_size,sha(archive))


if __name__=="__main__":
    main(Path(sys.argv[1]).resolve())
