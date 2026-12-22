"""PST console. Only the child process owns the transport and consent record."""
import multiprocessing as mp
import time
import re
from datetime import datetime, timezone
from pathlib import Path

from textual import on
from textual.app import App, ComposeResult
from textual.containers import VerticalScroll, Horizontal
from textual.widgets import Static, Button, Checkbox, Input, Select, DirectoryTree, Log
from textual.events import Key

from . import VERSION
from .art import theme, motion_allowed, drawing, wavy
from .settings import home, load, save, validate, export, DEMO, THEMES, FOLDERS, OPTIONS
from .package import decode
from .worker import run, send

MENU = ("Backup Device", "Full Firmware Flash", "Partial Firmware Flash", "Restore Backup",
        "Settings", "Help / User Guide", "Licenses & Credits", "Exit Terminal")
PAGES = ("backup", "full", "partial", "restore", "settings", "help", "credits", "exit")
RISK = """Firmware flashing is at your own risk. Incorrect flashing or power loss can make
the device unusable. A verified backup cannot guarantee recovery. Backups may
contain passwords and appointments. Keep them private and off shared drives.

This software is provided without warranty to the extent permitted by law.
Applicable statutory rights remain unaffected."""
GUIDE = """On Windows connect Wavy by USB-C data cable. Practice needs no cable.
Keep stable power and close other serial tools. Follow the
unplug and reconnect prompts to identify the port. Check the actual board.
Use the reviewed package in Firmware. A double-read backup precedes every write.

For Christmas choose Full and Keep. Use BOOT through RESET for USB discovery. Keep
preserves compatible storage. Clean removes local data. Restore requires a
trusted backup of this unit. Security restrictions can prevent recovery.

Copy or save the operation log. Change folders, motion and colors in Settings.
Press F1 for help and recovery instructions."""
HELP = """01 Start / 02 Identify • Plug Wavy into Windows with a USB-C data cable.
No USB port? Try a direct port. Check Device Manager for
the correct driver. Close serial monitors. Isolate other USB boards. Enter ROM
by holding BOOT through RESET, then releasing BOOT. Never start a damaged app.

03 Packages / 04 Backup / 05 Install • Partial updates the app or pictures.
Full also installs boot components. Keep retains compatible data. Clean erases it.
Use Backup first. The exact location is shown in Settings. Restore only a
verified same-unit backup. Save the receipt fingerprint separately.
06 Restore / 07 Security • Older firmware needs compatible storage and security.
Secure Boot restricts signers. Flash encryption may tie bytes to one unit.
Restricted access, unknown hardware and unreviewed packages block writing.

08 Recovery • After an interruption keep stable power. Preserve the original A. Enter ROM
and select Recovery. A new copy B records the incomplete state. Restore A if
trusted. For a failed installation choose Finish with the original signed
package. For a failed restore, finish the original trusted restore. If blocked, save a redacted
log and contact the maintainer. Never share your backup.

09 Preferences / 10 Credits • Use Copy or Save below the output. Settings controls
motion, folders and logs. Press 7 on the menu for licenses and project links.
Choose Guide to revisit the walkthrough. The manual is in manual/index.html."""
LOSS = """DATA LOSS • Wi-Fi, settings, alarms and Agenda can be replaced or removed.
A clean installation also clears the fallback slot. The memory card is untouched."""
ACTIONS = {"backup":"Backup Device", "partial":"Partial • keep settings",
           "full":"Full • keep settings", "clean":"Clean installation",
           "restore":"Restore Backup", "recover":"Restore original A",
           "resume":"Finish original trusted restore", "finish":"Finish trusted installation"}


