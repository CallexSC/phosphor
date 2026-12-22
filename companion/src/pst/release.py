"""Offline release checks. No serial imports, package discovery or device access."""
from pathlib import Path
from tempfile import TemporaryDirectory
from .inventory import commissioned
from .package import bundle, read, NAMES
from .policy import FULL, require, sha, ERASED
from .vault import create


def stage(folder, dest, public, signer, unit_digest, manifest_digest):
    """Copy only authenticated, named release files into a fresh staging directory."""
    folder, dest = Path(folder), Path(dest)
    dest.mkdir()
    for name in ("unit.json","unit.sig","firmware.json","firmware.sig"):
        create(dest/name, read(folder,name))
    inv = commissioned(dest,public,signer,board_confirmed=True,boot_history=None,
                       healthy=False,approved_record=unit_digest).inventory
    from .package import verify, decode, validate
    raw = read(dest,"firmware.json")
    require(sha(raw)==manifest_digest, "unapproved release manifest")
    verify(public,raw,read(dest,"firmware.sig",64))
    manifest = decode(raw)
    validate("firmware",manifest)
    for entry in manifest["components"]:
        name = NAMES[entry["role"]]
        create(dest/name,read(folder,name,0x600000))
    _,m,files = bundle(dest,public,signer)
    require(set(FULL)<=files.keys(), "missing full release components")
    require(any(r.name==m["version"] and r.boot==sha(files["bootloader"].ljust(32768,ERASED))
                and r.app==sha(files["app0"]) and r.assets==sha(files["assets"])
                for r in inv.releases), "release missing from reviewed inventory")
    for mode,setting in (("full","keep"),("full","reset"),("partial","keep")):
        plans = [p for p in m["plans"] if (p["mode"],p["settings"])==(mode,setting)]
        if mode=="full":
            require(len(plans)==1 and set(plans[0]["roles"])==set(FULL),"full plan missing")
        else:
            require(any(set(p["roles"])=={"app0","assets"} for p in plans),"guided plan missing")
    return public,signer,unit_digest,manifest_digest


def sign_manifest(folder,key,digest):
    """The input digest comes from a separate review of the exact manifest."""
    from .package import decode
    raw = read(folder,"firmware.json")
    require(sha(raw)==digest,"manifest changed")
    m = decode(raw)
    signature = key.sign(raw)
    with TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        create(tmp/"firmware.json",raw)
        create(tmp/"firmware.sig",signature)
        for item in m["components"]:
            name = NAMES[item["role"]]
            create(tmp/name,read(folder,name,0x600000))
        bundle(tmp,key.public_key().public_bytes_raw(),m["signerId"])
    create(Path(folder)/"firmware.sig",signature)


if __name__=="__main__":
    import sys
    from getpass import getpass
    from cryptography.hazmat.primitives.serialization import load_pem_private_key
    try:
        folder,pem,digest = sys.argv[1:]
        key = load_pem_private_key(Path(pem).read_bytes(),getpass().encode())
        sign_manifest(Path(folder),key,digest)
    except Exception:
        raise SystemExit("Cannot sign reviewed manifest. Check inputs and output collision.") from None
