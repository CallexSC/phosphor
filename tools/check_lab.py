"""Check the firmware POSIX rule against UTC instants using host python-dateutil."""
from datetime import datetime, timezone
from pathlib import Path
import re
from dateutil.tz import tzstr

gadget = Path(__file__).resolve().parents[1] / "firmware/src/boards/touch349/gadget"
settings = (gadget / "Settings.cpp").read_text(encoding="utf8")
zone = tzstr(re.search(r'Net_SetTimezone\("(CET[^"]+)"', settings)[1])
for month, day, hour, local in [(1, 1, 12, 13), (7, 1, 12, 14),
                                (3, 29, 0, 1), (3, 29, 1, 3),
                                (10, 25, 0, 2), (10, 25, 1, 2)]:
    utc = datetime(2026, month, day, hour, tzinfo=timezone.utc)
    assert utc.astimezone(zone).hour == local
sources = re.findall(r"^  (\w+) = (\d+),", (gadget / "Radio.h").read_text(), re.M)
calls = [src for p in gadget.glob("*.cpp") for src in
         re.findall(r"Radio_Beep\(ToneSource::(\w+)", p.read_text(encoding="utf8"))]
assert len(set(i for _, i in sources)) == len(calls) == 31
assert sorted(name for name, _ in sources) == sorted(calls)
print("Berlin winter, summer, transitions and notification source IDs passed.")
