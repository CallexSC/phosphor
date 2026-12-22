"""Write-ahead evidence. Missing or divergent local/portable history is a stop."""
from uuid import uuid4

from .package import canonical, changes, read
from .policy import HARDWARE, SIZE, SECTOR, ERASED, require, sha, table
from .vault import atomic, create, sync


class Journal:
    def __init__(self, vault):
        self.v = vault
        self.head = vault.state / "active"

    def pending(self):
        anchor = self.v.unseal(read(self.v.state, "active")) if self.head.exists() else None
        # A portable chain can prevent a new write, never authorize one.
        for path in self.v.root.iterdir():
            if not (path / "intent-0.signed").exists():
                continue
            if anchor and path.name == anchor["root"]["original"]:
                continue
            require((path / "closed").exists(), "missing incident record")
            terminal = self.v.unseal(read(path, "closed"))
            require(terminal["root"]["original"] == path.name and
                    terminal.get("final") in ("verified", "aborted"), "invalid closure")
        if anchor and anchor.get("final"):
            self.retire(anchor)
            return None
        return anchor

    def begin(self, review, evidence, before, expected):
        require(not self.pending(), "incident pending")
        folder = self.v.directory(review.backup)
        self.root = dict(tx=review.transaction, original=review.backup, chip=evidence.chip,
                         epoch=evidence.epoch, hardware=HARDWARE, table=sha(table()),
                         package=review.package, action=review.action, source=review.source,
                         before=sha(before), ranges=sha(canonical(review.ranges)),
                         slot=review.slot, expected=sha(expected))
        self.cursor = dict(root=self.root, seq=0, previous="0" * 64)
        # Keep absolute paths off portable receipts and bind to this local incident.
        atomic(self.v.state / "location", self.v.seal(dict(tx=review.transaction,
                                                          path=str(self.v.root))))
        # Preparation never authorizes a write. Publish its anchor first.
        atomic(self.head, self.v.seal(self.cursor))
        atomic(folder / "planned.bin", expected)
        require(read(folder, "planned.bin", SIZE) == expected, "cannot reopen recovery plan")
        self.append("begin", None)

    def append(self, kind, value):
        folder = self.v.directory(self.root["original"])
        record = dict(**self.cursor, kind=kind, value=value)
        payload = self.v.seal(record)
        seq = record["seq"]
        path = folder / f"intent-{seq}.signed"
        require(not path.exists(), "journal tail")
        atomic(path, payload)
        cursor = dict(root=self.root, seq=seq + 1, previous=sha(payload))
        atomic(self.head, self.v.seal(cursor))
        self.cursor = cursor

    def close(self, status="verified"):
        terminal = dict(**self.cursor, final=status)
        atomic(self.head, self.v.seal(terminal))
        self.retire(terminal)

    def retire(self, terminal):
        folder = self.v.directory(terminal["root"]["original"])
        atomic(folder / "closed", self.v.seal(terminal))
        plan = folder / "planned.bin"
        if plan.exists():
            require(sha(read(folder, plan.name, SIZE)) == terminal["root"]["expected"],
                    "unexpected plan contents")
            plan.unlink()
        sync(folder)
        self.head.rename(self.v.state / (uuid4().hex + ".closed"))
        sync(self.v.state)

    def history(self, evidence):
        anchor = self.pending()
        require(anchor, "no pending incident")
        root = anchor["root"]
        require(root["chip"] == evidence.chip and root["epoch"] == evidence.epoch,
                "different incident unit")
        folder = self.v.directory(root["original"])
        prev = "0" * 64
        records = []
        for i in range(anchor["seq"]):
            payload = read(folder, f"intent-{i}.signed")
            row = self.v.unseal(payload)
            require(row["seq"] == i and row["previous"] == prev and row["root"] == root,
                    "journal chain")
            prev = sha(payload)
            records.append(row)
        require(prev == anchor["previous"] and (not records or records[0]["kind"] == "begin"),
                "journal freshness")
        # Only the anchored prefix was permitted to reach the transport. Retain
        # one uncommitted signed row as evidence without expanding that prefix.
        seq = anchor["seq"]
        tail = folder / f"intent-{seq}.signed"
        require(not any(int(p.stem.split("-")[1]) > seq
                        for p in folder.glob("intent-*.signed")), "journal gap")
        if tail.exists():
            extra = self.v.unseal(read(folder, tail.name))
            require(extra["root"] == root and extra["seq"] == seq
                    and extra["previous"] == prev, "journal conflict")
            tail.rename(folder / (uuid4().hex + ".uncommitted"))
        self.root, self.cursor = root, anchor
        return records

    def assess(self, evidence, inventory, current, finish=None, *, resume=False):
        records = self.history(evidence)
        ident = self.root["original"]
        original, m = self.v.load(ident, evidence, inventory, restore=finish is None and not resume)
        require(m["transactionId"] == self.root["tx"] and m["purpose"] == "before-write"
                and m["receiptKeySha256"] == self.v.pin, "incident provenance")
        planned = read(self.v.directory(ident), "planned.bin", SIZE)
        require(self.root["hardware"] == HARDWARE and self.root["table"] == sha(table())
                and sha(original) == self.root["before"] and len(planned) == SIZE
                and sha(planned) == self.root["expected"]
                and sha(canonical(tuple(changes(original, planned)))) == self.root["ranges"],
                "incident plan changed")
        # Each interrupted attempt ends at its last signed boundary. The next
        # snapshot fixes that intermediate state before a repair can be attempted.
        baseline, target = original, planned
        run = []
        fault = None
        for row in records[1:]:
            if row["kind"] in ("repair", "finish"):
                snapshot, meta = self.v.load(row["value"], evidence, inventory)
                require(meta["purpose"] == "incident" and meta["transactionId"] == self.root["tx"],
                        "missing incident copy")
                check_damage(baseline, target, run, snapshot, fault)
                fault = None
                baseline, target, run = snapshot, (planned if row["kind"] == "finish" else original), []
            elif row["kind"] == "write":
                require(fault is None, "write after failed readback")
                run.append(row["value"])
            elif row["kind"] == "mismatch":
                require(run and fault is None, "unexpected mismatch")
                fault = row["value"]
            else:
                require(row["kind"] == "verified", "invalid incident state")
        check_damage(baseline, target, run, current, fault)
        if resume:
            require(self.root["action"] == "restore" and finish is None,
                    "original restore required")
            source, _ = self.v.load(self.root["source"], evidence, inventory, restore=True)
            require(source == planned, "restore source changed")
            return source
        if finish is not None:
            from dataclasses import replace
            from .package import install
            action = self.root["action"]
            require(action in ("full-reset", "full-keep", "partial-keep")
                    and self.root["package"] == finish[0], "original signed package required")
            mode, setting = action.split("-")
            if setting == "keep":
                # Reuse evidence from verified A, never the damaged incident copy.
                self.v.load(ident, evidence, inventory, restore=True)
            approved = replace(inventory, boot_history=self.root["slot"],
                               storage_healthy=setting == "keep")
            roles = None
            if mode == "partial":
                changed = {name for name, _, _ in changes(original, planned)}
                roles = tuple(changed)
                if not any(set(p["roles"]) == changed and p["mode"] == mode
                           and p["selectedSlot"] in ("either", "ota_" + self.root["slot"][-1])
                           for p in finish[1]["plans"]):
                    roles = None
            require(install(original, approved, finish, mode, setting, roles) == planned,
                    "installation target changed")
            return planned
        return original


def check_damage(before, target, run, now, fault=None):
    authorized = list(changes(before, target))
    require(len(run) <= len(authorized)
            and run == [[start, end] for _, start, end in authorized[:len(run)]],
            "unexpected write intent")
    expected = bytearray(before)
    for start, end in run[:-1]:
        expected[start:end] = target[start:end]
    if run:
        start, end = run[-1]
        if fault is not None:
            require(sha(now[start:end]) == fault, "different failed range")
            expected[start:end] = now[start:end]
            require(now == expected, "changes outside incident")
            return
        for pos in range(start, end, SECTOR):
            block = now[pos:pos + SECTOR]
            goal = target[pos:pos + SECTOR]
            if block not in (before[pos:pos + SECTOR], goal, ERASED * SECTOR):
                # Accept only a programmed prefix followed by an erased suffix.
                n = len(block.rstrip(ERASED))
                require(block[:n] == goal[:n], "unexplained interrupted data")
            expected[pos:pos + SECTOR] = block
    require(now == expected, "changes outside incident")
