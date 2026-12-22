from tempfile import TemporaryDirectory
import unittest

from fixture import Lab, esp, item, selector
from pst.package import NAMES, decode, read
from pst.policy import Blocked, SECTOR, SIZE, image, slot
from pst.package import changes


class Validation(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.lab = Lab(tmp.name)

    def test_bad_json(self):
        for raw in (b"[]", b'{"a":1.0}', b'{"a":NaN}', b"{}{}",
                    b" " * 131073, b"\xef\xbb\xbf{}", b'{"a":1,"a":2}',
                    b'{"x":' + b"[" * 16 + b"]" * 16 + b"}"):
            with self.assertRaises(Blocked):
                decode(raw)

    def test_invalid_images(self):
        blob = esp(5)
        for pos in (0, 1, 12, 14, 15, 23, 28, 32, 36, 200, -33, -1):
            data = bytearray(blob)
            data[pos] ^= 0x80
            with self.assertRaises(Blocked):
                image(bytes(data))

    def test_ota_selection(self):
        one, two = selector(1)[:SECTOR], selector(2)[:SECTOR]
        self.assertEqual(slot(one + two), "app1")
        self.assertEqual(slot(selector(3)[:SECTOR] + two), "app0")
        for records in (one + one, b"\xff" * 8192, bytes(8192), one,
                        one + two[:28] + bytes(4) + two[32:]):
            with self.assertRaises(Blocked):
                slot(records)

    def test_signed_but_unsafe(self):
        lab = self.lab
        for role, bad in (("app0", esp(6)[:-1]), ("table", bytes(3072)),
                          ("selector", selector(2)), ("assets", b"PHPK" + bytes(124)),
                          ("bootloader", bytes(32769))):
            entry = next(c for c in lab.manifest["components"] if c["role"] == role)
            entry.update(item(bad))
            (lab.source / NAMES[role]).write_bytes(bad)
            lab.sign()
            with lab.service() as s, self.assertRaises(Blocked):
                s.prepare(lab.source)
            entry.update(item(lab.files[role]))
            (lab.source / NAMES[role]).write_bytes(lab.files[role])
        self.assertFalse(lab.io.writes or lab.io.reads)

    def test_clean_cannot_clear_enrollment(self):
        lab = self.lab
        lab.io.data[0xff0000] = 0
        with lab.service() as s, self.assertRaises(Blocked):
            s.prepare(lab.source, "full", "reset")
        self.assertFalse(lab.io.writes)

    def test_untrusted_fallback_is_archive_only(self):
        lab = self.lab
        lab.io.data[0x490000] = 0
        with lab.service() as s:
            ident = s.backup()
            with self.assertRaises(Blocked):
                s.restore(ident)
        self.assertFalse(lab.io.writes)

    def test_hardlink(self):
        lab = self.lab
        (lab.source / "alias").hardlink_to(lab.source / "assets.bin")
        with self.assertRaises(Blocked):
            read(lab.source, "assets.bin")

    def test_cancel_during_read(self):
        state = []
        with self.lab.service(events=state.append, cancelled=lambda: len(state) > 0) as s:
            with self.assertRaises(Blocked):
                s.prepare(self.lab.source)
        self.assertFalse(self.lab.io.writes or self.lab.io.boots)

    def test_aligned_intervals(self):
        before = bytes(SIZE)
        after = bytearray(before)
        after[0x10000:0x10000 + 0x41001] = b"X" * 0x41001
        self.assertEqual(list(changes(before, after)),
                         [("app0", 0x10000, 0x50000), ("app0", 0x50000, 0x52000)])
        after[-1] = 1
        with self.assertRaises(Blocked):
            list(changes(before, after))
