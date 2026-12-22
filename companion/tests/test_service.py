from dataclasses import replace
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from fixture import Lab, TestVault, approve, assets, esp, item, selector
from pst.package import NAMES, canonical, changes
from pst.policy import Blocked, ERASED, SECTOR, SIZE, WINDOW, region, slot
from pst.transport import Port, candidate, _check_rom


class TransactionTests(unittest.TestCase):
    def lab(self, active=0):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        return Lab(tmp.name, active)

    def test_partial_slots_and_stores(self):
        for active in (0, 1):
            lab = self.lab(active)
            before = bytes(lab.io.data)
            events = []
            with lab.service(events=events.append) as s:
                p = s.prepare(lab.source)
                self.assertEqual(2, lab.io.reads)
                self.assertFalse(lab.io.writes)
                self.assertTrue(p.backup_restorable)
                self.assertEqual(s.commit(approve(p)), "verified-boot-pending")
            expected = bytearray(before)
            for role in (lab.active, "assets"):
                start = WINDOW[role][0]
                blob = lab.files[role]
                expected[start:start + len(blob)] = blob
            self.assertEqual(expected, lab.io.data)
            self.assertEqual(lab.io.boots, 1)
            self.assertNotIn("settings", str(events))
            self.assertEqual([e["phase"] for e in events][-1], "verified-boot-pending")

    def test_manual_single_components(self):
        for role in ("app0", "assets"):
            lab = self.lab()
            lab.manifest["plans"][0]["roles"] = [role]
            lab.sign()
            with lab.service() as s:
                p = s.prepare(lab.source, roles=[role])
                self.assertEqual([role], [r[0] for r in p.ranges])
                s.commit(approve(p))
                self.assertEqual(len(lab.io.writes), 1)

    def test_matching_assets_skipped(self):
        lab = self.lab()
        lab.io.data[0x910000:0x910000 + 124] = assets(6)
        lab.manifest["plans"][0]["compatibleAssets"] = [item(assets(6))]
        lab.sign()
        with lab.service() as s:
            p = s.prepare(lab.source)
            self.assertEqual(["app0"], [r[0] for r in p.ranges])
            s.commit(approve(p))

    def test_noop(self):
        lab = self.lab()
        lab.manifest["plans"][0]["compatibleAssets"] = [item(assets(6))]
        lab.manifest["plans"][0]["compatibleApps"] = [item(esp(5))]
        for role in ("app0", "assets"):
            start = WINDOW[role][0]
            lab.io.data[start:start + len(lab.files[role])] = lab.files[role]
        lab.sign()
        with lab.service() as s:
            p = s.prepare(lab.source)
            self.assertEqual("already-matching", s.commit(approve(p)))
        self.assertFalse(lab.io.writes or lab.io.boots)

    def test_full_keep_and_restore(self):
        lab = self.lab(1)
        original = bytes(lab.io.data)
        with lab.service() as s:
            p = s.prepare(lab.source, "full")
            s.commit(approve(p))
        for name in ("app1", "ffat", "nvs", "secure_nvs"):
            self.assertEqual(region(original, name), region(lab.io.data, name))
        self.assertEqual(slot(region(lab.io.data, "selector")), "app0")
        lab.restart()
        lab.inventory = replace(lab.inventory, boot_history="app0")
        with lab.service() as s:
            q = s.restore(p.backup)
            self.assertNotEqual(p.backup, q.backup)
            s.commit(approve(q))
        self.assertEqual(original, lab.io.data)

    def test_clean_experimental(self):
        lab = self.lab(1)
        lab.io.data[0x490000] = 0
        lab.io.data[0x610000] = 1
        lab.io.data[0x900000] = 2
        lab.io.data[0x180000] = 3
        with lab.service() as s:
            p = s.prepare(lab.source, "full", "reset")
            self.assertFalse(p.backup_restorable)
            s.commit(approve(p))
        expected = bytearray(ERASED * SIZE)
        for role in ("bootloader", "table", "selector", "app0", "assets"):
            start = WINDOW[role][0]
            blob = lab.files[role]
            expected[start:start + len(blob)] = blob
        self.assertEqual(expected, lab.io.data)
        with lab.service() as s, self.assertRaises(Blocked):
            s.restore(p.backup)

    def test_failure_after_intent(self):
        lab = self.lab()
        lab.io.bad_read = 4
        with lab.service() as s:
            p = s.prepare(lab.source)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        self.assertFalse(lab.io.boots)
        lab.restart()
        with lab.service() as s:
            with self.assertRaises(Blocked):
                s.prepare(lab.source)
            r = s.recover()
            s.commit(approve(r))
        self.assertEqual(1, lab.io.boots)

    def incident(self):
        lab = self.lab()
        initial = bytes(lab.io.data)
        lab.io.stop = 2
        with lab.service() as s:
            p = s.prepare(lab.source)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        self.assertEqual(len(lab.io.writes), 2)
        self.assertFalse(lab.io.boots)
        lab.restart()
        return lab, p, initial

    def test_two_interruptions(self):
        lab, p, initial = self.incident()
        lab.io.stop = 3
        with lab.service() as s:
            b = s.recover()
            self.assertEqual(b.source, p.backup)
            self.assertFalse(b.backup_restorable)
            with self.assertRaises(Blocked):
                s.commit(approve(b))
        lab.restart()
        with lab.service() as s:
            c = s.recover()
            self.assertEqual(3, len({p.backup, b.backup, c.backup}))
            s.commit(approve(c))
        self.assertEqual(initial, lab.io.data)
        self.assertEqual(1, lab.io.boots)
        self.assertFalse((lab.v.state / "active").exists())

    def test_incident_fail_closed(self):
        for fault in ("outside", "in-flight", "history", "journal", "plan", "bad-B", "A", "other"):
            with self.subTest(fault=fault):
                lab, p, initial = self.incident()
                folder = lab.v.directory(p.backup)
                if fault == "outside":
                    lab.io.data[0x9000] ^= 1
                elif fault == "in-flight":
                    lab.io.data[0x10000] ^= 1
                elif fault == "history":
                    (folder / "intent-1.signed").write_bytes(b"bad")
                elif fault == "journal":
                    (lab.v.state / "active").write_bytes(b"bad")
                elif fault == "plan":
                    (folder / "planned.bin").write_bytes(b"bad")
                elif fault == "bad-B":
                    lab.io.bad_read = lab.io.reads + 2
                elif fault == "A":
                    (folder / "flash.bin").write_bytes(b"bad")
                else:
                    lab.io.e = replace(lab.io.e, chip="f" * 64)
                with lab.service() as s, self.assertRaises(Blocked):
                    s.recover()
                self.assertEqual(len(lab.io.writes), 2)
                self.assertFalse(lab.io.boots)
                self.doCleanups()

    def test_preflight_faults(self):
        for fault in ("wrong flash", "security", "revision", "unhealthy", "enrollment",
                      "protected", "layout", "pending", "wrong slot", "short", "mismatch"):
            with self.subTest(fault=fault):
                lab = self.lab()
                io = lab.io
                if fault == "wrong flash":
                    io.e = replace(io.e, capacity=SIZE // 2)
                elif fault == "security":
                    io.e = replace(io.e, development=False)
                elif fault == "revision":
                    io.e = replace(io.e, revision=3)
                elif fault == "unhealthy":
                    lab.inventory = replace(lab.inventory, storage_healthy=False)
                elif fault == "enrollment":
                    io.data[0x9000:0x900b] = b"phos-enroll"
                elif fault == "protected":
                    io.data[-1] = 0
                elif fault == "layout":
                    io.data[0x8000] ^= 1
                elif fault == "pending":
                    io.data[0xe018] = 1
                elif fault == "wrong slot":
                    io.data[0xe000:0x10000] = selector(2)
                elif fault == "short":
                    io.short = 1
                else:
                    io.bad_read = 2
                with lab.service() as s, self.assertRaises(Blocked):
                    s.prepare(lab.source)
                self.assertFalse(io.writes or io.boots)
                self.doCleanups()

    def test_bad_packages(self):
        for fault in ("unsigned", "truncated", "digest", "schema", "offset", "missing",
                      "transition", "roles", "newer", "duplicate", "alias", "ambiguous",
                      "unknown", "bad-pair", "unreviewed"):
            with self.subTest(fault=fault):
                lab = self.lab()
                m = lab.manifest
                if fault == "truncated":
                    (lab.source / NAMES["assets"]).write_bytes(b"PHPK")
                elif fault == "digest":
                    m["components"][0]["sha256"] = "0" * 64
                elif fault == "schema":
                    m["schemaVersion"] = 2
                elif fault == "offset":
                    m["components"][2]["offset"] = 0x9000
                elif fault == "missing":
                    m["components"].pop()
                elif fault == "transition":
                    m["transitions"] = ["encrypt"]
                elif fault == "roles":
                    m["plans"][0]["roles"] = ["app1"]
                elif fault == "newer":
                    m["minimumPst"] = "2.0.0"
                elif fault == "alias":
                    m["components"][0]["filename"] = "../x.bin"
                elif fault == "ambiguous":
                    m["plans"].append(dict(m["plans"][0], roles=["assets"]))
                elif fault == "unknown":
                    m["extra"] = True
                elif fault == "bad-pair":
                    m["plans"][0]["compatibleApps"] = [item(esp(8))]
                elif fault == "unreviewed":
                    m["version"] = "other"
                lab.sign(b'{"kind":"bad",' + canonical(m)[1:] if fault == "duplicate" else None)
                if fault == "unsigned":
                    (lab.source / "firmware.sig").write_bytes(bytes(64))
                with lab.service() as s, self.assertRaises(Blocked):
                    s.prepare(lab.source)
                self.assertFalse(lab.io.writes or lab.io.boots)
                self.doCleanups()

    def test_consent_binding(self):
        for fault in ("decline", "suffix", "token", "loss", "invalidate", "link",
                      "changed-package", "changed-unit", "changed-backup"):
            with self.subTest(fault=fault):
                lab = self.lab()
                with lab.service() as s:
                    p = s.prepare(lab.source, "full", "reset")
                    c = approve(p)
                    if fault == "decline":
                        c = replace(c, confirmed=False)
                    elif fault == "suffix":
                        c = replace(c, suffix="wrong")
                    elif fault == "token":
                        c = replace(c, token="old")
                    elif fault == "loss":
                        c = replace(c, accept_data_loss=False)
                    elif fault == "invalidate":
                        s.invalidate()
                    elif fault == "link":
                        lab.io.e = replace(lab.io.e, session="other")
                    elif fault == "changed-package":
                        lab.manifest["packageId"] = "different"
                        lab.sign()
                    elif fault == "changed-unit":
                        lab.io.data[0x9010] ^= 1
                    else:
                        (lab.v.directory(p.backup) / "backup.sig").write_bytes(bytes(64))
                    with self.assertRaises(Blocked):
                        s.commit(c)
                    with self.assertRaises(Blocked):
                        s.commit(approve(p))
                self.assertFalse(lab.io.writes or lab.io.boots)
                self.doCleanups()

    def test_backup_key_and_identity(self):
        lab = self.lab()
        with lab.service() as s:
            ident = s.backup()
        pin = lab.v.pin
        from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
        key = Ed25519PrivateKey.generate()
        lab.v = TestVault(lab.folder, key)
        with lab.service() as s, self.assertRaises(Blocked):
            s.restore(ident)
        lab.v = TestVault(lab.folder, key, [pin])
        with lab.service() as s:
            s.restore(ident)
        lab.io.e = replace(lab.io.e, epoch="e" * 64)
        lab.inventory = replace(lab.inventory, epoch="e" * 64)
        with lab.service() as s, self.assertRaises(Blocked):
            s.restore(ident)
        self.assertFalse(lab.io.writes)

    def test_no_space(self):
        lab = self.lab()
        with patch("pst.vault.shutil.disk_usage") as usage:
            usage.return_value.free = SIZE
            with lab.service() as s, self.assertRaises(Blocked):
                s.prepare(lab.source)
        self.assertEqual(lab.io.reads, 0)

    def test_cancel_after_first_range(self):
        lab = self.lab()
        with lab.service(cancelled=lambda: bool(lab.io.writes)) as s:
            p = s.prepare(lab.source)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        self.assertEqual(len(lab.io.writes), 1)
        self.assertFalse(lab.io.boots)

    def test_usb_candidates(self):
        a = Port("COM4", 1, 2, "demo", "hub1", None)
        b = replace(a, device="COM6")
        c = replace(a, device="COM8", location="hub2")
        self.assertEqual(candidate([a], [], [b]), b)
        for snapshots in (([a], [], [c]), ([a, c], [], [b]), ([a], [a], [b])):
            with self.assertRaises(Blocked):
                candidate(*snapshots)
        with self.assertRaises(Blocked):
            _check_rom(dict(chip_id=9, flags=4))
