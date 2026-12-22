"""Offline Windows acceptance with real RC files and only the USB link substituted."""
import sys
from contextlib import ExitStack, nullcontext
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Event
from unittest.mock import patch

from christmas import BASE, OLD, archived
from pst import worker, settings
from pst.policy import WINDOW, region, sha, require, slot
from pst.simulation import Fake, approve, selector


def check(folder):
    public, *metadata = folder.with_suffix(".pins").read_text().splitlines()
    pin = (bytes.fromhex(public), *metadata)
    old, _, pictures = archived(BASE.parent / ".git/development-4d42d7e", OLD)
    for action, roles in [("full", None), ("clean", None), ("partial", None),
                          ("partial", ["assets"])]:
        with TemporaryDirectory() as tmp, ExitStack() as scope:
            root = Path(tmp)
            io = Fake(0)
            io.data[:] = old
            for role, blob in dict(nvs=b"ordinary", ffat=b"settings", assets=pictures).items():
                start = WINDOW[role][0]
                io.data[start:start+len(blob)] = blob
            if roles:
                io.data[0x490000:0x910000] = region(old, "app0")
                io.data[0xe000:0x10000] = selector(2)
            before = bytes(io.data)
            scope.enter_context(patch.multiple(worker, DEMO=False, PIN=pin, RELEASE=folder))
            scope.enter_context(patch.multiple(settings, MODE="commissioned", RELEASE=folder))
            scope.enter_context(patch("pst.transport.connect", return_value=nullcontext(io)))
            cfg, _ = settings.load(root)
            require(Path(cfg["Firmware"]) == folder, "default package")
            def run(step, subset=None, source=None):
                with ExitStack() as session:
                    svc, pkg, vault = worker.session(session, root, cfg, None,
                        dict(connect=True, board=True, healthy=True, slot=None),
                        Event(), lambda event: None, None)
                    if source:
                        review = svc.restore(source)
                    else:
                        review = svc.prepare(pkg, "partial" if step=="partial" else "full",
                                             "reset" if step=="clean" else "keep", subset)
                        require(review.package == pin[3] and review.backup_restorable,
                                "wrong package or archive")
                    require(review.ranges and review.slot == slot(region(io.data,"selector")),
                            "incorrect target")
                    require(svc.commit(approve(review)) == "verified-boot-pending"
                            and sha(io.data) == review.expected, "verification")
                    return review.backup
            original = run(action, roles)
            if roles:
                run("partial", ["app1"])
            if action != "clean":
                for role in ("nvs", "ffat", "secure_nvs"):
                    require(region(before, role) == region(io.data, role), "storage changed")
                run("restore", source=original)
                require(io.data == before, "restore mismatch")
            print("PASS", action, roles, io.reads, len(io.writes), flush=True)


if __name__ == "__main__":
    check(Path(sys.argv[1]).resolve())
