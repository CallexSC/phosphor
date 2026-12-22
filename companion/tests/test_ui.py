import tempfile
import unittest
from pathlib import Path
from textual.widgets import Checkbox, Input, Select
from pst.ui import Terminal
from pst.settings import DEMO, load, save


@unittest.skipUnless(DEMO, "Synthetic builds only")
class Console(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "Practice"
        cfg, _ = load(self.root)
        cfg["intro"] = False
        save(self.root, cfg)
        a = self.app = Terminal(self.root)
        self.p = await self.enterAsyncContext(a.run_test(size=(120,36)))
        await self.p.click("#enter")
        self.assertEqual(a.page, "risk")
        await self.p.click("#accept")
        await self.p.click("#enter")
        await self.p.click("#understand")
        self.assertEqual(a.page, "menu")

    async def ready(self, page):
        for _ in range(400):
            await self.p.pause(.05)
            if not self.app.busy and not self.app.changing:
                break
        self.assertEqual(self.app.page, page, self.app.transcript[-3:])

    async def start(self, interrupt=False):
        a = self.app
        a.query_one("#manual",Input).value = "COM8"
        a.query_one("#board",Checkbox).value = True
        a.query_one("#interrupt",Checkbox).value = interrupt
        await a.choose("start")
        await self.ready("review")

    async def approve(self, loss=False):
        a = self.app
        a.query_one("#suffix",Input).value = a.review["suffix"]
        a.query_one("#confirm",Checkbox).value = True
        if loss:
            await a.choose("commit")
            self.assertEqual(a.page,"review")
            a.query_one("#loss",Checkbox).value = True
        await a.choose("commit")
        await self.ready("output")

    async def test_partial(self):
        a = self.app
        await self.p.press("3")
        for i in range(3):
            await a.choose("scan")
            await self.ready("identify")
            self.assertEqual(a.step,i+1)
        a.query_one("#board",Checkbox).value = True
        await a.choose("start")
        await self.ready("review")
        await a.choose("commit")
        self.assertEqual(a.page,"review")
        await self.approve()
        self.assertIn("verified-",a.result)
        await a.choose("save")
        self.assertEqual(len(list((self.root/"Logs").glob("*.txt"))),1)

    async def test_recovery(self):
        a = self.app
        await self.p.press("2")
        await a.choose("clean")
        await self.start(True)
        await self.approve(True)
        self.assertTrue(a.pending,a.result)
        await a.choose("back")
        await a.choose("partial")
        self.assertEqual(a.page,"recovery")
        await a.choose("recover")
        await self.start()
        await self.approve(True)
        self.assertFalse(a.pending,a.result)

    async def test_preferences_and_resize(self):
        a = self.app
        await self.p.press("5")
        a.query_one("#autosave",Checkbox).value = True
        await a.choose("apply")
        self.assertTrue(load(self.root)[0]["autosave"])
        await self.p.press("2")
        await a.choose("keep")
        await self.start()
        await self.p.resize_terminal(80,24)
        await self.ready("output")
        self.assertFalse(a.pending)
        self.assertFalse((self.root/"State"/"simulator.bin").exists())
        self.assertTrue(list((self.root/"Logs").glob("*.txt")))

    async def test_restore(self):
        a = self.app
        await self.p.press("1")
        a.query_one("#manual",Input).value = "COM8"
        a.query_one("#board",Checkbox).value = True
        await a.choose("start")
        await self.ready("output")
        self.assertIn("Backup verified",a.result)
        backup = next((self.root/"Backups").glob("*Z-*")).name
        await a.choose("back")
        await self.p.press("2")
        await a.choose("keep")
        await self.start()
        await self.approve()
        self.assertIn("verified-",a.result)
        await a.choose("back")
        await self.p.press("4")
        a.query_one("#archive",Select).value = backup
        await self.start()
        await self.approve(True)
        self.assertIn("verified-",a.result)

    async def test_restart_finish_and_update(self):
        a = self.app
        await self.p.press("2")
        await a.choose("clean")
        await self.start(True)
        await self.approve(True)
        self.assertTrue(a.pending)
        # Simulate the session ending with an unresolved incident.
        from pst.worker import send
        send(a.pipe,"quit")
        a.worker.join(10)
        self.assertEqual(a.worker.exitcode,0)
        await a.choose("back")
        await a.choose("recovery")
        await a.choose("finish")
        await self.start()
        await self.approve(True)
        self.assertFalse(a.pending,a.result)
        self.assertIn("verified-",a.result)
        await a.choose("back")
        await self.p.press("3")
        await self.start()
        await self.approve()
        self.assertIn("Already matches",a.result)

    async def test_partial_choices(self):
        a = self.app
        digest = None
        for choice in ("assets","app"):
            await self.p.press("3")
            a.query_one("#roles",Select).value = choice
            await self.start()
            if digest:
                self.assertEqual(digest,a.review["package"])
            digest = a.review["package"]
            self.assertEqual({row[0] for row in a.rows},{"app0" if choice=="app" else "assets"})
            await self.approve()
            self.assertIn("verified-",a.result)
            await a.choose("back")
