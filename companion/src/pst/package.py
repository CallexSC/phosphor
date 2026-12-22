"""Bounded input, authenticated bundles and deterministic sector planning."""
import json
import os
import re
import stat
import sys
from datetime import datetime
from pathlib import Path
from functools import lru_cache

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from jsonschema import Draft202012Validator
from packaging.version import Version, InvalidVersion

from . import VERSION
from .policy import (Blocked, ERASED, FULL, HARDWARE, LAYOUT, OPEN, SECTOR, SIZE,
                     WINDOW, image, pack, region, require, sha, slot, table)

LIMIT = 128 * 1024
NAMES = dict(bootloader="firmware.ino.bootloader.bin", table="firmware.ino.partitions.bin",
             selector="boot_app0.bin", app0="firmware.ino.bin",
             app1="firmware.ino.app1.bin", assets="assets.bin")


def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()


def decode(raw):
    def pairs(items):
        result = dict(items)
        require(len(items) == len(result), "duplicate field")
        return result

    def reject(_):
        raise Blocked("non-integer number")

    def walk(x, depth):
        require(depth <= 12, "document depth")
        if isinstance(x, (list, dict)):
            for child in (x.values() if isinstance(x, dict) else x):
                walk(child, depth + 1)

    require(len(raw) <= LIMIT, "oversize document")
    try:
        obj = json.loads(raw.decode("utf8"), object_pairs_hook=pairs,
                         parse_constant=reject, parse_float=reject)
        walk(obj, 0)
        require(isinstance(obj, dict), "document type")
        return obj
    except (ValueError, RecursionError):
        raise Blocked("invalid JSON") from None


@lru_cache
def schema(kind):
    root = Path(sys._MEIPASS) if getattr(sys,"frozen",False) else Path(__file__).resolve().parents[3]
    path = root / "docs" / "pst" / (kind + ".schema.json")
    return Draft202012Validator(json.loads(path.read_bytes()))


def validate(kind, obj):
    require(schema(kind).is_valid(obj), "invalid " + kind + " manifest")
    if kind == "backup":
        try:
            datetime.fromisoformat(obj["createdUtc"])
        except ValueError:
            raise Blocked("invalid timestamp") from None


def local(path, directory=True):
    path = Path(path).absolute()
    require(not str(path).startswith("\\\\") and ".." not in path.parts, "unsafe path")
    for p in (*reversed(path.parents), path):
        st = p.lstat()
        require(not stat.S_ISLNK(st.st_mode)
                and not (getattr(st, "st_file_attributes", 0) & 1024), "redirected path")
    if directory:
        require(stat.S_ISDIR(st.st_mode), "not a directory")
    else:
        require(stat.S_ISREG(st.st_mode) and st.st_nlink == 1, "unsafe file")
    return path


def read(folder, name, limit=LIMIT):
    require(re.fullmatch(r"[a-zA-Z0-9._-]+", name) and not name.startswith(".")
            and not name.endswith(".") and not getattr(os.path, "isreserved", lambda _: False)(name),
            "unsafe name")
    path = local(Path(folder) / name, False)
    with path.open("rb") as f:
        st = os.fstat(f.fileno())
        require(st.st_size <= limit and st.st_nlink == 1 and os.path.samestat(st, path.lstat()),
                "file changed or too large")
        data = f.read(limit + 1)
        require(len(data) == st.st_size, "short or changed input")
        return data


def verify(key, raw, sig):
    try:
        Ed25519PublicKey.from_public_bytes(key).verify(sig, raw)
    except (InvalidSignature, ValueError):
        raise Blocked("invalid signature") from None


