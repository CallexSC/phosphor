"""Adapter contract tests. Replace enumeration and the ROM before calling connect."""
from dataclasses import asdict, replace
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from fixture import Lab, approve
from pst.inventory import commissioned
from pst.package import canonical
from pst.policy import Blocked, HARDWARE, SIZE, sha
from pst.transport import Port, connect, _identity
from pst.vault import Vault


class ROM:
    sync_stub_detected = False

    def __init__(self):
        self._port = self
        self.closed = self.uploaded = self.reset = False
        self.security = dict(chip_id=9, flags=0, flash_crypt_cnt=0, key_purposes=[0] * 7)
        self.registers = dict.fromkeys(range(0x6000702c, 0x60007040, 4), 0)

    def connect(self, **kw):
        self.options = kw

    def get_security_info(self, cache):
        return self.security

    def _post_connect(self):
        pass

    def read_reg(self, address):
        return self.registers[address]

    def read_mac(self):
        return (1, 2, 3, 4, 5, 6)

    def flash_id(self, cache):
        return 0x1840ef

    def get_chip_revision(self):
        return 2

    def run_stub(self):
        self.uploaded = True
        return self

    def change_baud(self, rate):
        self.rate = rate

    def read_flash(self, start, length, progress):
        progress(length, length, start)
        return b"\xff" * length

    def hard_reset(self):
        self.reset = True

    def close(self):
        self.closed = True


