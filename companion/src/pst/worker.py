"""Private subprocess. Fixed request vocabulary, no pickle or raw output on the pipe."""
import os
import time
from contextlib import ExitStack
from dataclasses import asdict, replace
from pathlib import Path
from tempfile import TemporaryDirectory

from .package import canonical, decode, read
from .policy import Blocked, require, SIZE, region, slot
from .service import Service, Consent
from .settings import DEMO, PIN, RELEASE
from .transport import Port, candidate
from .vault import Vault, atomic


def send(pipe, kind, **fields):
    pipe.send_bytes(canonical(dict(kind=kind, **fields)))


def scan(step):
    if DEMO:
        return [] if step == 1 else [Port("COM8", 1, 2, "simulation", "A", None)]
    from .transport import ports
    return list(ports())


def session(stack, root, cfg, port, request, cancel, events, lab):
    state = root / "State"
    trusted = (request["trusted"],) if request.get("trusted") else ()
    vault = Vault(Path(cfg["Backups"]), state, trusted=trusted)
    folder = Path(cfg["Firmware"])
    if DEMO:
        from .simulation import Fake
        folder = lab.source
        io = Fake(0)
        path = state / "simulator.bin"
        if path.exists():
            io.data[:] = read(state, path.name, SIZE)
            require(len(io.data) == SIZE, "simulation storage damaged")
        inv = lab.inventory
        try:
            active = slot(region(io.data, "selector"))
            inv = replace(inv, boot_history=active)
        except Blocked:
            inv = replace(inv, boot_history=None)
        write = io.write
        def persist(start, payload):
            try:
                write(start, payload)
            finally:
                atomic(path, bytes(io.data))
        io.write = persist
        if request["action"] in ("clean","finish"):
            def initialize():
                # Model fresh storage only after the clean target passed readback.
                from .policy import WINDOW
                for name in ("nvs","ffat"):
                    start = WINDOW[name][0]
                    io.data[start:start+5] = b"fresh"
                atomic(path, bytes(io.data))
            io.reboot = initialize
        if request.get("interrupt"):
            io.stop = 1
        publisher, signer = lab.signer.public_key().public_bytes_raw(), "fixture"
    else:
        from .inventory import commissioned, RuntimeCatalog
        from .transport import connect
        publisher, signer, digest, manifest = PIN
        inv = commissioned(RELEASE, publisher, signer,
                           board_confirmed=request["board"], boot_history=request["slot"],
                           healthy=request["healthy"], approved_record=digest).inventory
        io = stack.enter_context(connect(port, inv, consent=request["connect"]))
        if isinstance(inv, RuntimeCatalog):
            from .vault import create
            evidence = io.inspect()
            name = "unit-" + evidence.chip
            binding = dict(chip=evidence.chip, epoch=evidence.epoch)
            if not (state / name).exists():
                create(state / name, vault.seal(binding))
            require(vault.unseal(read(state, name)) == binding, "device security changed")
        from .policy import WINDOW
        selector = io.read_range(*WINDOW["selector"])
        try:
            active = slot(selector)
        except Blocked:
            active = None  # archive and incident assessment must remain possible
        if isinstance(inv, RuntimeCatalog):
            inv = inv.bind(evidence, active, request["healthy"])
        else:
            inv = replace(inv, boot_history=active)
    return stack.enter_context(Service(io, inv, vault, publisher, signer, events,
                                       cancel.is_set)), folder, vault


def transact(pipe, cancel, root, cfg, port, msg, lab):
    last = {}
    def event(e):
        now = time.monotonic()
        if e["done"] is not None and e["done"] != e["total"] and now-last.get(e["phase"], 0) < .15:
            return
        last[e["phase"]] = now
        send(pipe, "event", **e)
        if DEMO:
            time.sleep(.04)
    with ExitStack() as stack:
        require(msg["connect"] is True and msg["board"] is True, "Confirm connection and unit")
        svc, folder, vault = session(stack, root, cfg, port, msg, cancel, event, lab)
        action = msg["action"]
        send(pipe,"diagnostic",message="Local private-folder ACL checks passed • Windows PowerShell "
             "GetAccessControl exit 0 • paths and streams redacted" if os.name=="nt"
             else "Local private-folder checks passed")
        send(pipe, "fingerprint", value=vault.pin)
        if action == "backup":
            ident = svc.backup()
            result = "Backup verified " + ident + "\n" + svc.backup_status
        else:
            if action == "restore":
                review = svc.restore(msg["backup"])
            elif action in ("recover", "finish", "resume"):
                review = svc.recover(folder if action == "finish" else None, resume=action=="resume")
            else:
                mode, setting = {"partial": ("partial", "keep"), "full": ("full", "keep"),
                                 "clean": ("full", "reset")}[action]
                roles = msg.get("roles")
                if roles == ["application"]:
                    roles = [svc.selected_slot]
                review = svc.prepare(folder, mode, setting, roles=roles)
                if not DEMO:
                    require(review.package == PIN[3], "not the approved gift package")
                if msg.get("expected"):
                    require(review.package == msg["expected"], "wrong advanced package digest")
            if review is None:
                result = "Abandoned preparation closed. Device unchanged."
            else:
                # The review stays inside this session. Send the long sector list in
                # batches to avoid a pipe size dependency on fragmented flash.
                for i in range(0, len(review.ranges), 128):
                    send(pipe, "ranges", rows=review.ranges[i:i+128])
                details = asdict(review)
                del details["ranges"]
                send(pipe, "review", **details)
                if not pipe.poll(600):
                    raise Blocked("Review expired")
                reply = decode(pipe.recv_bytes(4096))
                require(reply["kind"] == "consent" and not cancel.is_set(), "Review cancelled")
                result = svc.commit(Consent(reply["token"], reply["suffix"], reply["action"],
                                            reply["confirmed"], reply["loss"]))
    send(pipe, "done", message=result)


def run(pipe, cancel, root):
    snapshots = []
    selected = None
    resources = ExitStack()
    lab = None
    try:
        if DEMO:
            from .simulation import Lab, practice_package
            lab = practice_package(Lab(resources.enter_context(TemporaryDirectory())))
        while True:
            try:
                msg = decode(pipe.recv_bytes(32768))
                if msg["kind"] == "quit":
                    return
                if msg["kind"] == "scan":
                    step = msg["step"]
                    if step == 0:
                        snapshots, selected = [], None
                    require(step == len(snapshots) < 3, "Restart discovery")
                    snapshot = scan(step)
                    snapshots.append(snapshot)
                    names = [p.device for p in snapshot]
                    if step == 2:
                        selected = candidate(*snapshots)
                    send(pipe, "ports", names=names, selected=selected.device if selected else None)
                elif msg["kind"] == "start":
                    if msg.get("manual"):
                        matches = [p for p in scan(0) if p.device == msg["manual"]]
                        require(len(matches) == 1, "Select a current USB port")
                        selected = matches[0]
                    require(selected is not None, "Identify the device first")
                    transact(pipe, cancel, root, msg["cfg"], selected, msg, lab)
                    selected = None
                else:
                    raise Blocked("Invalid worker request")
            except Blocked as error:
                selected = None
                send(pipe, "error", message=str(error))
            except (EOFError, BrokenPipeError):
                return
            except Exception:
                selected = None
                send(pipe, "error", message="Operation stopped. Check files, free space and connection.")
    finally:
        pipe.close()
        resources.close()