def bundle(folder, publisher, signer):
    local(folder)
    raw = read(folder, "firmware.json")
    verify(publisher, raw, read(folder, "firmware.sig", 64))
    m = decode(raw)
    validate("firmware", m)
    try:
        require(Version(m["minimumPst"]) <= Version(VERSION), "newer PST required")
    except InvalidVersion:
        raise Blocked("invalid version") from None
    require(m["signerId"] == signer and m["hardware"] == [HARDWARE]
            and m["layout"] == LAYOUT and m["tableSha256"] == sha(table()), "target mismatch")
    require(m["build"] == "development" and m["requires"] == OPEN == m["afterBoot"]
            and not m["transitions"] and m["firstBoot"] == ["normal"]
            and m["appSecureVersion"] == 0, "security change or protected build")
    files = {}
    for c in m["components"]:
        role = c["role"]
        start, capacity = WINDOW[role]
        require(role not in files and c["filename"] == NAMES[role]
                and c["offset"] == start and c["size"] <= capacity, "invalid placement")
        data = read(folder, NAMES[role], c["size"])
        require(len(data) == c["size"] and sha(data) == c["sha256"], "component integrity")
        if role == "table":
            require(data == table(), "different partition table")
        elif role == "selector":
            require(slot(data) == "app0" and data[:4] == b"\x01\x00\x00\x00"
                    and data[32:SECTOR] == ERASED * (SECTOR - 32)
                    and data[SECTOR:] in (ERASED * SECTOR, bytes(4) + ERASED * (SECTOR - 4)),
                    "incorrect selector")
        elif role == "assets":
            require(pack(data) == data, "asset trailing data")
        else:
            require(image(data, role != "bootloader") == data, "image trailing data")
        files[role] = data
    require(all(set(p["roles"]) <= files.keys() for p in m["plans"]), "missing component")
    return sha(raw), m, files


def compatible(entries, blob):
    return dict(size=len(blob), sha256=sha(blob)) in entries


def install(data, inventory, package, mode, settings, subset):
    """Match one signed plan. A manual selection may narrow but never add roles."""
    _, manifest, files = package
    active, current = inventory.inspect(data)
    plans = []
    for p in manifest["plans"]:
        if (p["mode"], p["settings"]) != (mode, settings):
            continue
        if subset is not None and set(p["roles"]) != set(subset):
            continue
        if p["selectedSlot"] not in ("either", "ota_" + active[-1]):
            continue
        if settings == "keep":
            if not current or not inventory.usable(data):
                continue
            if (current.boot not in p["compatibleBoot"]
                    or not compatible(p["compatibleApps"], image(region(data, active)))
                    or not compatible(p["compatibleAssets"], pack(region(data, "assets")))):
                continue
        plans.append(p)
    # A complete matrix explicitly offers both advanced choices. Never pick
    # arbitrarily among duplicates or a partially overlapping set of plans.
    if mode == "partial" and subset is None and len(plans) in (2, 3):
        groups = {frozenset(p["roles"]) for p in plans}
        # Older packs can require assets first, excluding standalone app.
        pair = {frozenset(["assets"]), frozenset([active, "assets"])}
        if len(groups) == len(plans) and groups in (pair, pair | {frozenset([active])}):
            plans = [p for p in plans if len(p["roles"]) == 2]
    require(len(plans) == 1, "no unique compatible plan")
    roles = set(plans[0]["roles"])
    clean = settings == "reset"
    require((mode == "full" and roles == set(FULL))
            or (mode == "partial" and not clean and roles <= {active, "assets"}),
            "invalid role set")
    result = bytearray(data)
    if clean:
        result[:0xff0000] = ERASED * 0xff0000
    for role in roles:
        start, capacity = WINDOW[role]
        blob = files[role]
        if mode == "partial" and data[start:start + len(blob)] == blob:
            continue
        n = (len(blob) + SECTOR - 1) // SECTOR * SECTOR
        require(n <= capacity, "sector overlap")
        result[start:start + n] = blob.ljust(n, ERASED)
    expected = bytes(result)
    # A release catalog entry covers the *resulting* boot/app/asset combination,
    # including components intentionally retained by an app-only or pack-only plan.
    _, target = inventory.inspect(expected, current=False)
    # An asset-only upgrade retains the previous app. Its exact combination
    # must be catalogued, and its asset payload must be the signed target.
    require(target and (target.name == manifest["version"] or
                        (roles == {"assets"} and target.assets == sha(files["assets"])
                         and target.app == current.app)), "unreviewed output combination")
    return expected


def changes(before, after):
    """Exact changed sectors, grouped within a single region, boot chain last."""
    require(len(before) == len(after) == SIZE, "flash length")
    require(region(before, "secure_nvs") == region(after, "secure_nvs"), "protected range")
    for name in ("app1", "assets", "app0", "ffat", "nvs", "selector", "table", "bootloader"):
        offset, size = WINDOW[name]
        start = None
        for pos in range(offset, offset + size + SECTOR, SECTOR):
            changed = pos < offset + size and before[pos:pos + SECTOR] != after[pos:pos + SECTOR]
            if start is not None and (not changed or pos - start >= 0x40000):
                yield name, start, pos
                start = None
            if changed and start is None:
                start = pos
