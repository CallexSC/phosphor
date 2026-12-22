import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path
from pst.art import drawing, COLORS, wavy
from pst.ui import Terminal
from textual.widgets import Checkbox


class Visual(unittest.IsolatedAsyncioTestCase):
    def test_cells(self):
        for frame in range(40):
            lines = drawing(frame,"VFD Cyan").plain.splitlines()
            self.assertEqual(len(lines),36)
            self.assertEqual({len(s) for s in lines},{120})
        self.assertIn("USB-C",lines[17][99:])
        self.assertIn("▀▀▀",lines[9][76:])
        for phase in ("write","backup-first"):
            self.assertNotEqual(wavy(phase,1).plain,wavy(phase,2).plain)

    def test_contrast(self):
        def luma(hexcode):
            def linear(x):
                return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
            return .05+sum(k*linear(c/255) for k,c in zip((.2126,.7152,.0722),bytes.fromhex(hexcode[1:])))
        for bg,fg,focus,edge,warn in COLORS.values():
            for color in (fg,focus,warn):
                self.assertGreaterEqual(luma(color)/luma(bg),4.5)

    @patch("pst.ui.motion_allowed",return_value=True)
    async def test_skip(self,_):
        with tempfile.TemporaryDirectory() as root:
            a = Terminal(Path(root))
            async with a.run_test(size=(120,36)) as p:
                self.assertEqual(a.page,"intro")
                await p.pause(.15)
                await p.press("space")
                self.assertEqual(a.page,"risk")
                self.assertFalse(a.query_one("#accept",Checkbox).value)
                await p.resize_terminal(79,23)
                self.assertFalse(a.fits())

    @patch("pst.ui.motion_allowed",return_value=False)
    async def test_static(self,_):
        with tempfile.TemporaryDirectory() as root:
            a = Terminal(Path(root))
            async with a.run_test(size=(80,24)) as p:
                self.assertEqual(a.page,"risk")
                for i in range(6):
                    a.theme = "pst"+str(i)
                    await p.pause(.05)
                    self.assertTrue(a.fits())
