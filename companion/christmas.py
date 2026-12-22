"""Build the frozen Christmas RC from the two reviewed development archives."""
from pathlib import Path
import sys
import zipfile

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE / "src"))
from pst import VERSION
from pst.package import NAMES, canonical
from pst.policy import (HARDWARE, FULL, LAYOUT, OPEN, WINDOW, image, pack, region,
                        require, sha, slot, table)
from pst.release import stage
from tempfile import TemporaryDirectory

OLD = ("533bbe195291eefbe48d17d19deada74cb4b0352cf2ec56c7f76243ae7f7c21f",
       "ed8698517bff8f97b8e319bc10873346de227672c5eb1cc028f8347585333cd6",
       "2f2bf1b6ff4eb71e53026e84f0ee0343dfebcf046717fdb21072772eb80e52c4")
RC = ("c235bbfb4f21481335addc8d7e81324b1b7d9f2d65e8620c3d0796a295443e65",
      "184d7f55f1dad413f4febe179162359d1d58ea86c13f03d6c0ad53baa60411e7",
      "57e9069293dae441290ff25b9e95725df9502fb29d2bab60cc1dc9aee5c0f86b")


def archived(folder, hashes):
    full, app, assets = [(folder / name).read_bytes() for name in
                         ("phosphor-full.bin", "firmware.ino.bin", "assets.bin")]
    require(tuple(map(sha, (full, app, assets))) == hashes and
            region(full, "table") == table().ljust(4096, b"\xff") and
            slot(region(full, "selector")) == "app0" and
            image(region(full, "app0")) == app and pack(assets) == assets, "archive mismatch")
    return full, app, assets


def item(data):
    return dict(size=len(data), sha256=sha(data))


def build(out):
    old, prior, pictures = archived(BASE.parent / ".git/development-4d42d7e", OLD)
    full, app, assets = archived(BASE.parent / "R7D/build/development", RC)
    boot = region(full, "bootloader")
    require(boot == region(old, "bootloader"), "boot policy changed")
    files = dict(bootloader=image(boot, False), table=table(), selector=region(full, "selector"),
                 app0=app, app1=app, assets=assets)
    signer = "christmas-2026"
    version = "v2.0.3-126-g7134d85"
    catalog = dict(version=2, hardware=HARDWARE, signer=signer, policy="s3-open-runtime-v1",
                   psram=8388608, unenrolled=True, releases=[
                       dict(name=name, boot=sha(boot), app=sha(a), assets=sha(b))
                       for name, a, b in [("v2.0.3-30-g4d42d7e", prior, pictures),
                                          ("4d42d7e-RC1-assets", prior, assets),
                                          (version, app, assets)]])
    plans = []
    def plan(mode, roles, setting="keep", selected="either"):
        keep = setting == "keep"
        plans.append(dict(mode=mode, roles=list(roles), settings=setting, selectedSlot=selected,
                          compatibleBoot=[sha(boot)] if keep else [],
                          compatibleApps=list(map(item, [prior, app])) if keep else [],
                          compatibleAssets=list(map(item, [pictures, assets])) if keep else [],
                          storagePolicy="preserve-v1" if keep else "fresh-v1"))
    plan("full", FULL)
    plan("full", FULL, "reset")
    for i in ("0", "1"):
        for roles in [["app"+i, "assets"], ["app"+i], ["assets"]]:
            plan("partial", roles, selected="ota_"+i)
    manifest = dict(schemaVersion=1, kind="firmware", packageId="Christmas-2026-RC1",
                    version=version, sourceCommit="7134d858b3adf13ff285afb1412578ae2b5eb2f9",
                    build="development", hardware=[HARDWARE], layout=LAYOUT,
                    tableSha256=sha(table()), plans=plans, requires=OPEN, afterBoot=OPEN,
                    transitions=[], firstBoot=["normal"], appSecureVersion=0,
                    minimumPst=VERSION, signerId=signer, components=[
                        dict(role=r, filename=NAMES[r], offset=WINDOW[r][0], **item(blob))
                        for r, blob in files.items()])
    for p in plans:
        if p["mode"] == "partial" and "assets" not in p["roles"]:
            p["compatibleAssets"] = [item(assets)]
    out.mkdir()
    key = Ed25519PrivateKey.generate()
    public = key.public_key().public_bytes_raw()
    pins = [public.hex(), signer]
    for role, blob in files.items():
        (out / NAMES[role]).write_bytes(blob)
    for name, obj in [("unit", catalog), ("firmware", manifest)]:
        raw = canonical(obj)
        (out / (name+".json")).write_bytes(raw)
        (out / (name+".sig")).write_bytes(key.sign(raw))
        pins.append(sha(raw))
    with TemporaryDirectory() as tmp:
        stage(out, Path(tmp)/"verified", public, *pins[1:])
    with zipfile.ZipFile(out.with_suffix(".zip"), "x", zipfile.ZIP_DEFLATED) as z:
        for path in sorted(out.iterdir()):
            z.write(path, path.name)
    out.with_suffix(".pins").write_text("\n".join(pins))


if __name__ == "__main__":
    build(Path(sys.argv[1]).resolve())
