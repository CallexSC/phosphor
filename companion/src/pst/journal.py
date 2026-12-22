"""Write-ahead evidence. Missing or divergent local/portable history is a stop."""
from uuid import uuid4

from .package import canonical, changes, read
from .policy import HARDWARE, SIZE, SECTOR, ERASED, require, sha, table
from .vault import atomic, create, sync


class Journal:
    def __init__(self, vault):
        self.v = vault
        self.head = vault.state / "active"
        self.guard = vault.state / "unfinished"

    def pending(self):
        if not self.head.exists():
            require(not self.guard.exists(), "missing incident record")
            return None
        anchor = self.v.unseal(read(self.v.state, "active"))
        require(self.v.unseal(read(self.v.state, "unfinished")) == anchor["root"],
                "mismatched transaction")
        return anchor

    def begin(self, review, evidence, before, expected):
        require(not self.pending(), "incident pending")
        folder = self.v.directory(review.backup)
        create(folder / "planned.bin", expected)
        require(read(folder, "planned.bin", SIZE) == expected, "cannot reopen recovery plan")
        self.root = dict(tx=review.transaction, original=review.backup, chip=evidence.chip,
                         epoch=evidence.epoch, hardware=HARDWARE, table=sha(table()),
                         package=review.package, action=review.action, source=review.source,
                         before=sha(before), ranges=sha(canonical(review.ranges)),
                         expected=sha(expected))
        create(self.guard, self.v.seal(self.root))
        sync(self.v.state)
        self.cursor = dict(root=self.root, seq=0, previous="0" * 64)
        self.append("begin", None)

    def append(self, kind, value):
        folder = self.v.directory(self.root["original"])
        record = dict(**self.cursor, kind=kind, value=value)
        payload = self.v.seal(record)
        seq = record["seq"]
        # A divergent tail after a crash cannot authorize any additional write.
        create(folder / f"intent-{seq}.signed", payload)
        sync(folder)
        self.cursor = dict(root=self.root, seq=seq + 1, previous=sha(payload))
        atomic(self.head, self.v.seal(self.cursor))

    def close(self):
        self.append("verified", None)
        closed = uuid4().hex
        self.head.rename(self.v.state / (closed + ".closed"))
        self.guard.rename(self.v.state / (closed + ".history"))
        sync(self.v.state)

    def history(self, evidence):
        anchor = self.pending()
        require(anchor, "no pending incident")
        root = anchor["root"]
        require(root["chip"] == evidence.chip and root["epoch"] == evidence.epoch,
                "different incident unit")
        folder = self.v.directory(root["original"])
        require(not (folder / f'intent-{anchor["seq"]}.signed').exists(), "journal tail")
        prev = "0" * 64
        records = []
        for i in range(anchor["seq"]):
            payload = read(folder, f"intent-{i}.signed")
            row = self.v.unseal(payload)
            require(row["seq"] == i and row["previous"] == prev and row["root"] == root,
                    "journal chain")
            prev = sha(payload)
            records.append(row)
        require(prev == anchor["previous"] and records[0]["kind"] == "begin",
                "journal freshness")
        self.root, self.cursor = root, anchor
        return records

    def assess(self, evidence, inventory, current):
        records = self.history(evidence)
        ident = self.root["original"]
        original, m = self.v.load(ident, evidence, inventory, restore=True)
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
        for row in records[1:]:
            if row["kind"] == "repair":
                snapshot, meta = self.v.load(row["value"], evidence, inventory)
                require(meta["purpose"] == "incident" and meta["transactionId"] == self.root["tx"],
                        "missing incident copy")
                check_damage(baseline, target, run, snapshot)
                baseline, target, run = snapshot, original, []
            elif row["kind"] == "write":
                run.append(row["value"])
            else:
                require(row["kind"] == "verified", "invalid incident state")
        check_damage(baseline, target, run, current)
        return original


def check_damage(before, target, run, now):
    authorized = list(changes(before, target))
    require(len(run) <= len(authorized)
            and run == [[start, end] for _, start, end in authorized[:len(run)]],
            "unexpected write intent")
    expected = bytearray(before)
    for start, end in run[:-1]:
        expected[start:end] = target[start:end]
    if run:
        start, end = run[-1]
        for pos in range(start, end, SECTOR):
            block = now[pos:pos + SECTOR]
            goal = target[pos:pos + SECTOR]
            if block not in (before[pos:pos + SECTOR], goal, ERASED * SECTOR):
                # Accept only a programmed prefix followed by an erased suffix.
                n = len(block.rstrip(ERASED))
                require(block[:n] == goal[:n], "unexplained interrupted data")
            expected[pos:pos + SECTOR] = block
    require(now == expected, "changes outside incident")