class Boundaries(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.lab = Lab(self.root)

    def test_adapter_without_hardware(self):
        port = Port("COM7", 1, 2, "demo", "hub0", None)
        rom = ROM()
        e = _identity(rom, "initial")
        inv = replace(self.lab.inventory, chip=e.chip, epoch=e.epoch)
        with patch("pst.transport.ports", return_value=(port,)), \
                patch("esptool.targets.esp32s3.ESP32S3ROM", return_value=rom), \
                patch("esptool.attach_flash"), patch("esptool.write_flash") as write:
            with connect(port, inv, consent=True) as adapter:
                self.assertEqual(adapter.inspect().chip, e.chip)
                self.assertEqual(len(adapter.read(lambda n: None)), SIZE)
                self.assertEqual(rom.rate, 921600)
                adapter.write(65536, bytes(4096))
                self.assertEqual(rom.rate, 460800)
                self.assertEqual(rom.WRITE_FLASH_ATTEMPTS, 1)
                self.assertFalse(write.call_args.kwargs["erase_all"])
                self.assertEqual(rom.options["mode"], "no-reset")
                self.assertFalse(rom.reset)
            self.assertTrue(rom.closed)

    def test_restricted_rom(self):
        port = Port("COM7", 1, 2, "demo", "hub0", None)
        for word, mask in ((1, 1), (2, 1 << 18), (3, 1 << 20), (4, 1 << 14),
                           (4, 1 << 4), (4, 1 << 5), (4, 1 << 31), (0, 1)):
            rom = ROM()
            e = _identity(rom, "initial")
            inv = replace(self.lab.inventory, chip=e.chip, epoch=e.epoch)
            rom.registers[0x6000702c + 4 * word] = mask
            with patch("pst.transport.ports", return_value=(port,)), \
                    patch("esptool.targets.esp32s3.ESP32S3ROM", return_value=rom), \
                    patch("esptool.attach_flash"), self.assertRaises(Blocked):
                with connect(port, inv, consent=True):
                    self.fail("restricted unit")
            self.assertFalse(rom.uploaded)
            self.assertTrue(rom.closed)

    def test_commission(self):
        lab = self.lab
        obj = dict(version=1, signer="fixture", hardware=HARDWARE, chip=lab.io.e.chip,
                   epoch=lab.io.e.epoch, psram=8388608, unenrolled=True,
                   releases=list(map(asdict, lab.inventory.releases)))
        raw = canonical(obj)
        (self.root / "unit.json").write_bytes(raw)
        from pst.commission import sign_unit
        self.assertEqual(sign_unit(self.root, lab.signer, "fixture", sha(raw)),
                         sha(lab.signer.public_key().public_bytes_raw()))
        args = (self.root, lab.signer.public_key().public_bytes_raw(), "fixture")
        evidence = dict(boot_history="app0", healthy=True, board_confirmed=True,
                        approved_record=sha(raw))
        self.assertEqual(commissioned(*args, **evidence).inventory, lab.inventory)
        with self.assertRaises(Blocked):
            commissioned(*args, **dict(evidence, approved_record="0" * 64))
        (self.root / "unit.json").write_bytes(raw + b" ")
        with self.assertRaises(Blocked):
            commissioned(*args, **evidence)

    @unittest.skipUnless(os.name == "nt", "Windows DPAPI")
    def test_windows_private_vault(self):
        a, b = self.root / "private-\u00e9", self.root / "keys"
        a.mkdir(mode=0o700)
        b.mkdir(mode=0o700)
        self.lab.v = Vault(a, b)
        with self.lab.service() as service:
            ident = service.backup()
        reloaded = Vault(a, b)
        self.assertEqual(reloaded.pin, self.lab.v.pin)
        reloaded.load(ident, self.lab.io.e, self.lab.inventory, restore=True)

    def test_interrupted_selector(self):
        other = self.root / "selector"
        other.mkdir()
        lab = Lab(other, 1)
        original = bytes(lab.io.data)
        with lab.service() as s:
            p = s.prepare(lab.source, "full")
            lab.io.stop = [r[0] for r in p.ranges].index("selector") + 1
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        lab.restart()
        lab.inventory = replace(lab.inventory, boot_history=None)
        with lab.service() as s:
            repair = s.recover()
            s.commit(approve(repair))
        self.assertEqual(lab.io.data, original)

    def test_interrupted_clean_reverts_stores(self):
        lab = self.lab
        initial = bytes(lab.io.data)
        with lab.service() as s:
            p = s.prepare(lab.source, "full", "reset")
            lab.io.stop = [r[0] for r in p.ranges].index("nvs") + 1
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        lab.restart()
        with lab.service() as s:
            repair = s.recover()
            s.commit(approve(repair))
        self.assertEqual(lab.io.data, initial)

    def test_archive_cannot_become_recovery_source(self):
        lab = self.lab
        lab.io.data[0x10000] = 0
        lab.io.stop = 1
        with lab.service() as s:
            p = s.prepare(lab.source, "full", "reset")
            self.assertFalse(p.backup_restorable)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        lab.restart()
        with lab.service() as s, self.assertRaises(Blocked):
            s.recover()
        self.assertEqual(len(lab.io.writes), 1)

    def test_missing_local_anchor(self):
        lab = self.lab
        lab.io.stop = 1
        with lab.service() as s:
            p = s.prepare(lab.source)
            with self.assertRaises(Blocked):
                s.commit(approve(p))
        (lab.v.state / "active").rename(lab.v.state / "missing")
        lab.restart()
        with lab.service() as s, self.assertRaises(Blocked):
            s.prepare(lab.source)
        self.assertEqual(len(lab.io.writes), 1)

    def test_failed_reset_is_not_an_unverified_write(self):
        with self.lab.service() as s, patch.object(self.lab.io, "reboot", side_effect=OSError):
            p = s.prepare(self.lab.source)
            self.assertEqual(s.commit(approve(p)), "verified-reset-unconfirmed")

    def test_lease(self):
        with self.lab.service(), self.assertRaises(OSError):
            with self.lab.service():
                self.fail("second worker")

    def test_invalidate_while_rechecking(self):
        def resize(event):
            if event["phase"] == "pre-commit":
                service.invalidate()

        with self.lab.service(events=resize) as service:
            p = service.prepare(self.lab.source)
            with self.assertRaises(Blocked):
                service.commit(approve(p))
            self.assertFalse(service.incident_pending())
        self.assertFalse(self.lab.io.writes)

    def test_collision(self):
        with self.lab.service() as s, patch("pst.vault.uuid4") as ids, \
                patch("pst.vault.datetime") as clock:
            ids.return_value.hex = "a" * 32
            now = clock.now.return_value
            now.strftime.return_value = "20261222T120000Z-"
            now.isoformat.return_value = "2026-12-22T12:00:00+00:00"
            first = s.backup()
            with self.assertRaises(OSError):
                s.backup()
            self.lab.v.load(first, self.lab.io.e, self.lab.inventory, restore=True)
        self.assertFalse(self.lab.io.writes)
