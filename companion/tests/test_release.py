from dataclasses import asdict
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from pst.commission import sign_unit
from pst.identify import main, Expected, observe
from pst.package import canonical
from pst.policy import Blocked, HARDWARE, sha
from pst.release import stage, sign_manifest
from pst.simulation import Lab, practice_package
from pst.transport import Port


class Release(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.lab = practice_package(Lab(tmp.name))

    def test_identification(self):
        io = self.lab.io
        self.assertEqual(observe(io,Expected(io.e.chip)),(io.e.epoch,"app0"))
        with self.assertRaises(Blocked):
            observe(io,Expected("0"*64))
        port = Port("COM7",1,2,"demo","hub0",None)
        with patch("pst.identify.ports",side_effect=[[port],[],[port]]), \
                patch("pst.identify.connect") as connect, patch("builtins.print"), \
                patch("builtins.input",side_effect=["READ","","",""]):
            connect.return_value.__enter__.return_value = io
            main(io.e.chip)
            self.assertEqual(connect.call_args.args[0],port)
        self.assertFalse(io.writes or io.boots)

    def test_release(self):
        lab = self.lab
        p = lab.source
        raw = canonical(dict(version=1,signer="fixture",hardware=HARDWARE,chip=lab.io.e.chip,
                             epoch=lab.io.e.epoch,psram=8388608,unenrolled=True,
                             releases=list(map(asdict,lab.inventory.releases))))
        (p/"unit.json").write_bytes(raw)
        sign_unit(p,lab.signer,"fixture",sha(raw))
        (p/"firmware.sig").rename(p/"old.sig")
        (p/"do-not-send.pem").write_bytes(b"synthetic")
        digest = sha((p/"firmware.json").read_bytes())
        with self.assertRaises(Blocked):
            sign_manifest(p,lab.signer,"0"*64)
        sign_manifest(p,lab.signer,digest)
        args = lab.signer.public_key().public_bytes_raw(),"fixture",sha(raw),digest
        dest = self.root/"release"
        self.assertEqual(stage(p,dest,*args),args)
        self.assertFalse((dest/"do-not-send.pem").exists())
        with self.assertRaises(Blocked):
            stage(p,self.root/"wrong",*args[:-1],"1"*64)
        (p/"assets.bin").write_bytes(b"bad")
        with self.assertRaises(Blocked):
            stage(p,self.root/"bad",*args)
