"""Private backups and durable signed local transaction records."""
import ctypes
import os
import shutil
import stat
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path
from uuid import uuid4

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from . import VERSION
from .package import canonical, decode, local, read, validate, verify
from .policy import (Blocked, HARDWARE, LAYOUT, OPEN, SIZE, require, sha, table)


def create(path, data):
    with open(path, "xb") as f:
        require(f.write(data) == len(data), "short write")
        f.flush()
        os.fsync(f.fileno())


def sync(folder):
    if os.name != "nt":
        fd = os.open(folder, os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)


def atomic(path, data):
    tmp = path.parent / (uuid4().hex + ".tmp")
    create(tmp, data)
    os.replace(tmp, path)
    sync(path.parent)


def private(folder):
    path = local(folder)
    if os.name == "nt":
        # Restrict backup roots to local fixed drives. Reject broad inherited ACLs.
        import subprocess
        import base64
        script = """
$ErrorActionPreference='Stop'
$p=[Text.Encoding]::UTF8.GetString([Convert]::FromBase64String([Console]::In.ReadToEnd()))
$me=[Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$a=[IO.Directory]::GetAccessControl($p)
if($a.GetOwner([Security.Principal.SecurityIdentifier]).Value -ne $me){exit 2}
$ok=$false
foreach($r in $a.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier])){
 if($r.AccessControlType -ne 'Allow'){continue}
 $id=$r.IdentityReference.Value
 if($id -notin @($me,'S-1-5-18','S-1-5-32-544','S-1-3-0','S-1-3-4')){exit 3}
 if($id -in @($me,'S-1-3-4') -and ([int]$r.InheritanceFlags -band 3) -eq 3){$ok=$true}
}
if(!$ok){exit 4}
"""
        require(ctypes.windll.kernel32.GetDriveTypeW(str(path.anchor)) == 3, "local drive required")
        exe = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
        result = subprocess.run([str(exe), "-NoProfile", "-NonInteractive", "-EncodedCommand",
                                 base64.b64encode(script.encode("utf-16le")).decode()],
                                input=base64.b64encode(str(path).encode()), stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL, timeout=15,
                                creationflags=subprocess.CREATE_NO_WINDOW)
        require(result.returncode == 0, "private directory ACL required • PowerShell exit "+str(result.returncode))
    else:
        info = path.stat()
        require(info.st_uid == os.getuid() and stat.S_IMODE(info.st_mode) & 0o077 == 0,
                "private directory required")
    return path


def dpapi(data, protect):
    """Current Windows user only. No fallback to a plaintext signing key."""
    require(os.name == "nt", "OS key provider required")
    from ctypes import wintypes as w

    class Blob(ctypes.Structure):
        _fields_ = [("length", w.DWORD), ("ptr", ctypes.c_void_p)]

    buf = ctypes.create_string_buffer(data)
    source = Blob(len(data), ctypes.addressof(buf))
    dest = Blob()
    api = ctypes.windll.crypt32
    call = api.CryptProtectData if protect else api.CryptUnprotectData
    try:
        require(call(ctypes.byref(source), None, None, None, None, 1, ctypes.byref(dest)),
                "receipt key unavailable")
        return ctypes.string_at(dest.ptr, dest.length)
    finally:
        ctypes.memset(buf, 0, len(data))
        if dest.ptr:
            ctypes.memset(dest.ptr, 0, dest.length)
            ctypes.windll.kernel32.LocalFree(ctypes.c_void_p(dest.ptr))


