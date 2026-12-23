from pathlib import Path, PurePosixPath
from html.parser import HTMLParser
from urllib.parse import urlsplit, unquote
import hashlib, json, os, re, shutil, struct, subprocess, sys, tempfile, zipfile, zlib
from xml.etree import ElementTree as ET
from PIL import Image

BASE = Path(__file__).resolve().parent.parent
ROOT = BASE.parent
WAVY = BASE / "Wavy"
WORK = BASE / "work"
FW = WAVY / "Firmware"
GUIDE = WAVY / "Update" / "FLASHING_GUIDE.md"
COMMIT = "7134d858b3adf13ff285afb1412578ae2b5eb2f9"
def digest(b): return hashlib.sha256(b).hexdigest()
def sha(p): return digest(p.read_bytes())
def members(z):
    return {PurePosixPath(n).name:n for n in z.namelist() if not n.endswith("/")}
def check_firmware(folder):
    with zipfile.ZipFile(BASE/"Christmas-GM-RC1.zip") as z:
        original=members(z)
        assert set(original)=={p.name for p in folder.iterdir()}
        for name,member in original.items():
            assert folder.joinpath(name).read_bytes()==z.read(member), name
    m=json.loads(folder.joinpath("firmware.json").read_text(encoding="utf-8"))
    assert m["sourceCommit"]==COMMIT
    assert m["version"]=="v2.0.3-126-g7134d85"
    for c in m["components"]:
        p=folder/c["filename"]
        assert p.stat().st_size==c["size"] and sha(p)==c["sha256"]
    return m

