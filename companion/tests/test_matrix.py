import tempfile
import unittest
from pst.simulation import Lab, practice_package
from pst.policy import Blocked


class Matrix(unittest.TestCase):
    def test_fixed(self):
        with tempfile.TemporaryDirectory() as d:
            lab = practice_package(Lab(d))
            signature = (lab.source/"firmware.sig").read_bytes()
            with lab.service() as s:
                for roles in (None,["app0"],["assets"]):
                    p = s.prepare(lab.source,roles=roles)
                    self.assertEqual({name for name,_,_ in p.ranges},set(roles or ["app0","assets"]))
                for setting in ("keep","reset"):
                    self.assertEqual(p.package,s.prepare(lab.source,"full",setting).package)
                self.assertEqual(signature,(lab.source/"firmware.sig").read_bytes())
                lab.io.data[65536]=0
                ident=s.backup()
                self.assertIn("ARCHIVE ONLY",s.backup_status)
                with self.assertRaises(Blocked):
                    s.restore(ident)
