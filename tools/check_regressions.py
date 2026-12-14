"""Source contracts and bounded host models. Run from the repository root."""
from pathlib import Path
import re
import unittest

core = Path("firmware/src/core")
gadget = Path("firmware/src/boards/touch349/gadget")


def source(path):
    return path.read_text(encoding="utf-8")


class Contracts(unittest.TestCase):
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
