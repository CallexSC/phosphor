from tempfile import TemporaryDirectory
from unittest import TestCase
from unittest.mock import patch

from fixture import Lab, approve
from pst.policy import Blocked
import pst.journal as journal


class IncidentTests(TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.lab = Lab(tmp.name)

    def test_late_revocation(self):
        lab = self.lab
        def event(e):
            if e["phase"] == "write-intent":
                s.invalidate()
        with lab.service(events=event) as s:
            p = s.prepare(lab.source, "full", "reset")
            with self.assertRaises(Blocked):
                s.commit(approve(p))
            self.assertFalse(s.incident_pending())
        self.assertFalse(lab.io.writes)
        self.assertFalse((lab.v.directory(p.backup) / "planned.bin").exists())

    def test_archive_finish(self):
        lab = self.lab
        lab.io.data[65536] = 0
        lab.io.stop = 1
        with lab.service() as s:
            p = s.prepare(lab.source, "full", "reset")
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        lab.restart()
        with lab.service() as s:
            with self.assertRaises(Blocked):
                s.recover()
            q = s.recover(lab.source)
            self.assertEqual(q.action, "finish")
            self.assertNotEqual(q.backup, p.backup)
            self.assertEqual(s.commit(approve(q)), "verified-boot-pending")
            self.assertFalse(s.incident_pending())

    def test_finish_keep_twice_interrupted(self):
        for mode in ("full", "partial"):
            with self.subTest(mode), TemporaryDirectory() as tmp:
                lab = Lab(tmp)
                lab.io.stop = 1
                with lab.service() as s:
                    p = s.prepare(lab.source, mode, "keep")
                    with self.assertRaises(Blocked):
                        s.commit(approve(p))
                lab.restart()
                lab.io.stop = 2
                with lab.service() as s:
                    with self.assertRaises(Blocked):
                        s.commit(approve(s.recover(lab.source)))
                lab.restart()
                with lab.service() as s:
                    q = s.recover(lab.source)
                    self.assertEqual(p.expected, q.expected)
                    self.assertEqual(s.commit(approve(q)), "verified-boot-pending")

    def test_torn_anchor(self):
        lab = self.lab
        original = bytes(lab.io.data)
        real = journal.atomic
        def fail(path, data):
            if path.name == "active" and lab.io.writes:
                raise OSError("disk")
            real(path, data)
        with lab.service() as s, patch.object(journal, "atomic", fail):
            p = s.prepare(lab.source)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        lab.restart()
        with lab.service() as s:
            s.commit(approve(s.recover()))
        self.assertEqual(original, lab.io.data)

    def test_interrupted_retirement(self):
        lab = self.lab
        with lab.service() as s, patch.object(journal.Journal, "retire", side_effect=OSError):
            p = s.prepare(lab.source)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        n = len(lab.io.writes)
        lab.restart()
        with lab.service() as s:
            self.assertFalse(s.incident_pending())
        self.assertEqual(n, len(lab.io.writes))

    def test_unhealthy(self):
        lab = self.lab
        lab.io.data[0x9000:0xe000] = bytes(0x5000)
        with lab.service() as s:
            ident = s.backup()
            with self.assertRaises(Blocked):
                s.restore(ident)
            with self.assertRaises(Blocked):
                s.prepare(lab.source)
        self.assertFalse(lab.io.writes)
