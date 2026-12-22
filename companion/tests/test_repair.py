import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from pst.simulation import Lab, approve
from pst.policy import Blocked
from pst.settings import load, save
from pst.vault import Vault


class Repair(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.lab = Lab(tmp.name)

    def test_resume_archive_restore(self):
        lab = self.lab
        with lab.service() as s:
            old = s.backup()
        original = bytes(lab.io.data)
        lab.io.data[65536] = 0
        lab.io.stop = 1
        with lab.service() as s:
            p = s.restore(old)
            self.assertFalse(p.backup_restorable)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        lab.restart()
        with lab.service() as s:
            q = s.recover(resume=True)
            self.assertEqual(q.source,old)
            with self.assertRaises(Blocked):
                s.commit(replace(approve(q),accept_data_loss=False))
            q = s.recover(resume=True)
            s.commit(approve(q))
            self.assertEqual(lab.io.data,original)
            self.assertFalse(s.incident_pending())

    def test_range_mismatch(self):
        lab = self.lab
        original = bytes(lab.io.data)
        write = lab.io.write
        def corrupt(a,b):
            write(a,b)
            lab.io.data[a+8] ^= 1
        lab.io.write = corrupt
        with lab.service() as s:
            with self.assertRaises(Blocked):
                s.commit(approve(s.prepare(lab.source)))
        self.assertEqual(len(lab.io.writes),1)
        lab.io.write = write
        lab.restart()
        with lab.service() as s:
            lab.io.data[0x910008] ^= 2
            with self.assertRaises(Blocked):
                s.recover()
            lab.io.data[0x910008] ^= 2
            s.commit(approve(s.recover()))
            self.assertEqual(lab.io.data,original)

    def test_location(self):
        root = self.root/"practice"
        cfg,_ = load(root)
        alt = self.root/"alt"
        alt.mkdir(mode=0o700)
        save(root,dict(cfg,Backups=str(alt)))
        v = Vault(alt,root/"State")
        from pst.vault import create
        create(v.state/"active",v.seal(dict(root=dict(tx="one"))))
        create(v.state/"location",v.seal(dict(tx="one",path=str(alt))))
        (root/"settings.json").write_bytes(b"{")
        self.assertEqual(load(root)[0]["Backups"],str(alt))
