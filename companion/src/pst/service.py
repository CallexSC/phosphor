"""Headless transaction boundary shared by guided and advanced clients."""
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Protocol
from uuid import uuid4
from threading import RLock

from .journal import Journal
from .package import bundle, canonical, install, changes
from .policy import Blocked, Evidence, SIZE, require, sha


class Transport(Protocol):
    version: str

    def inspect(self) -> Evidence: ...
    def read(self, progress) -> bytes: ...
    def write(self, start: int, payload: bytes) -> None: ...
    def read_range(self, start: int, length: int) -> bytes: ...
    def reboot(self) -> None: ...


@dataclass(frozen=True)
class Review:
    transaction: str
    token: str
    action: str
    suffix: str
    backup: str
    backup_restorable: bool
    source: str
    version: str
    package: str
    before: str
    expected: str
    ranges: tuple[tuple[str, int, int], ...]
    incident: str
    slot: str | None


@dataclass(frozen=True)
class Consent:
    token: str
    suffix: str
    action: str
    confirmed: bool = False
    accept_data_loss: bool = False


class Service:
    """One context holds one exclusive loader session and at most one consent."""
    def __init__(self, transport: Transport, inventory, vault, publisher, signer,
                 events=lambda event: None, cancelled=lambda: False):
        self._io, self._inventory, self._vault = transport, inventory, vault
        self._publisher, self._signer = publisher, signer
        self._events, self._cancelled = events, cancelled
        self._journal = Journal(vault)
        self._active = False
        self._gate = RLock()
        self.invalidate()

    def __enter__(self):
        require(not self._active, "busy")
        self._lease = self._vault.lease()
        self._lease.__enter__()
        self._active = True
        self._finished = False
        self._identity = None
        return self

    def __exit__(self, *exc):
        self.invalidate()
        self._active = False
        self._lease.__exit__(*exc)

    def invalidate(self):
        with self._gate:
            self._pending = None
            self._generation = uuid4().hex

    def incident_pending(self):
        require(self._active, "session closed")
        return self._journal.pending() is not None

    def _emit(self, phase, done=None, total=None, **fields):
        self._events(dict(utc=datetime.now(timezone.utc).isoformat(),
                          phase=phase, done=done, total=total, backend=self._io.version, **fields))

    def _check(self):
        require(self._active and not self._finished, "session closed")
        require(not self._cancelled(), "cancelled at boundary")
        e = self._io.inspect()
        self._inventory.check(e)
        if self._identity is None:
            self._identity = e
            self._emit("identity-verified", api="inspect")
        require(e == self._identity, "session changed")
        return e

    def _read(self, phase):
        self._check()
        self._emit(phase, api="read", offset=0, size=SIZE)
        def progress(n):
            require(not self._cancelled(), "cancelled during read")
            self._emit(phase, n, SIZE)
        data = self._io.read(progress)
        require(isinstance(data, bytes) and len(data) == SIZE, "incomplete read")
        self._check()
        return data

    def _capture(self, purpose, tx):
        self._vault.space()
        first = self._read("backup-first")
        second = self._read("backup-second")
        ident, meta = self._vault.snapshot(first, second, self._check(), self._inventory,
                                           purpose, tx, self._io.version)
        self._emit("backup-verified")
        return first, ident, meta

    def backup(self):
        self.invalidate()
        self._check()
        require(not self._journal.pending(), "incident pending")
        data, ident, meta = self._capture("standalone", uuid4().hex)
        if meta["restore"]["eligibility"]=="recheck":
            self.backup_status = "Eligible for same-unit restore after fresh checks. Recovery is not guaranteed."
        elif not self._inventory.usable(data):
            self.backup_status = "ARCHIVE ONLY • storage health unconfirmed. Restore blocked."
        else:
            self.backup_status = "ARCHIVE ONLY • layout, boot evidence or release unrecognized. Restore blocked."
        return ident

    def _review(self, tx, action, saved, target, *, source="", version="", digest="",
                request=None, incident=""):
        data, ident, meta = saved
        preview = Review(tx, uuid4().hex, action, self._check().chip[-6:], ident,
                         meta["restore"]["eligibility"] == "recheck", source,
                         version, digest, sha(data), sha(target), tuple(changes(data, target)),
                         incident, self._inventory.boot_history)
        self._pending = (preview, request)
        return preview

    @property
    def selected_slot(self):
        return self._inventory.boot_history

    def prepare(self, folder, mode="partial", settings="keep", roles=None):
        self.invalidate()
        self._check()
        require(not self._journal.pending(), "incident pending")
        folder = Path(folder).absolute()
        package = bundle(folder, self._publisher, self._signer)
        self._emit("signed-development-package-no-security-transition", api="validate")
        tx = uuid4().hex
        saved = self._capture("before-write", tx)
        subset = tuple(roles) if roles is not None else None
        target = install(saved[0], self._inventory, package, mode, settings, subset)
        return self._review(tx, mode + "-" + settings, saved, target,
                            version=package[1]["version"], digest=package[0],
                            request=(folder, mode, settings, subset))

    def restore(self, source):
        self.invalidate()
        e = self._check()
        require(not self._journal.pending(), "incident pending")
        target, meta = self._vault.load(source, e, self._inventory, restore=True)
        tx = uuid4().hex
        saved = self._capture("before-write", tx)
        self._inventory.inspect(saved[0])
        return self._review(tx, "restore", saved, target, source=source,
                            version=meta["firmwareId"])

    def recover(self, finish_package=None, *, resume=False):
        self.invalidate()
        e = self._check()
        history = self._journal.history(e)
        root = self._journal.root
        original, _ = self._vault.load(root["original"], e, self._inventory)
        if not any(row["kind"] == "write" for row in history):
            require(self._read("abandoned-preparation") == original, "unexpected device changes")
            self._journal.close("aborted")
            return None
        folder = Path(finish_package).absolute() if finish_package else None
        finish = bundle(folder, self._publisher, self._signer) if folder else None
        if not finish and not resume:
            self._vault.load(root["original"], e, self._inventory, restore=True)
        saved = self._capture("incident", root["tx"])
        target = self._journal.assess(e, self._inventory, saved[0], finish, resume=resume)
        action = "resume" if resume else "finish" if finish else "recover"
        return self._review(root["tx"], action, saved, target,
                            request=folder, source=root["source"] if resume else root["original"], digest=root["package"],
                            version=finish[1]["version"] + " / " + root["action"] if finish else "",
                            incident=sha(canonical(self._journal.cursor)))

    def commit(self, consent):
        pending = self._pending
        self.invalidate()
        require(pending is not None, "fresh review required")
        p, request = pending
        require(consent.confirmed is True and consent.action == p.action
                and consent.token == p.token and consent.suffix == p.suffix, "consent mismatch")
        if p.action in ("full-reset", "restore", "recover", "finish", "resume"):
            require(consent.accept_data_loss is True, "data loss not acknowledged")
        generation = self._generation
        e = self._check()
        data, meta = self._vault.load(p.backup, e, self._inventory)
        require(sha(data) == p.before and meta["transactionId"] == p.transaction,
                "backup changed")
        # A complete read can take minutes. Reopen signed inputs after it.
        require(self._read("pre-commit") == data, "device changed")
        reopened, receipt = self._vault.load(p.backup, e, self._inventory)
        require(reopened == data and receipt == meta, "backup changed")
        del reopened
        repair = p.action in ("recover", "finish", "resume")
        if repair:
            finish = bundle(request, self._publisher, self._signer) if request else None
            target = self._journal.assess(e, self._inventory, data, finish, resume=p.action=="resume")
            require(sha(canonical(self._journal.cursor)) == p.incident, "incident changed")
        else:
            require(not self._journal.pending(), "incident pending")
            if request:
                folder, mode, settings, subset = request
                pkg = bundle(folder, self._publisher, self._signer)
                require(pkg[0] == p.package, "package changed")
                target = install(data, self._inventory, pkg, mode, settings, subset)
            else:
                target, _ = self._vault.load(p.source, e, self._inventory, restore=True)
                self._inventory.inspect(data)
        require(sha(target) == p.expected and tuple(changes(data, target)) == p.ranges,
                "plan changed")
        self._check()
        require(generation == self._generation, "consent revoked")
        if not p.ranges and not repair:
            self._emit("already-matching")
            return "already-matching"
        if repair:
            self._journal.append("finish" if p.action in ("finish","resume") else "repair", p.backup)
        else:
            self._journal.begin(p, e, data, target)
        self._finished = True
        total = sum(end - start for _, start, end in p.ranges)
        done = 0
        started = False
        try:
            for _, start, end in p.ranges:
                self._boundary(e)
                self._journal.append("write", [start, end])
                self._emit("write-intent", api="write", offset=start, size=end-start)
                self._boundary(e)
                with self._gate:
                    require(generation == self._generation and not self._cancelled(), "revoked")
                    started = True
                    self._io.write(start, target[start:end])
                self._emit("range-check", api="read", offset=start, size=end-start)
                observed = self._io.read_range(start, end-start)
                require(len(observed)==end-start, "short range read")
                if observed != target[start:end]:
                    self._boundary(e)
                    self._journal.append("mismatch", sha(observed))
                    raise Blocked("range readback mismatch")
                done += end - start
                self._emit("write", done, total)
            self._boundary(e)
            self._emit("verify", api="read", offset=0, size=SIZE)
            actual = self._io.read(lambda n: self._emit("verify", n, SIZE))
            require(actual == target and sha(actual) == p.expected, "readback mismatch")
            self._boundary(e)
            self._journal.close()
        except Exception:
            if not started and not repair:
                # This invocation knows it never called the transport. A restart
                # instead has to prove an abandoned preparation from the chain.
                self._journal.close("aborted")
                raise Blocked("stopped before writing") from None
            self._emit("incomplete-keep-power")
            raise Blocked("incident pending - keep power and reopen recovery") from None
        self._emit("verified-boot-pending", api="reboot")
        try:
            self._io.reboot()
        except Exception:
            self._emit("verified-reset-unconfirmed")
            return "verified-reset-unconfirmed"
        return "verified-boot-pending"

    def _boundary(self, evidence):
        require(not self._cancelled() and self._io.inspect() == evidence,
                "interrupted or changed session")
