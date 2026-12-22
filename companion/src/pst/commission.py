"""Maintainer-only offline signing of explicitly reviewed commissioning records."""
import getpass
import sys
from pathlib import Path

from cryptography.hazmat.primitives.serialization import load_pem_private_key
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from .inventory import commissioned
from .package import read
from .policy import require, sha
from .vault import create


def sign_unit(folder, key, signer, approved_digest):
    raw = read(folder, "unit.json")
    require(isinstance(key, Ed25519PrivateKey) and sha(raw) == approved_digest,
            "reviewed record required")
    public = key.public_key().public_bytes_raw()
    from tempfile import TemporaryDirectory
    with TemporaryDirectory() as tmp:
        create(Path(tmp) / "unit.json", raw)
        sig = key.sign(raw)
        create(Path(tmp) / "unit.sig", sig)
        commissioned(tmp, public, signer, board_confirmed=True, boot_history=None,
                     healthy=False, approved_record=approved_digest)
    create(Path(folder) / "unit.sig", sig)
    return sha(public)


if __name__ == "__main__":
    if len(sys.argv) != 5:
        raise SystemExit("Expected record directory, encrypted key path, signer ID and approved SHA-256")
    folder, path, signer, digest = sys.argv[1:]
    try:
        private = load_pem_private_key(Path(path).read_bytes(), getpass.getpass().encode())
        print("Public fingerprint", sign_unit(folder, private, signer, digest))
    except Exception:
        raise SystemExit("Signing failed. Check the reviewed inputs and output collision.") from None
