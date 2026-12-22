"""Identification build only. A maintainer pins the expected chip before distribution."""
from .policy import require, SIZE, slot, table, ERASED, SECTOR
from .transport import connect, ports, candidate


class Expected:
    def __init__(self, chip):
        self.chip = chip

    def check(self, evidence):
        require(evidence.chip==self.chip and evidence.revision==2 and
                evidence.capacity==SIZE and evidence.development,"unexpected unit")


def observe(loader, expected):
    before = loader.inspect()
    expected.check(before)
    data = loader.read_range(0x8000,SECTOR)
    require(data==table().ljust(SECTOR,ERASED),"unexpected partition map")
    selected = slot(loader.read_range(0xe000,8192))
    require(loader.inspect()==before,"connection changed")
    return before.epoch, selected


def main(chip):
    print("PST / Windows USB-C identification only. No installation or backup.")
    print("Use on a normally booting Wavy only. Close serial tools. Keep battery power.")
    if input("Type READ to permit a temporary RAM loader and read public controls, table and selector: ")!="READ":
        return
    snapshots = []
    for step in ("Connect using USB-C. Hold BOOT through RESET and release BOOT.",
                 "Unplug USB-C.", "Reconnect and repeat BOOT through RESET."):
        input(step+" Wait for Windows, then press Enter. ")
        snapshots.append(ports())
    port = candidate(*snapshots)
    expected = Expected(chip)
    with connect(port,expected,consent=True) as loader:
        epoch,selected = observe(loader,expected)
    print("Expected board matched. Security epoch:",epoch)
    print("Selected slot:",selected,"(confirm actual successful startup separately).")
    print("Keep this report private. Share only with the maintainer. Press RESET to return to normal.")
