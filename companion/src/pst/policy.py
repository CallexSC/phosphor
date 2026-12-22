"""Fixed S3 policy and parsers. Addresses never come from the caller."""
import hashlib
import struct
import zlib
from dataclasses import dataclass
from functools import reduce
from operator import xor

SIZE = 0x1000000
SECTOR = 4096
ERASED = b"\xff"
HARDWARE = dict(model="ESP32-S3-Touch-LCD-3.49", pcb="Rev1.1", case="A",
                chip="ESP32-S3", chipRevision="0.2", flashBytes=SIZE)
OPEN = dict(secureBoot="off", flashEncryption="off", profiles="ordinary",
            hmacBlock="none", enrollment="none", download="open",
            usbRecovery="available", antiRollback="off", secureVersion=0,
            signingKeyDigests=[])
LAYOUT = [dict(name=name, type=t, subtype=sub, offset=start, size=size, flags=0)
          for name, t, sub, start, size in (
              ("nvs", 1, 2, 0x9000, 0x5000),
              ("otadata", 1, 0, 0xe000, 0x2000),
              ("app0", 0, 16, 0x10000, 0x480000),
              ("app1", 0, 17, 0x490000, 0x480000),
              ("assets", 1, 64, 0x910000, 0x600000),
              ("ffat", 1, 129, 0xf10000, 0xe0000),
              ("secure_nvs", 1, 2, 0xff0000, 0x10000))]
WINDOW = {p["name"]: (p["offset"], p["size"]) for p in LAYOUT}
WINDOW.update(bootloader=(0, 0x8000), table=(0x8000, SECTOR),
              selector=WINDOW["otadata"])
FULL = ("bootloader", "table", "selector", "app0", "assets")


class Blocked(Exception):
    """Stable public reasons only. Never include a path, payload or device ID."""


def require(ok, reason):
    if not ok:
        raise Blocked(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def region(data, name):
    offset, size = WINDOW[name]
    return data[offset:offset + size]


def table():
    raw = b"".join(struct.pack("<HBBII16sI", 0x50aa, p["type"], p["subtype"],
                               p["offset"], p["size"], p["name"].encode(), 0)
                   for p in LAYOUT)
    # ESP-IDF partition format checksum, independent of package authentication.
    tail = b"\xeb\xeb" + ERASED * 14 + hashlib.md5(raw, usedforsecurity=False).digest()
    return (raw + tail).ljust(3072, ERASED)


def slot(selector):
    require(len(selector) == 8192, "selector length")
    valid = []
    for pos in (0, SECTOR):
        entry = selector[pos:pos + 32]
        seq, state, crc = struct.unpack("<I20xII", entry)
        if entry == ERASED * 32 or entry == b"\0" * 4 + ERASED * 28:
            continue
        require(0 < seq < 0xffffffff and state in (2, 0xffffffff)
                and crc == zlib.crc32(entry[:4], 0xffffffff), "unsafe OTA record")
        valid.append(seq)
    require(valid and len(set(valid)) == len(valid), "ambiguous boot")
    return "app" + str((max(valid) - 1) % 2)


def image(data, app=True):
    """Return exact hashed ESP image, excluding unused slot bytes."""
    require(len(data) >= 48 and data[0] == 0xe9 and 1 <= data[1] <= 16
            and data[12:14] == b"\x09\x00" and data[23] == 1, "S3 image header")
    low, high = struct.unpack_from("<HH", data, 15)
    require(data[14] == 0 and low <= 2 and (high == 0 or high >= 2), "chip revision")
    if app:
        require(data[32:40] == b"\x32\x54\xcd\xab\0\0\0\0", "app descriptor")
    else:
        require(data[2:4] == b"\x02\x4f", "boot flash configuration")
    pos, checksum = 24, 0xef
    for _ in range(data[1]):
        require(pos + 8 <= len(data), "truncated segment")
        size = int.from_bytes(data[pos + 4:pos + 8], "little")
        pos += 8
        require(size % 4 == 0 and pos + size <= len(data), "segment bounds")
        if app and pos == 32:
            require(size >= 256, "short app descriptor")
        checksum = reduce(xor, memoryview(data)[pos:pos + size], checksum)
        pos += size
    end = (pos + 16) & ~15
    require(end + 32 <= len(data) and data[end - 1] == checksum
            and hashlib.sha256(data[:end]).digest() == data[end:end + 32],
            "image integrity")
    return data[:end + 32]


def pack(data):
    require(len(data) >= 28, "pack header")
    magic, version, count, size = struct.unpack_from("<4sHHI", data)
    pos = 28 + count * 32
    require(magic == b"PHPK" and version == 1 and count and pos <= size <= len(data),
            "pack bounds")
    seen = set()
    for i in range(count):
        raw, start, length = struct.unpack_from("<24sII", data, 28 + i * 32)
        name = raw.rstrip(b"\0")
        require(name and b"\0" not in name and name not in seen and length
                and start == (pos + 3) & ~3 and start + length <= size, "pack entry")
        seen.add(name)
        pos = start + length
    require(pos == size, "pack length")
    return data[:size]


@dataclass(frozen=True)
class Evidence:
    """Commissioning and session facts must originate outside the package."""
    chip: str
    epoch: str
    session: str
    capacity: int
    revision: int
    development: bool


@dataclass(frozen=True)
class Release:
    name: str
    boot: str
    app: str
    assets: str


@dataclass(frozen=True)
class Inventory:
    chip: str
    epoch: str
    releases: tuple[Release, ...]
    boot_history: str | None
    storage_healthy: bool
    board_confirmed: bool
    psram_bytes: int
    no_enrollment: bool

    def check(self, e):
        require(self.board_confirmed is True and self.no_enrollment is True
                and self.psram_bytes == 8388608 and e.development is True
                and e.capacity == SIZE and e.revision == 2 and e.session
                and e.chip == self.chip and e.epoch == self.epoch
                and all(len(s) == 64 and set(s) <= set("0123456789abcdef")
                        for s in (e.chip, e.epoch)), "unit or security mismatch")

    def inspect(self, data, *, current=True):
        require(len(data) == SIZE and region(data, "table") == table().ljust(SECTOR, ERASED),
                "incompatible layout")
        require(region(data, "secure_nvs") == ERASED * 65536
                and b"phos-enroll" not in region(data, "nvs"), "protected storage")
        active = slot(region(data, "selector"))
        require(not current or active == self.boot_history, "boot evidence mismatch")
        boot = region(data, "bootloader")
        image(boot, False)
        require(any(sha(boot) == r.boot for r in self.releases), "unknown boot policy")
        try:
            app = image(region(data, active))
            assets = pack(region(data, "assets"))
            # Never bless an unreviewed alternate boot path for a future restore.
            other = region(data, "app1" if active == "app0" else "app0")
            if other != ERASED * len(other):
                inactive = sha(image(other))
                require(any(r.app == inactive for r in self.releases), "unknown fallback")
        except Blocked:
            return active, None
        match = (sha(boot), sha(app), sha(assets))
        release = next((r for r in self.releases if (r.boot, r.app, r.assets) == match), None)
        return active, release

    def usable(self, data):
        # A conservative screen, not an NVS or LittleFS consistency checker.
        return self.storage_healthy is True and all(
            len(set(region(data, name))) > 1 for name in ("nvs", "ffat"))
