"""Exercise the installed UI and spawned worker without touching user data or USB."""
import asyncio
import re
from pathlib import Path
from tempfile import TemporaryDirectory
from textual.widgets import Checkbox, Input
from .settings import DEMO
from .ui import Terminal


async def exercise(shots=None):
    if not DEMO:
        raise RuntimeError("Practice build required")
    with TemporaryDirectory() as tmp:
        app = Terminal(Path(tmp)/"Practice")
        async with app.run_test(size=(120,36)) as pilot:
            async def expect(page):
                for _ in range(600):
                    await pilot.pause(.05)
                    if not app.busy and not app.changing:
                        break
                if app.page!=page or app.busy:
                    raise RuntimeError("Expected "+page+" after "+app.operation+" "+app.result)
                if shots and page in ("menu","review","output"):
                    svg = app.export_screenshot(title="PST / Practice")
                    svg = re.sub(r"@font-face\s*\{[^}]*\}","",svg)
                    if "url('http" in svg or "url(https" in svg:
                        raise ValueError("remote font")
                    (shots/(page+".svg")).write_text(svg,encoding="utf8")

            if app.page=="intro":
                await pilot.press("space")
            await expect("risk")
            await pilot.click("#accept")
            await pilot.click("#enter")
            await pilot.click("#understand")
            await expect("menu")
            await pilot.press("3")
            await expect("identify")
            app.query_one("#manual",Input).value = "COM8"
            app.query_one("#board",Checkbox).value = True
            await app.choose("start")
            await expect("review")
            app.query_one("#suffix",Input).value = app.review["suffix"]
            app.query_one("#confirm",Checkbox).value = True
            await app.choose("commit")
            await expect("output")
            if app.result.splitlines()[0]!="verified-boot-pending" or app.pending:
                raise RuntimeError("Practice verification failed")
            worker = app.worker
        await asyncio.to_thread(worker.join,10)
        if worker.exitcode!=0:
            raise RuntimeError("Worker shutdown failed")
    print("PASS  Practice UI / spawned worker / backup / partial / readback / shutdown")
