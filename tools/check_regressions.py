"""Source contracts and bounded host models. Run from the repository root."""
from pathlib import Path
import re
import unittest

core = Path("firmware/src/core")
gadget = Path("firmware/src/boards/touch349/gadget")


def source(path):
    return path.read_text(encoding="utf-8")


class Contracts(unittest.TestCase):
    def test_display_access_ownership(self):
        board = source(gadget.parent / "Touch349Board.cpp")
        controls = board.split("void Touch349Board::accessAction")[1].split("// Off:")[0]
        for forbidden in ("Radio_Stop", "player::", "Motion_", "state.mode =", "Net_Reset"):
            self.assertNotIn(forbidden, controls)
        render = source(gadget.parent / "Touch349Ui.cpp").split("void Touch349Board::render")[1]
        self.assertLess(render.index("if (!display_on_) return;"), render.index("Gadget_Render"))
        self.assertIn('getUInt("lockUI",0)', source(gadget / "SettingsUi.cpp"))

    def test_boot_cannot_reset_wifi(self):
        self.assertNotIn("Net_ResetWifi", source(Path("firmware/firmware.ino")))
        self.assertNotIn("Net_ResetWifi", source(gadget.parent / "Touch349Board.cpp"))

    def test_agenda(self):
        screen = source(gadget / "Agenda.cpp")
        controls = re.findall(r"(?:prev|next|edit)\{(\d+), (\d+)\}", screen)
        self.assertEqual(len(controls), 3)
        right = 0
        for left, width in controls:
            self.assertGreaterEqual(int(left), right)
            right = int(left) + int(width)
        self.assertLessEqual(right, 640)
        self.assertIn("ty >= 112 && ty < 158", screen)
        self.assertIn("selection+1 < book.count", screen)
        self.assertIn("Clock_Usable()", screen)
        self.assertIn("CLOCK UNVERIFIED", screen)
        self.assertIn("CHECK LOCAL TIMES", screen)
        self.assertIn("!ready || store.needsConsent", screen)
        self.assertLess(screen.index("session->store.needsConsent"), screen.index("return upcoming(today)"))
        self.assertIn("Gesture::LongPress && edit.hit(x,y)", screen)
        apps = source(gadget / "Apps.cpp")
        self.assertIn("state.mode == Mode::Agenda || cur == &APP_AGENDA", apps)
        self.assertNotIn("&APP_AGENDA", apps.split("static const App *cur")[0])
        self.assertIn("Gesture::SwipeUp && selection+1", screen)
        self.assertIn("Gesture::SwipeDown && selection", screen)
        self.assertIn('if (Apps_Private() && (name == "touch" || name == "app"))',
                      source(gadget / "Gadget.cpp"))
        board = source(gadget.parent / "Touch349Board.cpp")
        self.assertIn("shown_private_ || Apps_Private()", board)
        self.assertIn("if (Apps_Private()) Apps_Close();", board)

    def test_bounds_and_selection(self):
        diag = source(core / "Diagnostics.cpp")
        self.assertIn("capacity = 48;", diag)
        self.assertIn("sizeof(Buffer) <= 8192", diag)
        station = source(core / "Station.h")
        self.assertIn("PROFILE_LIMIT = 16;", station)
        self.assertIn("SCAN_LIMIT = 24;", station)
        self.assertIn("Page = 64, Limit = 10000", source(gadget / "MusicIndex.h"))
        self.assertIn("++w.examined > 50000", source(gadget / "MediaCard.cpp"))
        self.assertIn('!strcmp(Apps_Key(), "md349")', source(gadget / "Gadget.cpp"))
        player = source(gadget / "LocalPlayer.cpp")
        self.assertIn("(current.index + count + (action == Action::Next ? 1 : -1)) % count", player)
        for count in range(1, 129):
            for i in range(count):
                self.assertEqual((i + count - 1) % count, i - 1 if i else count - 1)
                self.assertEqual((i + count + 1) % count, i + 1 if i < count - 1 else 0)
        retry = player.split("action == Action::Retry) {")[1].split("return;")[0]
        self.assertIn("halt(audio);", retry)
        self.assertIn("media::open(action == Action::Retry);", retry)
        self.assertNotIn("start(audio)", retry)

    def test_geometry(self):
        ui = source(gadget / "Md349.cpp")
        match = re.search(r"return \{(\d+) \+ (\d+)\*i, (\d+), (\d+), (\d+)\}", ui)
        left, step, top, width, height = map(int, match.groups())
        self.assertGreaterEqual(step, width)
        self.assertLessEqual(left + 5*step + width, 640)
        self.assertLessEqual(top + height, 172)
        zones = [(10+156*(i%4), 65+52*(i//4), 150, 46) for i in range(8)]
        for group in (zones, [(226,108,190,52), (426,108,194,52)],
                      [(350,0,105,30), (463,0,66,30)]):
            for i, (x,y,w,h) in enumerate(group):
                self.assertTrue(0 <= x < x+w <= 640 and 0 <= y < y+h <= 172)
                for a,b,c,d in group[:i]:
                    self.assertTrue(x+w<=a or a+c<=x or y+h<=b or b+d<=y)
        self.assertIn("if (v.card == State::NoCard) player::request(Action::Retry);", ui)
        self.assertIn("touchKeys::at(layout, x, y)", source(gadget / "WifiUi.cpp"))
        self.assertIn("touchKeys::at(e.layer,x,y)", source(gadget / "Agenda.cpp"))
        keyboard = source(gadget / "TouchKeys.h")
        self.assertIn("keys[layout][(y - 32) / 34 * 11 + (x - 1) / 58]", keyboard)
        self.assertEqual({(y-32)//34*11 + (x-1)//58 for x in range(1, 639)
                          for y in range(32, 134)}, set(range(33)))

    def test_storage_errors(self):
        store = source(core / "ProfileStore.cpp")
        self.assertIn("if (result == ESP_ERR_NVS_NOT_FOUND) return true;", store)
        self.assertIn("if (result != ESP_OK || size != sizeof(r)", store)
        self.assertIn("if (erasing || unsigned(slot)", store)
        self.assertLess(store.index('writeFlag("erasing", true)'), store.index('eraseKey("erasing")'))
        self.assertLess(store.index("save(0, source"), store.index('if (old) ok = eraseKey("station")'))
        self.assertIn("!strcmp(entry.password, source.password)", store)
        self.assertNotIn("esp_efuse_write", store)

    def test_display_ring(self):
        ui = source(gadget / "Gadget.cpp")
        pages = re.findall(r'\{ Mode::(\w+), "', ui.split("static constexpr int PAGE_COUNT")[0])
        self.assertEqual(pages, "Clock Radio Md349 Agenda Weather Timer Study Hourglass Aquarium Snow Fire Sea Wave Lava Tools Play Settings".split())
        self.assertIn("!physical && Apps_Page(PAGES[idx].mode)", ui)
        self.assertIn("if (Apps_Page(state.mode)) return false;", source(gadget / "Apps.cpp"))
        self.assertNotIn("Radio_Stop(", source(gadget / "Apps.cpp"))
        self.assertNotIn("Action::Close", source(gadget / "Md349.cpp"))
        self.assertIn("!Radio_Busy()) Radio_Beep(ToneSource::Horn", source(gadget / "Wave.cpp"))
        for scene in ("Wave", "Lava", "Fishtank", "Fireplace", "Snowglobe", "Seaside"):
            self.assertNotIn("Radio_Stop(", source(gadget / (scene + ".cpp")))
        self.assertIn("(Mode)i == Mode::Agenda || (Mode)i == Mode::Md349", source(core / "net.cpp"))
        self.assertIn("alarm_h = (alarm_h + 1) % 24", ui)
        self.assertIn("now.hour == alarm_h && now.minute == alarm_m", ui)

    def test_radio_stop(self):
        radio = source(gadget / "Radio.cpp")
        commands = radio.split("if (cmd_pending) {")[1].split("bool streaming")[0]
        self.assertEqual(commands.count("stopSong()"), 1)
        self.assertIn("if (ownsStream(rstate)) audio->stopSong();", commands)
        self.assertLess(commands.index("player::yieldToRadio"), commands.index("connect(selected)"))
        predicate = radio.split("bool ownsStream(")[1].split("}")[0]
        self.assertIn("return state == RadioState::Connecting || state == RadioState::Playing;", predicate)
        self.assertIn("bool streaming = ownsStream(rstate);", radio)
        player = source(gadget / "LocalPlayer.cpp")
        self.assertLess(player.index("!media::healthy()"), player.index("if (current.mode != Mode::Playing)"))
        self.assertIn("complete ? Mode::Ended : Mode::Invalid", player)
        self.assertIn("halt(audio);\n  media::release();", player)

    def test_background_scan(self):
        station = source(core / "Station.cpp")
        start = station.split("static bool startScan")[1].split("bool Station_Scan()")[0]
        self.assertIn("if (!automatic) publish(NetResult::Scanning);", start)
        self.assertIn("job = automatic ? Job::AutoScan : Job::Scan;", start)
        scan = station.split("int Station_ScanResult()")[1].split("void Station_Tick")[0]
        self.assertIn("if (!automatic) statusNow.found = 0;", scan)
        self.assertLess(scan.index("visible = true"), scan.index("if (automatic) continue;"))
        self.assertLess(scan.index("if (automatic) continue;"), scan.index("Nearby &row"))
        self.assertIn("publish(automatic ? statusNow.result", scan)
        self.assertIn("job == Job::Select ? NetResult::Connected : statusNow.result", station)

    def test_commit_order(self):
        result = source(core / "Station.cpp").split("int Station_Result()")[1].split("static bool startScan")[0]
        steps = ["joined(candidate.ssid)", "if (profiles::save(", "slots[target] = proposed",
                 "linked(target, NetResult::Saved)", "return 1;", "error = NetResult::Storage",
                 "restore();", "publish(error)"]
        offsets = [result.index(step) for step in steps]
        self.assertEqual(offsets, sorted(offsets))


if __name__ == "__main__":
    unittest.main()
