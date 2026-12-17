"""Check the firmware POSIX rule against UTC instants using host python-dateutil."""
from datetime import datetime, timezone
from pathlib import Path
import re
from dateutil.tz import tzstr

gadget = Path(__file__).resolve().parents[1] / "firmware/src/boards/touch349/gadget"
settings = (gadget / "Cities.h").read_text(encoding="utf8")
zone = tzstr(re.search(r'"Berlin", [^}]*?"(CET[^"]+)"', settings)[1])
for month, day, hour, local in [(1, 1, 12, 13), (7, 1, 12, 14),
                                (3, 29, 0, 1), (3, 29, 1, 3),
                                (10, 25, 0, 2), (10, 25, 1, 2)]:
    utc = datetime(2026, month, day, hour, tzinfo=timezone.utc)
    assert utc.astimezone(zone).hour == local
rules = dict(re.findall(r'\{ "([^"]+)", [^}]*?f, "([^"]+)"', settings))
for city, winter, summer in [
    ('Berlin',1,2), ('Brussels',1,2), ('Diest 3293',1,2), ('Limbach-Oberfrohna',1,2),
    ('Chemnitz',1,2), ('Neunkirchen SL',1,2), ('Houston',-6,-5), ('Greenville SC',-5,-4),
    ('Gothenburg',1,2), ('Bergen',1,2), ('Inari',2,3), ('Dublin',0,1),
    ('Santa Cruz CA',-8,-7), ('Sydney',11,10), ('Auckland',13,12), ('Mumbai',5.5,5.5)]:
    z = tzstr(rules[city])
    for month, hours in [(1,winter),(7,summer)]:
        utc = datetime(2026,month,1,23,tzinfo=timezone.utc)
        assert utc.astimezone(z).utcoffset().total_seconds() == hours*3600, city
assert rules['Berlin'] == rules['Brussels']
assert 'Net_SetTimezone' not in (gadget/'Settings.cpp').read_text(encoding='utf8')
assert 'setUtcOffset' not in (gadget/'Weather.cpp').read_text(encoding='utf8')
sources = re.findall(r"^  (\w+) = (\d+),", (gadget / "Radio.h").read_text(), re.M)
calls = [src for p in gadget.glob("*.cpp") for src in
         re.findall(r"Radio_Beep\(ToneSource::(\w+)", p.read_text(encoding="utf8"))]
assert len(set(i for _, i in sources)) == len(calls) == 31
assert sorted(name for name, _ in sources) == sorted(calls)
print("Berlin winter, summer, transitions and notification source IDs passed.")
