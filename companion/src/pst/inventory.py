"""Offline commissioning evidence. The UI never supplies security check results."""
from dataclasses import dataclass
import re

from .package import decode, read, verify
from .policy import HARDWARE, Inventory, Release, require


@dataclass(frozen=True)
class Commission:
    inventory: "Inventory | RuntimeCatalog"
    publisher: bytes
    signer: str


def _digest(value):
    require(isinstance(value, str) and re.fullmatch("[0-9a-f]{64}", value),
            "invalid commissioning digest")
    return value


@dataclass(frozen=True)
class RuntimeCatalog:
    releases: tuple[Release, ...]

    def check(self, evidence):
        # The ROM adapter has already rejected restricted controls.
        self.bind(evidence, None, False)

    def bind(self, evidence, active, healthy):
        inv = Inventory(evidence.chip, evidence.epoch, self.releases, active,
                        healthy is True, True, 8388608, True)
        inv.check(evidence)
        return inv


def commissioned(folder, pinned_key, signer, *, board_confirmed, boot_history,
                 healthy, approved_record):
    """Combine a separately pinned commissioning record and fresh operator evidence.

    The caller supplies the currently confirmed startup slot or None for incident
    inspection. Fresh storage health is required for keep, never inferred from USB.
    """
    from .policy import sha

    raw = read(folder, "unit.json")
    verify(pinned_key, raw, read(folder, "unit.sig", 64))
    require(sha(raw) == approved_record, "inventory not approved")
    record = decode(raw)
    runtime = record.get("version") == 2
    identity = {"policy"} if runtime else {"chip", "epoch"}
    require(set(record) == identity | {"version", "signer", "hardware", "psram",
                            "unenrolled", "releases"}
            and type(record["version"]) is int and record["version"] in (1, 2)
            and record["signer"] == signer and record["hardware"] == HARDWARE
            and record["unenrolled"] is True and record["psram"] == 8388608
            and boot_history in ("app0", "app1", None)
            and board_confirmed is True, "commissioning evidence")
    releases = record["releases"]
    require(isinstance(releases, list) and 0 < len(releases) <= 128, "release catalog")
    catalog = []
    for r in releases:
        require(isinstance(r, dict) and set(r) == {"name", "boot", "app", "assets"}
                and isinstance(r["name"], str)
                and re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.+-]{0,95}", r["name"]),
                "release evidence")
        catalog.append(Release(r["name"], _digest(r["boot"]), _digest(r["app"]),
                               _digest(r["assets"])))
    require(len({(r.boot, r.app, r.assets) for r in catalog}) == len(catalog),
            "ambiguous release")
    if runtime:
        require(record["policy"] == "s3-open-runtime-v1", "unknown commissioning policy")
        return Commission(RuntimeCatalog(tuple(catalog)), pinned_key, signer)
    inventory = Inventory(_digest(record["chip"]), _digest(record["epoch"]), tuple(catalog),
                          boot_history, healthy is True, True, record["psram"], True)
    return Commission(inventory, pinned_key, signer)