class Vault:
    @classmethod
    def incident_location(cls, state):
        state = private(state)
        reader = cls.__new__(cls)
        reader._init_key(Ed25519PrivateKey.from_private_bytes(
            dpapi(read(state, "receipt.dpapi"), False)), ())
        anchor = reader.unseal(read(state, "active"))
        record = reader.unseal(read(state, "location"))
        require(record["tx"] == anchor["root"]["tx"], "incident location changed")
        return record["path"]

    def __init__(self, backups, state, *, trusted=()):
        self.root = private(backups)
        self.state = private(state)
        require(not self.root.is_relative_to(self.state)
                and not self.state.is_relative_to(self.root), "separate state required")
        path = self.state / "receipt.dpapi"
        if not path.exists():
            require(not any(self.state.iterdir()), "lost receipt key")
            key = Ed25519PrivateKey.generate()
            create(path, dpapi(key.private_bytes_raw(), True))
        self._init_key(Ed25519PrivateKey.from_private_bytes(
            dpapi(read(self.state, path.name), False)), trusted)

    def _init_key(self, key, trusted):
        self.key = key
        self.public = key.public_key().public_bytes_raw()
        self.pin = sha(self.public)
        self.trusted = frozenset(trusted) | {self.pin}

    @contextmanager
    def lease(self):
        path = self.state / "worker.lock"
        if not path.exists():
            create(path, b"0")
        local(path, False)
        with path.open("r+b") as f:
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
            yield

    def seal(self, record):
        payload = canonical(record)
        return self.key.sign(payload) + payload

    def unseal(self, data):
        verify(self.public, data[64:], data[:64])
        return decode(data[64:])

    def space(self):
        require(shutil.disk_usage(self.root).free >= 3 * SIZE + 8388608
                and shutil.disk_usage(self.state).free >= 8388608, "insufficient space")

    def snapshot(self, data, second, evidence, inventory, purpose, tx, backend):
        require(len(data) == SIZE and len(second) == SIZE and data == second, "backup mismatch")
        try:
            _, release = inventory.inspect(data)
            known = True
        except Blocked:
            release, known = None, False
        healthy = inventory.usable(data)
        eligible = bool(release and healthy and purpose != "incident")
        now = datetime.now(timezone.utc)
        ident = now.strftime("%Y%m%dT%H%M%SZ-") + uuid4().hex
        folder = self.root / ident
        stage = self.root / (ident + ".partial")
        stage.mkdir(mode=0o700)
        observation = canonical(dict(chip=evidence.chip, epoch=evidence.epoch,
                                     hardware=HARDWARE, security=OPEN, storageHealthy=healthy,
                                     healthSource="operator-and-uniform-region-check"))
        m = dict(schemaVersion=1, kind="backup", backupId=ident,
                 createdUtc=now.isoformat().replace("+00:00", "Z"), pstVersion=VERSION,
                 backendVersion=backend, chipIdentity=evidence.chip, hardware=HARDWARE,
                 observed=OPEN, backupType="raw-full", layout=LAYOUT if known else None,
                 tableSha256=sha(table()) if known else None,
                 firmwareId=release.name if release else None,
                 coverage=dict(filename="flash.bin", size=SIZE, sha256=sha(data),
                               offset=0, secondReadSha256=sha(second)),
                 restore=dict(sameChip=True, sameSecurityEpoch=True,
                              eligibility="recheck" if eligible else "archive-only",
                              limitations=["no-efuses", "no-sd", "same-unit-only"]),
                 observationRecordSha256=sha(observation), purpose=purpose, transactionId=tx,
                 receiptKeySha256=self.pin, securityEpochSha256=evidence.epoch)
        validate("backup", m)
        raw = canonical(m)
        for name, blob in (("flash.bin", data), ("observation.json", observation),
                           ("receipt.pub", self.public), ("backup.json", raw),
                           ("backup.sig", self.key.sign(raw))):
            create(stage / name, blob)
        sync(stage)
        self._load(stage, ident, evidence)
        stage.rename(folder)
        sync(self.root)
        return ident, m

    def _load(self, folder, ident, evidence):
        local(folder)
        pub = read(folder, "receipt.pub", 32)
        require(sha(pub) in self.trusted, "untrusted receipt")
        raw = read(folder, "backup.json")
        verify(pub, raw, read(folder, "backup.sig", 64))
        m = decode(raw)
        validate("backup", m)
        c = m["coverage"]
        require(m["backupId"] == ident and m["chipIdentity"] == evidence.chip
                and m["hardware"] == HARDWARE and m["observed"] == OPEN
                and m["securityEpochSha256"] == evidence.epoch
                and m["receiptKeySha256"] == sha(pub)
                and m["observationRecordSha256"] == sha(read(folder, "observation.json"))
                and c["filename"] == "flash.bin", "backup evidence")
        data = read(folder, "flash.bin", SIZE)
        require(len(data) == SIZE and sha(data) == c["sha256"] == c["secondReadSha256"],
                "backup integrity")
        return data, m

    def directory(self, ident):
        import re
        require(re.fullmatch(r"[0-9]{8}T[0-9]{6}Z-[a-f0-9]{32}", ident), "backup name")
        return local(self.root / ident)

    def load(self, ident, evidence, inventory, restore=False):
        data, m = self._load(self.directory(ident), ident, evidence)
        if restore:
            observation = decode(read(self.directory(ident), "observation.json"))
            require(observation.get("storageHealthy") is True, "unknown or unhealthy source")
            require(m["restore"]["eligibility"] == "recheck"
                    and m["layout"] == LAYOUT and m["tableSha256"] == sha(table()),
                    "archive only")
            _, release = inventory.inspect(data, current=False)
            require(release and release.name == m["firmwareId"], "unqualified backup")
        return data, m
