"""Synthetic 16 MiB board for offline practice and tests. No USB access."""
import struct
import zlib
from dataclasses import replace
from pathlib import Path
from uuid import uuid4

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from pst import VERSION
from pst.package import NAMES, canonical
from pst.policy import (ERASED, FULL, HARDWARE, LAYOUT, OPEN, SECTOR, SIZE, WINDOW,
                        Evidence, Inventory, Release, sha, table)
from pst.service import Service, Consent
from pst.vault import Vault


def esp(seed):
    payload = b"\x32\x54\xcd\xab\0\0\0\0" + bytes([seed]) * 5000
    header = bytearray(24)
    header[:4] = b"\xe9\x01\x02\x4f"
    header[12] = 9
    header[23] = 1
    data = bytes(header) + struct.pack("<II", 0x3c000020, len(payload)) + payload
    check = 0xef
    for b in payload:
        check ^= b
    data += bytes(15 - len(data) % 16) + bytes([check])
    return data + bytes.fromhex(sha(data))


def selector(seq):
    raw = struct.pack("<I", seq)
    return (raw + ERASED * 20 + struct.pack("<II", 2, zlib.crc32(raw, 0xffffffff))).ljust(
        8192, ERASED)


def assets(n):
    return struct.pack("<4sHHI16s24sII", b"PHPK", 1, 1, 124, b"demo",
                       b"image", 60, 64) + bytes([n]) * 64


def release(name, boot, app, pack):
    return Release(name, sha(boot.ljust(32768, ERASED)), sha(app), sha(pack))


class Fake:
    version = "simulation-1"

    def __init__(self, active):
        self.e = Evidence("a" * 64, "b" * 64, uuid4().hex, SIZE, 2, True)
        self.data = bytearray(ERASED * SIZE)
        for role, blob in dict(bootloader=esp(1), table=table(), selector=selector(active + 1),
                               app0=esp(2), app1=esp(2), assets=assets(3),
                               nvs=b"ordinary", ffat=b"settings").items():
            start = WINDOW[role][0]
            self.data[start:start + len(blob)] = blob
        self.reads = self.boots = 0
        self.writes = []
        self.bad_read = self.stop = self.short = None

    def inspect(self):
        return self.e

    def read(self, progress):
        self.reads += 1
        progress(SIZE)
        if self.reads == self.short:
            return bytes(self.data[:SECTOR])
        blob = bytes(self.data)
        if self.reads == self.bad_read:
            return b"X" + blob[1:]
        return blob

    def read_range(self, start, length):
        return bytes(self.data[start:start+length])

    def write(self, start, payload):
        self.writes.append((start, len(payload)))
        self.data[start:start + len(payload)] = ERASED * len(payload)
        if self.stop == len(self.writes):
            self.data[start:start + 64] = payload[:64]
            raise OSError("simulated cable loss")
        self.data[start:start + len(payload)] = payload

    def reboot(self):
        self.boots += 1


class TestVault(Vault):
    """Ephemeral key in place of Windows DPAPI for portable tests."""
    __test__ = False

    def __init__(self, root, key, trusted=()):
        self.root, self.state = root / "backups", root / "state"
        for folder in (self.root, self.state):
            folder.mkdir(mode=0o700, exist_ok=True)
        self._init_key(key, trusted)


def item(blob):
    return dict(size=len(blob), sha256=sha(blob))


class Lab:
    def __init__(self, folder, active=0, signer=None):
        self.folder = Path(folder)
        self.io = Fake(active)
        self.receipt = Ed25519PrivateKey.generate()
        self.signer = signer or Ed25519PrivateKey.generate()
        self.v = TestVault(self.folder, self.receipt)
        self.source = self.folder / "pkg"
        self.source.mkdir()
        self.active = "app" + str(active)
        self.inventory = Inventory(self.io.e.chip, self.io.e.epoch,
                                   (release("old", esp(1), esp(2), assets(3)),
                                    release("new", esp(4), esp(5), assets(6)),
                                    release("new", esp(1), esp(5), assets(6)),
                                    release("new", esp(1), esp(2), assets(6)),
                                    release("new", esp(1), esp(5), assets(3))),
                                   self.active, True, True, 8388608, True)
        self.files = dict(bootloader=esp(4), table=table(), selector=selector(1),
                          app0=esp(5), app1=esp(5), assets=assets(6))
        self.manifest = dict(schemaVersion=1, kind="firmware", packageId="fixture",
                             version="new", sourceCommit="c" * 40, build="development",
                             hardware=[HARDWARE], layout=LAYOUT, tableSha256=sha(table()),
                             components=[], plans=[], requires=OPEN.copy(), afterBoot=OPEN.copy(),
                             transitions=[], firstBoot=["normal"], appSecureVersion=0,
                             minimumPst=VERSION, signerId="fixture")
        for role, data in self.files.items():
            (self.source / NAMES[role]).write_bytes(data)
            self.manifest["components"].append(dict(role=role, filename=NAMES[role],
                                                    offset=WINDOW[role][0], **item(data)))
        for mode, settings, roles in [("partial", "keep", [self.active, "assets"]),
                                      ("full", "keep", list(FULL)),
                                      ("full", "reset", list(FULL))]:
            keep = settings == "keep"
            self.manifest["plans"].append(dict(
                mode=mode, roles=roles, settings=settings,
                compatibleBoot=[self.inventory.releases[0].boot] if keep else [],
                compatibleApps=[item(esp(2))] if keep else [],
                compatibleAssets=[item(assets(3))] if keep else [],
                selectedSlot="ota_" + str(active) if mode == "partial" else "either",
                storagePolicy="preserve-v1" if keep else "fresh-v1"))
        self.sign()

    def sign(self, raw=None):
        data = canonical(self.manifest) if raw is None else raw
        (self.source / "firmware.json").write_bytes(data)
        (self.source / "firmware.sig").write_bytes(self.signer.sign(data))

    def service(self, **kw):
        return Service(self.io, self.inventory, self.v, self.signer.public_key().public_bytes_raw(),
                       "fixture", **kw)

    def restart(self):
        self.io.e = replace(self.io.e, session=uuid4().hex)
        self.v = TestVault(self.folder, self.receipt)


def practice_package(lab):
    """Create one fixed matrix before the worker receives any user request."""
    for plan in lab.manifest["plans"]:
        if plan["settings"] == "keep":
            plan["compatibleBoot"].append(lab.inventory.releases[1].boot)
            plan["compatibleApps"].append(item(lab.files["app0"]))
            plan["compatibleAssets"].append(item(lab.files["assets"]))
    combined = lab.manifest["plans"][0]
    lab.manifest["plans"].extend(dict(combined,roles=[role]) for role in combined["roles"])
    lab.sign()
    return lab


def approve(p):
    return Consent(p.token, p.suffix, p.action, True, True)
