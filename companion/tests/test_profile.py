"""Cross-launch safety, local settings and private log checks."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from textual.widgets import Checkbox

from pst.policy import Blocked
from pst.settings import load, save, validate, portable, export
from pst.ui import Terminal


class Profile(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)/"Practice"
        self.cfg, _ = load(self.root)

    def test_invalid_and_portable(self):
        cfg = self.cfg
        with self.assertRaises(Blocked):
            validate(dict(cfg, Logs=cfg["Backups"]),self.root)
        with self.assertRaises(Blocked):
            validate(dict(cfg, Firmware="relative"),self.root)
        portable(self.root,cfg,True)
        self.assertEqual(portable(self.root,cfg,False),cfg)
        with self.assertRaises(FileExistsError):
            portable(self.root,cfg,True)
        (self.root/"settings.json").write_bytes(b"{")
        active = self.root/"State"/"active"
        active.write_bytes(b"untouched")
        restored, warning = load(self.root)
        self.assertEqual(restored,cfg)
        self.assertTrue(warning)
        self.assertEqual(active.read_bytes(),b"untouched")
        self.assertEqual(len(list(self.root.glob("*.invalid"))),1)

    @patch("pst.ui.motion_allowed",return_value=False)
    async def test_keyboard_and_repeat_risk(self,_):
        save(self.root,dict(self.cfg,guide=False))
        for _ in range(2):
            app = Terminal(self.root)
            async with app.run_test(size=(80,24)) as pilot:
                self.assertEqual(app.page,"risk")
                await pilot.press("f1","escape","3")
                self.assertEqual(app.page,"risk")
                self.assertFalse(app.query_one("#accept",Checkbox).value)
                for _ in range(5):
                    if app.focused and app.focused.id=="accept":
                        break
                    await pilot.press("tab")
                await pilot.press("space","tab","enter")
                self.assertEqual(app.page,"menu")
                await pilot.press("f1")
                self.assertEqual(app.page,"help")
                await pilot.press("escape","7")
                self.assertEqual(app.page,"credits")

    def test_log_filename_unique(self):
        logs = self.cfg["Logs"]
        paths = {export(logs,"simulation") for _ in range(2)}
        self.assertEqual(len(paths),2)
        for name in paths:
            self.assertEqual((Path(logs)/name).read_text(),"simulation")
