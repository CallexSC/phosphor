"""Per-user, separate simulation and commissioned profiles."""
import os
import sys
from pathlib import Path
from datetime import datetime, timezone
from uuid import uuid4

from .package import canonical, decode, local, read
from .policy import require, SIZE
from .vault import atomic, create, private

# Production builds must embed an independently verified commissioning pin.
# Never switch modes via settings, environment variables or package files.
if getattr(sys,"frozen",False):
    from pst_build_pin import PIN, MODE
else:
    PIN, MODE = None, "practice"
DEMO = MODE == "practice"
RELEASE = Path(getattr(sys,"_MEIPASS", ".")) / "release"
THEMES = ("VFD Cyan", "Amber CRT", "Green Phosphor", "IBM Blue", "Monochrome", "High Contrast")
FOLDERS = ("Firmware", "Backups", "Logs")
OPTIONS = dict(intro=True, motion=True, guide=True, autosave=False)


def home():
    return Path(os.environ["LOCALAPPDATA"]) / "Phosphor" / ("PST-Practice" if DEMO else "PST")


def defaults(root):
    cfg = dict(schema=1, theme=THEMES[0], **OPTIONS, **{k: str(root / k) for k in FOLDERS})
    if MODE=="commissioned":
        cfg["Firmware"] = str(RELEASE)
    return cfg


def checked(path):
    require(path.is_absolute() and ".." not in path.parts and not str(path).startswith("\\\\"),
            "Choose a local absolute path")
    local(path if path.exists() else path.parent)
    if not path.exists():
        path.mkdir(mode=0o700)
    return local(path)


def validate(cfg, root, probe=False):
    require(set(cfg) == set(defaults(root)) and cfg["schema"] == 1
            and cfg["theme"] in THEMES and all(type(cfg[k]) is bool for k in OPTIONS),
            "Invalid preferences")
    paths = [root / "State"]
    for k in FOLDERS:
        value = cfg[k]
        require(isinstance(value, str) and 0 < len(value) <= 1024, "Invalid path")
        p = Path(value)
        require(p.is_absolute() and all(not p.is_relative_to(x) and not x.is_relative_to(p)
                                        for x in paths), "Choose separate absolute folders")
        paths.append(p)
        if probe:
            checked(p)
            if k != "Firmware":
                private(p)
                import shutil
                require(shutil.disk_usage(p).free >= (3 * SIZE + 8388608 if k == "Backups" else 1048576),
                        "Insufficient disk space")
                test = p / (uuid4().hex + ".probe")
                create(test, b"probe")
                test.unlink()


def load(root):
    root.mkdir(mode=0o700, parents=True, exist_ok=True)
    local(root)
    path = root / "settings.json"
    cfg = defaults(root)
    warning = ""
    if path.exists():
        try:
            candidate = decode(read(root, path.name))
            bundled = candidate.pop("bundled",False)
            validate(candidate, root)
            cfg = candidate
            if MODE=="commissioned" and bundled is True:
                cfg["Firmware"] = str(RELEASE)
        except Exception:
            path.rename(root / (uuid4().hex + ".invalid"))
            warning = "Preferences damaged. Defaults restored. Check original backup location."
    for p in (root / "State", *(root / k for k in FOLDERS)):
        checked(p)
    state = root/"State"
    if (state/"active").exists() and (state/"location").exists():
        from .vault import Vault
        try:
            cfg["Backups"] = Vault.incident_location(state)
        except Exception:
            warning = "Cannot authenticate incident location. Preserve State and contact support."
    return cfg, warning


def save(root, cfg):
    validate(cfg, root)
    payload = dict(cfg,bundled=True) if MODE=="commissioned" and cfg["Firmware"]==str(RELEASE) else cfg
    atomic(root / "settings.json", canonical(payload))


def export(folder, transcript):
    dest = private(folder)
    name = datetime.now(timezone.utc).strftime("PST-%Y%m%d-%H%M%SZ-") + uuid4().hex[:8] + ".txt"
    create(dest / name, transcript.encode("utf8"))
    return name


def portable(root, cfg, exporting):
    dest = private(cfg["Logs"])
    if exporting:
        create(dest / "preferences.json", canonical(cfg))
    else:
        candidate = decode(read(dest, "preferences.json"))
        validate(candidate, root)
        return candidate
