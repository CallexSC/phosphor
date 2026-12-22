"""Validate a known practice ZIP in a temporary local Windows profile."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import zipfile
import xml.etree.ElementTree as ET
from html.parser import HTMLParser

EXPECTED = "d733f441d449da9d064105e0fe2fcf8b91af45ea8e1e35de555de6ade4e9fc72"
FT06B = "715f0ac52d2ce8124795fa9d88361a163d20f9894ec47893ac8113083ddffce5"


class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.targets = set()
        self.urls = []

    def handle_starttag(self, tag, attrs):
        for name,value in attrs:
            if name=="id":
                self.targets.add(value)
            if name in ("src","href"):
                self.urls.append((tag,value))


def check(ok):
    if not ok:
        raise RuntimeError("Acceptance check failed")


def accept(archive):
    check(os.name=="nt" and hashlib.sha256(archive.read_bytes()).hexdigest() in (EXPECTED,FT06B))
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)/"Café PST 01"
        with zipfile.ZipFile(archive) as z:
            names = z.namelist()
            check(len(set(n.lower() for n in names))==len(names) and not z.testzip())
            check(all(n.startswith("PST/") and ".." not in Path(n).parts and
                      not n.lower().endswith((".bin",".pem",".key")) for n in names))
            z.extractall(base)
        root = base/"PST"
        entries = (root/"SHA256SUMS.txt").read_text(encoding="utf8").splitlines()
        check(len(entries)==len(names)-1)
        for row in entries:
            digest,rel = row.split("  ",1)
            check(hashlib.sha256((root/rel).read_bytes()).hexdigest()==digest)
        manual = root/"manual"
        links = Links()
        links.feed((manual/"index.html").read_text(encoding="utf8"))
        for tag,url in links.urls:
            if url.startswith("#"):
                check(url[1:] in links.targets)
            elif url.startswith("https://"):
                check(tag=="a" and url.startswith("https://github.com/"))
            else:
                check((manual/url).is_file())
        for path in manual.glob("*.svg"):
            ET.parse(path)
            check("url(http" not in path.read_text(encoding="utf8"))
        print(len(entries),"checksums and",len(links.urls),"manual references verified")
        env = {k:v for k,v in os.environ.items() if k.upper() in
               ("SYSTEMROOT","WINDIR","COMSPEC","SYSTEMDRIVE","PROCESSOR_ARCHITECTURE","OS")}
        env.update(PATH=os.environ["SystemRoot"]+"\\System32",LOCALAPPDATA=str(base),
                   TEMP=str(base),TMP=str(base),USERPROFILE=str(base))
        for i in range(2):
            start = time.monotonic()
            result = subprocess.run([root/"PST.exe","--self-test"],cwd=base,env=env,
                                    stdout=subprocess.PIPE,timeout=100,check=True)
            check(result.stdout.startswith(b"PASS "))
            print("Extracted run",i+1,round(time.monotonic()-start,2),"seconds")
        check(not (base/"Phosphor").exists())


if __name__=="__main__":
    accept(Path(sys.argv[1]))
