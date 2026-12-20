"""Offline package checks. Run at repository root after a Windows build."""
from hashlib import md5, sha256
from pathlib import Path
from struct import unpack_from
import subprocess
import sys


def require(condition, label):
    if not condition:
        raise SystemExit("Package check failed: " + label)


subprocess.run([sys.executable, "tools/check_crash_privacy.py"], check=True)
build = Path("build")
app, full, pack = files = [build / name for name in
                           ("firmware.ino.bin", "phosphor-full.bin", "assets.bin")]
image = full.read_bytes()
binary = app.read_bytes()
require(0 < len(binary) <= 0x480000 and binary[0] == 0xe9, "application")
require(0x10000 + len(binary) <= len(image) <= 0x1000000, "merged size")
require(image[0x10000:0x10000 + len(binary)] == binary, "application offset")
boot = (build / "firmware.ino.bootloader.bin").read_bytes()
require(image.startswith(boot) and sha256(boot).hexdigest() ==
        "84bb365666003b051f564d04380d0cf5d9d85c420ddafe9fc863071b49e49bfc",
        "reviewed 3.3.12 S3 bootloader")
table = (build / "firmware.ino.partitions.bin").read_bytes()
require(image[0x8000:0x8000 + len(table)] == table, "partition table")
for i, (name, address, size) in enumerate([
        (b"nvs", 0x9000, 0x5000), (b"otadata", 0xe000, 0x2000),
        (b"app0", 0x10000, 0x480000), (b"app1", 0x490000, 0x480000),
        (b"assets", 0x910000, 0x600000), (b"ffat", 0xf10000, 0xe0000),
        (b"secure_nvs", 0xff0000, 0x10000)]):
    magic, kind, subtype, offset, length, label, flags = unpack_from("<HBBII16sI", table, 32*i)
    require((kind, subtype) == [(1,2), (1,0), (0,16), (0,17), (1,64), (1,129), (1,2)][i]
            and flags == 0, "partition type or flags")
    require((magic, label.rstrip(b"\0"), offset, length) ==
            (0x50aa, name, address, size), name.decode())

require(table[224:240] == b"\xeb\xeb" + b"\xff"*14 and
        table[240:256] == md5(table[:224]).digest() and
        all(b == 255 for b in table[256:]), "partition digest or extra entries")
require(all(b == 255 for b in image[0xff0000:]), "protected region padding")
data = pack.read_bytes()
magic, fmt, count, total, version = unpack_from("<4sHHI16s", data)
require((magic, fmt, total) == (b"PHPK", 1, len(data)) and total <= 0x600000, "pack")
require(version.rstrip(b"\0") in binary, "asset version prefix")
paths = [p for p in Path("assets").rglob("*") if p.is_file() and not p.name.startswith(".")]
by_name = {p.stem.encode(): p.read_bytes() for p in paths}
require(len(paths) == len(by_name), "unique asset names")
if len(sys.argv) == 3 and sys.argv[1] == "--local-startup-gifs":
    from startup_assets import frames
    for name, blob in frames(sys.argv[2]):
        require(name.encode() not in by_name, "unique startup names")
        by_name[name.encode()] = blob
require(0 < count == len(by_name), "asset count")
end = 28 + 32*count
for i in range(count):
    name, offset, size = unpack_from("<24sII", data, 28 + 32*i)
    blob = by_name.pop(name.rstrip(b"\0"), None)
    require(blob is not None and offset == (end+3) & ~3 and offset+size <= total and
            data[offset:offset+size] == blob, f"asset {i}")
    end = offset + size
require(end == total, "asset end")
print(count, "assets verified. OTA remaining", 0x480000 - len(binary))
for path in files:
    print(path.name, path.stat().st_size, sha256(path.read_bytes()).hexdigest())