class Doc(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.ids=[]; self.refs=[]; self.blocks=[]; self.in_pre=False; self.pre=""
    def handle_starttag(self,tag,attrs):
        a=dict(attrs)
        if a.get("id"): self.ids.append(a["id"])
        for attr in ("href","src"):
            if a.get(attr): self.refs.append((tag,attr,a[attr]))
        if tag=="pre": self.in_pre=True; self.pre=""
    def handle_endtag(self,tag):
        if tag=="pre":
            self.blocks.append(self.pre); self.in_pre=False
    def handle_data(self,data):
        if self.in_pre: self.pre+=data

def audit_html(root):
    docs={}
    for p in root.rglob("*.html"):
        d=Doc(); d.feed(p.read_text(encoding="utf-8")); docs[p.resolve()]=d
        assert len(d.ids)==len(set(d.ids)), ("duplicate ids",p)
    count=0
    for p,d in docs.items():
        for tag,attr,url in d.refs:
            parts=urlsplit(url)
            if parts.scheme or parts.netloc:
                assert attr=="href" and tag=="a" and parts.scheme=="https", (p,url)
                continue
            target=(p.parent/unquote(parts.path)).resolve() if parts.path else p
            assert target.is_relative_to(root.resolve()) and target.is_file(), (p,url)
            if parts.fragment and target in docs:
                assert unquote(parts.fragment) in docs[target].ids,(p,url)
            count+=1
    return docs,count

def test_compatibility():
    code=re.search(r"\$check = @'\n(.*?)\n'@ \| python -", GUIDE.read_text(encoding="utf-8"),re.S).group(1)
    image=ROOT/".git"/"development-4d42d7e"/"phosphor-full.bin"
    old=bytearray(image.read_bytes())
    assert len(old)==0x1000000
    old_assets=(image.parent/"assets.bin").read_bytes()
    assert digest(old_assets)=="2f2bf1b6ff4eb71e53026e84f0ee0343dfebcf046717fdb21072772eb80e52c4"
    old[0x910000:0x910000+len(old_assets)]=old_assets
    new=bytearray(old); new[0x10000:0x10000+(FW/"firmware.ino.bin").stat().st_size]=(FW/"firmware.ino.bin").read_bytes()
    asset=(FW/"assets.bin").read_bytes()
    new[0x910000:0x910000+len(asset)]=asset
    hybrid=bytearray(old); hybrid[0x910000:0x910000+len(asset)]=asset
    alt=bytearray(new)
    alt[0x490000:0x490000+(FW/"firmware.ino.app1.bin").stat().st_size]=(FW/"firmware.ino.app1.bin").read_bytes()
    seq=2
    selector=bytearray(b"\xff"*32)
    struct.pack_into("<I",selector,0,seq)
    struct.pack_into("<I",selector,24,2)
    struct.pack_into("<I",selector,28,zlib.crc32(selector[:4],0xffffffff))
    alt[0xf000:0xf020]=selector
    bad=bytearray(new);bad[0x8000]^=1
    bad_ota=bytearray(new);bad_ota[0xe01c]^=1
    bad_enroll=bytearray(new);bad_enroll[0xff0000]=0
    bad_app=bytearray(new);bad_app[0x10000]^=1
    bad_assets=bytearray(new);bad_assets[0x910000]^=1
    cases=[("original",old,"app0 DIFFERENT"),("RC1",new,"app0 MATCH"),("original + RC1 assets",hybrid,"app0 MATCH"),("app1 selected",alt,"app1 MATCH"),("wrong table",bad,None),("bad selector CRC",bad_ota,None),("reserved storage used",bad_enroll,None),("unknown app",bad_app,None),("unknown assets",bad_assets,None)]
    with tempfile.TemporaryDirectory(dir=WORK) as tmp:
        p=Path(tmp)/"synthetic.bin"
        for name,data,expected in cases:
            p.write_bytes(data)
            env=dict(os.environ,WAVY_BACKUP=str(p),WAVY_FIRMWARE=str(FW))
            r=subprocess.run([sys.executable,"-c",code],env=env,capture_output=True,text=True)
            if expected: assert r.returncode==0 and r.stdout.strip()==expected,(name,r.stdout,r.stderr)
            else: assert r.returncode!=0 and r.stderr.startswith("STOP:"),(name,r.stdout,r.stderr)
            print("Compatibility:",name,"PASS")
    return len(cases)

def archive(root,path,prefix):
    with zipfile.ZipFile(path,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(root.rglob("*")):
            if p.is_file(): z.write(p,prefix+"/"+p.relative_to(root).as_posix())
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None

def extract(path,dest):
    with zipfile.ZipFile(path) as z:
        for n in z.namelist():
            t=(dest/n).resolve()
            assert t.is_relative_to(dest.resolve()),n
        z.extractall(dest)

def verify_sums(root):
    lines=(root/"SHA256SUMS.txt").read_text(encoding="utf-8").splitlines()
    names=set()
    for line in lines:
        h,name=line.split("  ",1); p=root/name
        assert h==sha(p),name
        names.add(name)
    assert names=={p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file() and p.name!="SHA256SUMS.txt"}
    return len(names)

def main():
    check_firmware(FW)
    shotindex=json.loads((WORK/"selected_screenshots.json").read_text(encoding="utf-8"))
    shotdir=WAVY/"Manual"/"assets"/"screenshots"
    assert set(shotindex)=={p.name for p in shotdir.glob("*.png")}
    for n,v in shotindex.items():
        assert v["manifest_match"] and sha(shotdir/n)==v["sha256"]
        with Image.open(shotdir/n) as im: assert im.size==(640,172); im.verify()
    for p in (WAVY/"Manual"/"assets"/"illustrations").glob("*.svg"): ET.parse(p)
    docs,links=audit_html(WAVY)
    commands=re.findall(r"```powershell\n(.*?)```",GUIDE.read_text(encoding="utf-8"),re.S)
    assert docs[(WAVY/"Update/index.html").resolve()].blocks==commands
    assert docs[(WAVY/"Manual/index.html").resolve()].blocks==commands
    (WORK/"powershell_blocks.json").write_text(json.dumps(commands),encoding="utf-8")
    count=test_compatibility()
    source=WAVY/"Source"/"Phosphor_source_7134d85.zip"
    tracked=["firmware","libraries","assets","tools/CompilerLog.ps1","tools/pack_assets.py","tools/startup_assets.py","tools/check_crash_privacy.py","build.ps1","build.sh","LICENSE","README.md"]
    subprocess.run(["git","archive","--format=zip","--prefix=Phosphor-source/","--output="+str(source),COMMIT,*tracked],cwd=ROOT,check=True)
    with zipfile.ZipFile(source) as z:
        assert z.testzip() is None
        assert not any(n.endswith("/secrets.h") or "/docs/" in n or "/companion/" in n for n in z.namelist())
        (WAVY/"Source"/"LICENSE.txt").write_bytes(z.read("Phosphor-source/LICENSE"))
    full=BASE/"Phosphor_Christmas_Magic_2026.zip"
    standalone=BASE/"Phosphor_Christmas_Magic_Manual.zip"
    shutil.copyfile(GUIDE,BASE/"FLASHING_GUIDE.md")
    sums=WAVY/"SHA256SUMS.txt"
    sums.write_text("".join(f"{sha(p)}  {p.relative_to(WAVY).as_posix()}\n" for p in sorted(WAVY.rglob("*")) if p.is_file() and p!=sums),encoding="utf-8")
    archive(WAVY,full,"Wavy")
    archive(WAVY/"Manual",standalone,"Manual")
    verify=Path(tempfile.mkdtemp(prefix="verified-",dir=WORK))
    extract(full,verify/"full"); extract(standalone,verify/"standalone")
    ext=verify/"full"/"Wavy"; manual=verify/"standalone"/"Manual"
    files=verify_sums(ext); check_firmware(ext/"Firmware")
    audit_html(ext); audit_html(manual)
    assert sha(ext/"Update"/"FLASHING_GUIDE.md")==sha(BASE/"FLASHING_GUIDE.md")
    for p in manual.rglob("*"):
        if p.is_file(): assert p.read_bytes()==(ext/"Manual"/p.relative_to(manual)).read_bytes()
    results={"verified_extract":str(verify),"firmware_members":10,"firmware_components":6,"screenshots":len(shotindex),"svg_count":len(list((WAVY/"Manual"/"assets"/"illustrations").glob("*.svg"))),"local_links":links,"guide_commands":len(commands),"compatibility_cases":count,"files":files,"deliverables":{p.name:{"size":p.stat().st_size,"sha256":sha(p)} for p in (full,standalone,BASE/"FLASHING_GUIDE.md")}}
    (WORK/"verification.json").write_text(json.dumps(results,indent=2),encoding="utf-8")
    print(json.dumps(results,indent=2))

if __name__=="__main__": main()