class Terminal(App):
    TITLE = "Phosphor Service Terminal"
    BINDINGS = [("f1", "help", "Help"), ("escape", "back", "Back"),
                ("ctrl+q", "quit", "Exit")]
    CSS = """
    Screen { background:$background; color:$foreground; align:center middle; }
    #drawing {width:120;height:36;color:$primary;}
    #face {height:3;color:$primary;}
    #panel { width:100%; max-width:120; height:1fr; padding:0 2; border:solid $secondary; }
    #brand, #keys {width:100%;max-width:120;height:1;padding:0 2;background:$surface;color:$primary;}
    #title { color:$primary; text-style:bold; margin:1 0; }
    Static {height:auto;}
    Button {height:1; min-width:12; border:none; width:100%; text-align:left; padding:0 2; background:$surface; color:$foreground; margin-top:1;}
    Button:focus,Button:hover {background:$primary;color:$background;text-style:bold underline;}
    Checkbox {height:3;border:none;background:transparent;}
    Checkbox:focus, Input:focus, Select:focus {border:heavy $primary;}
    Input,Select {width:100%;height:3;}
    #status {color:$warning;margin-top:1;}
    Log {height:10; border:solid $secondary; margin-top:1;}
    DirectoryTree {height:12;}
    Horizontal {height:3;}
    Horizontal Button {width:1fr;}
    """
    def __init__(self, root=None):
        super().__init__()
        self.root = root or home()
        self.cfg, self.warning = load(self.root)
        for name in THEMES:
            self.register_theme(theme(name))
        self.theme = theme(self.cfg["theme"]).name
        self.animate = motion_allowed()
        self.page = "intro" if self.animate and self.cfg["intro"] else "risk"
        self.phase = ""
        self.started = 0
        self.operation = ""
        self.transcript = []
        self.rows = []
        self.review = None
        self.step = 0
        self.busy = False
        self.changing = False
        self.worker = None
        self.pending = False
        self.first = True
        self.result = ""
        self.draft = {}
        self.connection = ""
        self.fingerprint = ""

    def compose(self) -> ComposeResult:
        if self.page=="intro":
            yield Static(self.frame(0),id="drawing")
            return
        label = "SIMULATION ONLY • NO USB" if DEMO else "USB • LIVE EDITION"
        yield Static(f"PHOSPHOR   /   SERVICE TERMINAL    {VERSION}    {label}", id="brand")
        with VerticalScroll(id="panel"):
            yield Static(self.page.upper().replace("_"," "), id="title")
            if self.page in ("menu","identify","working","output"):
                yield Static(wavy(self.phase if self.page in ("working","output") else "",0),id="face")
            yield from self.controls()
            yield Static(self.warning, id="status", markup=False)
        yield Static("↑ ↓  Move    Tab  Next    Space  Check    Enter  Select    Esc  Back    F1  Help", id="keys")

    def controls(self):
        def btn(name, label):
            return Button(label, id=name)
        p = self.page
        if p == "risk":
            yield Static(RISK)
            yield Checkbox("I understand and accept the risks", id="accept")
            yield btn("enter","Continue")
            yield btn("exit","Exit")
        elif p == "guide":
            yield Static(GUIDE)
            yield Checkbox("Do not show this guide on startup again", not self.cfg["guide"], id="hide")
            yield btn("understand","I understand")
        elif p == "menu":
            if DEMO:
                yield Static("Practice board • All reads and writes use synthetic data.")
            if self.pending:
                yield Static("! Incomplete transaction. Maintain power. Open Recovery before other work.")
                yield btn("recovery","Recovery")
            for n,(name,title) in enumerate(zip(PAGES,MENU),1):
                yield btn(name,f"{n}   {title}")
            if not self.pending:
                yield btn("recovery","R   Recovery")
            yield btn("output","Operation log")
        elif p == "full":
            yield btn("keep","Keep my settings  •  recommended")
            yield Static("Reinstall boot components, app0 and pictures. Preserve compatible storage.")
            yield btn("clean","Clean installation  •  remove local data")
            yield Static(LOSS)
        elif p == "recovery":
            yield Static(HELP)
            yield btn("recover","Restore original A")
            yield btn("resume","Finish original trusted restore")
            yield btn("finish","Finish trusted installation")
        elif p == "identify":
            yield Static(ACTIONS[self.operation])
            if DEMO:
                yield Static("Simulated cable. Click through all three snapshots. No real device required.")
            else:
                yield Static("Connect Wavy to Windows by USB-C data cable. Hold BOOT through RESET, "
                             "then release BOOT. After reconnecting repeat this before scanning. "
                             "During recovery keep battery power and use manual ROM port entry.")
            yield btn("scan",("1   Connected • scan ports","2   Unplug • scan again",
                              "3   Reconnect • scan again","Port candidate found • restart discovery")[self.step])
            yield Static("Manual mode • optional exact COM name, same mandatory checks")
            yield Input(placeholder="Automatic selection",id="manual")
            if self.operation == "restore":
                items = [(x.name,x.name) for x in sorted(Path(self.cfg["Backups"]).glob("*Z-*"),reverse=True)
                         if (x/"backup.json").is_file() and not x.name.endswith(".partial")]
                if items:
                    yield Select(items,id="archive",prompt="Select a backup for validation")
                else:
                    yield Static("No backups here. Check Settings or create a backup first.")
            if self.operation in ("restore","resume"):
                yield Static("Different Windows profile? Enter the 64-digit receipt fingerprint saved "
                             "separately before the incident. Never copy it from the backup. "
                             "Trust applies only to this request.")
                yield Input(placeholder="Same profile • leave empty",id="prior")
                yield Checkbox("I independently verified the old fingerprint",id="independent")
            if self.operation in ("full","clean","partial"):
                yield Static("Guided uses the configured package. Advanced can require an exact "
                             "firmware.json SHA-256 from the maintainer.")
                yield Input(placeholder="Optional advanced manifest SHA-256",id="expected")
            if self.operation == "partial":
                if not DEMO:
                    yield Static("Use Guided for both. Application alone needs RC1 assets installed first.")
                yield Select([("Guided • approved plan","guided"),("Application only","app"),
                              ("Assets only","assets")],value="guided",allow_blank=False,id="roles")
            if DEMO:
                yield Checkbox("Simulate cable loss during first write",id="interrupt")
            else:
                yield Static("PST checks the startup slot automatically. For Keep, first check "
                             "that your settings survive a normal restart.")
                yield Checkbox("Wavy restarted normally and remembered my settings",id="healthy")
            yield Checkbox("Confirmed Rev1.1 Case A • consent to connect and read privately",id="board")
            yield btn("start","Check identity and continue")
        elif p == "review":
            r = self.review
            yield btn("cancel","Cancel • no write")
            yield Static("Verified • ESP32-S3 rev 0.2, 16 MiB, open development security. "
                         "Secure Boot and flash encryption off. No security transition approved.")
            yield Static(f"{ACTIONS[self.operation]}     Unit suffix {r['suffix']}     Version {r['version']}\n"
                         f"Port {self.connection}   Slot {r['slot'] or 'not established'}   Transaction {r['transaction']}\n"
                         f"Package       {r['package'] or 'local archive'}\n"
                         f"Before        {r['before']}\n"
                         f"Safety copy   {r['backup']}\nOriginal      {r['source'] or 'Current unit'}\n"
                         f"Plan digest   {r['expected']}",markup=False)
            if not r["backup_restorable"]:
                yield Static("! Current snapshot is archive-only. It cannot be used to restore firmware.")
            if self.operation in ("clean","restore","recover","finish","resume"):
                yield Static("Resume Keep with original storage. Interruption risks data loss."
                             if self.operation=="finish" and r["version"].endswith("-keep") else LOSS)
                yield Checkbox("I accept the listed data loss",id="loss")
            else:
                yield Static("Keep storage • check retained settings after boot. Power loss may prevent boot.")
            yield Static("Approved erase ranges • end address excluded\n" +
                         ("\n".join(f"{n:12} 0x{a:08X} – 0x{b:08X}" for n,a,b in self.rows)
                          or "Already matching • no sectors to change"),markup=False)
            yield Input(placeholder="Type the unit suffix",id="suffix")
            choices = sorted({f"{int(r['suffix'],16)^mask:06x}" for mask in (0,0x134ac8,0x957cf1)})
            yield Select([("Unit ending "+" ".join(x),x) for x in choices],
                         prompt="Or select the matching suffix",id="suffixChoice")
            yield Checkbox("I reviewed all ranges and kept the verified backup",id="confirm")
            yield btn("commit", "Erase and install" if self.operation=="clean" else "Confirm operation")
        elif p in ("working","output"):
            yield Static(self.result,markup=False,id="outcome")
            yield Log(id="log",auto_scroll=True)
            if p=="output" and self.fingerprint:
                yield btn("printkey","Save printable receipt fingerprint to Logs")
            with Horizontal():
                yield btn("copy","Copy")
                yield btn("save","Save log")
                if p=="working":
                    yield btn("cancel","Stop safely")
            if p=="output" and self.pending:
                yield btn("recovery","Recovery")
        elif p == "settings":
            yield Static("Enter a local path or browse. Save creates missing final folders.")
            for k in FOLDERS:
                yield Static(k)
                yield Input(value=self.draft[k],id=k)
                yield btn("browse"+k,"Browse "+k)
            yield Static("Color theme")
            yield Select([(x,x) for x in THEMES],value=self.draft["theme"],id="theme",allow_blank=False)
            for k,v in zip(OPTIONS,("Startup animation","Operation animation","Show guide","Automatic log saving")):
                yield Checkbox(v, self.draft[k], id=k)
            yield btn("apply","Save preferences")
            yield btn("portable","Export current preferences to Logs")
            yield btn("importprefs","Load preferences from Logs for review")
        elif p=="directory":
            yield Static("Select a folder under your home directory, or type any local path in Settings.")
            yield DirectoryTree(Path.home(),id="tree")
        elif p=="help":
            yield Static(HELP)
            yield btn("guide","Open first-run guide")
            yield btn("recovery","Recovery")
        elif p=="credits":
            yield Static("Phosphor • GPLv3\nhttps://github.com/melihkoray/phosphor\n"
                         "Christmas fork • https://github.com/CallexSC/phosphor\n"
                         f"PST {VERSION} • Python 3.14.6, Textual 8.2.0, PyInstaller 6.22.0.\n"
                         "Practice runs without serial support. See licenses/inventory.txt.\n"
                         "See manual/index.html and the licenses directory for notices and source.")
        if p not in ("risk","guide","menu","working","review"):
            yield btn("back","Back")

    async def on_mount(self):
        self.refresh_incident()
        self.started = time.monotonic()
        if self.animate:
            self.set_interval(.1, self.paint_frame)
        self.set_interval(.08, self.poll)
        self.focus_first()

    def frame(self, tick):
        if self.size.width<120 or self.size.height<36:
            return "PHOSPHOR   /   SERVICE TERMINAL\n\n120 x 36 for drawing   /   Any key to continue"
        return drawing(tick,self.cfg["theme"])

    async def paint_frame(self):
        if self.changing:
            return
        tick = int((time.monotonic()-self.started)*10)
        if self.page=="intro":
            if tick>=40:
                await self.go("risk",self.warning)
            else:
                self.query_one("#drawing",Static).update(self.frame(tick))
        elif self.cfg["motion"] and self.page in ("menu","identify","working"):
            phase = self.phase if self.page=="working" else ""
            for face in self.query("#face"):
                face.update(wavy(phase,tick))

    async def on_click(self,event):
        if self.page=="intro" and not self.changing:
            event.stop()
            await self.go("risk",self.warning)

    def refresh_incident(self):
        self.pending = (self.root/"State"/"active").exists()

    def focus_first(self):
        self.screen.focus_next()
        if self.page in ("output","working"):
            self.query_one(Log).write_lines(self.transcript)

    async def go(self, page, warning=""):
        self.changing = True
        self.page, self.warning = page, warning
        if page == "menu":
            self.refresh_incident()
        try:
            await self.recompose()
            self.focus_first()
        finally:
            self.changing = False

    def tell(self, text):
        status = self.query_one("#status", Static)
        status.update(text)
        if not self.busy:
            status.scroll_visible(animate=False)

    def record(self, line):
        self.transcript.append(datetime.now(timezone.utc).isoformat(timespec="seconds")+"  "+line)
        if self.page == "working":
            self.query_one(Log).write_line(self.transcript[-1])

    async def on_key(self, event: Key):
        key = event.key
        if self.page=="intro" and not self.changing:
            event.stop()
            event.prevent_default()
            await self.go("risk",self.warning)
        elif self.page == "menu" and key in (*"12345678","r"):
            event.stop()
            await self.choose("recovery" if key=="r" else PAGES[int(key)-1])
        elif key in ("up","down") and isinstance(self.focused, (Button,Checkbox)):
            event.stop()
            event.prevent_default()
            (self.screen.focus_next if key=="down" else self.screen.focus_previous)()

    async def action_help(self):
        if not self.first and not self.busy and self.page not in ("review","risk","guide"):
            await self.go("help")

    async def action_back(self):
        if self.page=="intro":
            await self.go("risk",self.warning)
        elif self.page in ("review","working"):
            await self.cancel_work()
        elif self.page == "directory":
            await self.go("settings")
        elif self.page not in ("menu","guide","risk") and not self.busy:
            await self.go("menu")

    async def action_quit(self):
        if self.busy or self.page=="review":
            await self.cancel_work()
        else:
            self.exit()

    async def on_resize(self):
        if self.page=="review" and self.is_mounted:
            await self.cancel_work()

    @on(DirectoryTree.DirectorySelected)
    async def picked(self, event):
        self.draft[self.selecting] = str(event.path)
        await self.go("settings")

    @on(Button.Pressed)
    async def pressed(self, event):
        await self.choose(event.button.id)

    def preferences(self):
        for k in FOLDERS:
            self.draft[k] = self.query_one("#"+k, Input).value
        self.draft["theme"] = self.query_one("#theme", Select).value
        for k in OPTIONS:
            self.draft[k] = self.query_one("#"+k, Checkbox).value

    def request(self, **data):
        if not self.worker or not self.worker.is_alive():
            ctx = mp.get_context("spawn")
            self.pipe, child = ctx.Pipe()
            self.stop_signal = ctx.Event()
            self.worker = ctx.Process(target=run,args=(child,self.stop_signal,self.root))
            self.worker.start()
            child.close()
        if data["kind"] in ("start","scan"):
            self.stop_signal.clear()
        send(self.pipe, **data)
        self.busy = True

    async def cancel_work(self):
        if self.worker and self.worker.is_alive():
            self.stop_signal.set()
            if self.page=="review":
                self.request(kind="cancel")
                await self.go("working")
            self.tell("Stop requested • keep power until a safe boundary.")

    async def choose(self, name):
        if self.changing:
            return
        if self.busy and name not in ("cancel","copy","save"):
            return
        try:
            if name=="exit":
                await self.action_quit()
            elif name=="enter":
                if not self.query_one("#accept",Checkbox).value:
                    return self.tell("Read and acknowledge the notice first.")
                self.first = False
                await self.go("guide" if self.cfg["guide"] else "menu")
            elif name=="understand":
                self.cfg["guide"] = not self.query_one("#hide",Checkbox).value
                save(self.root,self.cfg)
                await self.go("menu")
            elif name=="back":
                await self.action_back()
            elif name.startswith("browse"):
                self.preferences()
                self.selecting = name[6:]
                await self.go("directory")
            elif name in ("portable","importprefs"):
                from .settings import portable
                if name=="portable":
                    portable(self.root,self.cfg,True)
                    self.tell("Saved preferences.json in Logs.")
                else:
                    self.draft = portable(self.root,self.cfg,False)
                    await self.go("settings","Review folders and save to apply.")
            elif name=="apply":
                self.preferences()
                if self.pending and self.draft["Backups"] != self.cfg["Backups"]:
                    return self.tell("Keep the original backup folder during recovery.")
                validate(self.draft,self.root,True)
                save(self.root,self.draft)
                self.cfg = self.draft.copy()
                self.theme = theme(self.cfg["theme"]).name
                await self.go("menu","Settings saved")
            elif name=="cancel":
                await self.cancel_work()
            elif name=="printkey":
                self.tell("Saved "+export(self.cfg["Logs"],"PST receipt key SHA-256\n"+
                                          self.fingerprint+"\nKeep this separately from backups.\n"))
            elif name in ("copy","save"):
                text = "\n".join(self.transcript)
                if name=="copy":
                    self.copy_to_clipboard(text)
                    self.tell("Copy requested • use Save if your terminal blocks clipboard access.")
                else:
                    self.tell("Saved "+export(self.cfg["Logs"],text))
            elif name=="scan":
                self.step %= 3
                self.request(kind="scan",step=self.step)
                self.tell("Scanning…")
            elif name=="start":
                await self.start_operation()
            elif name=="commit":
                r = self.review
                suffix = self.query_one("#suffix",Input).value
                pick = self.query_one("#suffixChoice",Select)
                if not pick.is_blank():
                    if suffix and suffix!=pick.value:
                        return self.tell("Suffix choices disagree.")
                    suffix = pick.value
                loss = any(w.value for w in self.query("#loss"))
                if not self.fits() or suffix!=r["suffix"] or not self.query_one("#confirm",Checkbox).value:
                    return self.tell("Check the suffix, review box and terminal size (80×24 minimum).")
                if r["action"] in ("full-reset","recover","restore","finish","resume") and not loss:
                    return self.tell("Explicit data-loss acknowledgment required.")
                self.request(kind="consent",token=r["token"],action=r["action"],suffix=suffix,
                             confirmed=True,loss=loss)
                await self.go("working")
            elif name in ("full","help","guide","settings","credits","output","recovery"):
                if name=="settings":
                    self.draft = self.cfg.copy()
                await self.go(name)
            else:
                self.operation = "full" if name=="keep" else name
                if self.pending and self.operation not in ("recover","finish","resume"):
                    return await self.go("recovery","Pending incident • maintain power.")
                self.step = 0
                self.fingerprint = ""
                self.transcript, self.rows = [], []
                self.result = ""
                await self.go("identify")
        except Exception:
            self.tell("Could not complete the request. Check paths, permissions and available space.")

    def fits(self):
        return self.size.width>=80 and self.size.height>=24

    async def start_operation(self):
        manual = self.query_one("#manual",Input).value.strip().upper()
        if manual:
            if not re.fullmatch("COM[1-9][0-9]{0,4}",manual):
                return self.tell("Enter a Windows port such as COM8.")
            self.connection = manual
        if not self.fits():
            return self.tell("Enlarge the terminal to at least 80×24.")
        if not self.query_one("#board",Checkbox).value or (not manual and self.step != 3):
            return self.tell("Complete discovery or enter a COM name, then confirm the board.")
        args = dict(kind="start",cfg=self.cfg,action=self.operation,connect=True,board=True,
                    manual=manual,slot="app0",healthy=True)
        for field,key in (("prior","trusted"),("expected","expected")):
            for entry in self.query("#"+field):
                value = entry.value.strip().lower()
                if value:
                    if not re.fullmatch("[0-9a-f]{64}",value):
                        return self.tell("Use exactly 64 hexadecimal digits.")
                    if field=="prior" and not self.query_one("#independent",Checkbox).value:
                        return self.tell("Confirm independent verification first.")
                    args[key] = value
        if DEMO:
            args["interrupt"] = self.query_one("#interrupt",Checkbox).value
        else:
            if self.operation in ("full","partial") and not self.query_one("#healthy",Checkbox).value:
                return self.tell("Check settings after a normal restart before choosing Keep.")
            args.update(slot=None,
                        healthy=self.query_one("#healthy",Checkbox).value)
        if self.operation=="restore":
            sel = next(iter(self.query("#archive")),None)
            if not sel or sel.is_blank():
                return self.tell("Select a backup first.")
            args["backup"] = sel.value
        if self.operation=="partial":
            value = self.query_one("#roles",Select).value
            if value!="guided":
                args["roles"] = ["application" if value=="app" else "assets"]
        self.record(ACTIONS[self.operation]+" • "+("simulation" if DEMO else "worker"))
        self.record(f"PST {VERSION} • direct API • {self.operation} on {self.connection} • "
                    "private payloads and native streams omitted")
        self.phase = ""
        self.request(**args)
        await self.go("working")

    async def poll(self):
        if self.changing or not self.worker or (not self.busy and self.page!="review"):
            return
        for _ in range(32):
            try:
                if not self.pipe.poll():
                    if self.worker.is_alive():
                        return
                    raise EOFError
                msg = decode(self.pipe.recv_bytes(131072))
            except (OSError, EOFError):
                self.worker = None
                msg = dict(kind="error",message="Worker stopped. Maintain power and inspect recovery.")
            k = msg["kind"]
            if k=="event":
                self.phase = msg["phase"]
                if self.phase=="identity-verified":
                    self.record("ESP32-S3 rev 0.2 • 16 MiB • open download • Secure Boot off • "
                                "flash encryption off • development profile")
                if not self.animate or not self.cfg["motion"]:
                    for face in self.query("#face"):
                        face.update(wavy(self.phase,0))
                fields = " ".join(f"{key}={msg[key]}" for key in ("api","offset","size","backend") if key in msg)
                progress = f"  {msg['done']}/{msg['total']} bytes" if msg["total"] else ""
                self.record(msg["phase"]+progress+" "+fields)
                self.tell(msg["phase"]+progress)
            elif k=="diagnostic":
                self.record(msg["message"])
            elif k=="ranges":
                self.rows.extend(msg["rows"])
            elif k=="fingerprint":
                self.fingerprint = msg["value"]
                self.tell("Receipt public key fingerprint • keep separately\n"+msg["value"])
                self.record("Receipt public key SHA-256 "+msg["value"])
            else:
                self.busy = False
                if k=="ports":
                    self.connection = msg["selected"] or ""
                    self.step += 1
                    text = "USB candidates  "+(", ".join(msg["names"]) or "none")
                    if msg["selected"]:
                        text += "   Selected "+msg["selected"]+" • chip check pending"
                    self.record(text)
                    await self.go("identify", text)
                elif k=="review":
                    self.review = msg
                    if msg["package"]:
                        self.record("Manifest SHA-256 "+msg["package"])
                    for field in ("transaction","version","package","before","expected","backup","action"):
                        self.record(field+" "+str(msg[field]))
                    for role,start,end in self.rows:
                        self.record(f"{role} 0x{start:08X}..0x{end:08X} exclusive")
                    await self.go("review")
                    if not self.fits():
                        await self.cancel_work()
                else:
                    self.refresh_incident()
                    self.phase = ("error" if k=="error" else "success"
                                  if msg["message"].startswith(("verified-boot","Backup verified","already-matching"))
                                  else "")
                    self.record("API result • "+("failed" if k=="error" else "completed"))
                    self.result = ("STOP • " if k=="error" else "")+msg["message"]
                    if k=="error" and not self.pending:
                        self.result += "\nCheck power, board, package and private folders. See F1 before retrying."
                    if self.pending:
                        self.result += "\nMaintain power. Do not boot or repeat the write. Open Recovery."
                    elif self.result=="already-matching":
                        self.result = "Already matches • no write required."
                    elif "verified-" in self.result:
                        self.result += "\nCheck boot, About, pictures and retained settings separately."
                    self.record(self.result)
                    await self.go("output")
                    if self.cfg["autosave"]:
                        try:
                            self.tell("Saved "+export(self.cfg["Logs"],"\n".join(self.transcript)))
                        except Exception:
                            self.tell("Log export failed. Output retained. Choose another location.")
                return

    def on_unmount(self):
        if self.worker and self.worker.is_alive():
            self.stop_signal.set()
            try:
                send(self.pipe,"quit")
            except OSError:
                pass
            self.pipe.close()
