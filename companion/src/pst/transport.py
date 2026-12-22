"""Serial adapter for the dedicated single-operation worker. Never auto-discover on import."""
import contextlib
import os
import re
from dataclasses import dataclass
from uuid import uuid4

from .package import canonical
from .policy import Blocked, Evidence, SECTOR, SIZE, require, sha


@dataclass(frozen=True)
class Port:
    device: str
    vid: int
    pid: int
    serial: str | None
    location: str | None
    interface: str | None


def ports():
    from serial.tools.list_ports import comports
    return tuple(Port(p.device, p.vid, p.pid, p.serial_number, p.location, p.interface)
                 for p in comports() if p.vid is not None and p.pid is not None)


def candidate(connected, absent, returned):
    """Use settled snapshots. Reject composite ambiguity instead of opening extra ports."""
    a, b, c = map(set, (connected, absent, returned))
    require(b < a and b < c and len(a - b) == len(c - b) == 1, "ambiguous port change")
    first, last = (a - b).pop(), (c - b).pop()
    require(first.vid == last.vid and first.pid == last.pid
            and first.interface == last.interface
            and (first.serial or first.location)
            and first.serial == last.serial and first.location == last.location,
            "USB evidence changed")
    return last


@contextlib.contextmanager
def _quiet():
    # esptool writes process-global console streams. Only use in the private worker.
    with open(os.devnull, "w") as sink, contextlib.redirect_stdout(sink), \
            contextlib.redirect_stderr(sink):
        try:
            yield
        except Blocked:
            raise
        except Exception as error:
            reason = "port busy, disconnected or unavailable" if isinstance(error,OSError) else "check ROM mode and cable"
            raise Blocked("loader operation failed • "+reason) from None


def _check_rom(info):
    require(info.get("chip_id") == 9 and info.get("flags") == 0
            and info.get("flash_crypt_cnt") == 0 and tuple(info.get("key_purposes", ())) == (0,) * 7,
            "restricted or unknown ROM security")


def _identity(loader, session):
    # ESP32-S3 BLOCK0 public control words only. Never read a key block.
    words = [loader.read_reg(0x6000702c + 4 * i) for i in range(5)]
    locks, access, crypto, keys, download = words
    # WR_DIS[8:13] purpose and [23:28] key locks. Other locks still
    # require qualification before they can be accepted as factory defaults.
    require(not locks & 0x1f803f00, "locked key or purpose")
    require(not locks, "unqualified control locks")
    require(not (access & 0x102c7f or crypto & 0xfffc0000
                 or keys & 0x00bfffff or download & 0xbfffc031),
            "unsupported security controls")
    mac = bytes(loader.read_mac())
    require(len(mac) == 6 and mac not in (bytes(6), b"\xff" * 6), "unavailable chip ID")
    flash = loader.flash_id(cache=False)
    require(flash >> 16 == 24 and (flash & 255) not in (0, 255), "wrong flash")
    return Evidence(sha(b"pst-s3-v1:" + mac), sha(canonical(["open-v1", words, flash])),
                    session, SIZE, loader.get_chip_revision(), True)


class _Loader:
    version = "esptool-5.7.0"

    def __init__(self, esp, session):
        self._esp, self._session = esp, session
        self._baud = 115200

    def inspect(self):
        with _quiet():
            return _identity(self._esp, self._session)

    def _speed(self, rate):
        if rate != self._baud:
            self._esp.change_baud(rate)
            self._baud = rate

    def read(self, progress):
        with _quiet():
            self._speed(921600)
            return self._esp.read_flash(0, SIZE, lambda n, total, offset: progress(n))

    def read_range(self, start, length):
        with _quiet():
            return self._esp.read_flash(start, length, lambda *_: None)

    def write(self, start, payload):
        import esptool
        require(start >= 0 and start % SECTOR == len(payload) % SECTOR == 0
                and 0 < len(payload) <= 0x40000 and start + len(payload) <= 0xff0000,
                "unsafe transport range")
        with _quiet():
            self._speed(460800)
            self._esp.WRITE_FLASH_ATTEMPTS = 1
            # The pinned loader also has a module-level packet retry loop.
            # Only the single-owner worker may use this adapter.
            from esptool import loader
            previous = loader.WRITE_BLOCK_ATTEMPTS
            try:
                loader.WRITE_BLOCK_ATTEMPTS = 1
                esptool.write_flash(self._esp, [(start, payload)], flash_mode="keep",
                                    flash_freq="keep", flash_size="keep",
                                    erase_all=False, no_progress=True)
            finally:
                loader.WRITE_BLOCK_ATTEMPTS = previous

    def reboot(self):
        with _quiet():
            self._esp.hard_reset()


@contextlib.contextmanager
def connect(port, inventory, *, consent=False):
    """Requires explicit operator consent and an already selected ROM download port."""
    import esptool
    from esptool.targets.esp32s3 import ESP32S3ROM

    require(consent is True and esptool.__version__ == "5.7.0"
            and re.fullmatch(r"COM[1-9][0-9]*", port.device) and port in ports(),
            "select a current local port")
    session = uuid4().hex
    rom = None
    try:
        with _quiet():
            rom = ESP32S3ROM(port.device)
            rom.connect(mode="no-reset", attempts=1, detecting=True, warnings=False)
            require(not rom.sync_stub_detected, "loader still running - re-enter ROM with BOOT held through RESET")
            _check_rom(rom.get_security_info(cache=False))
            esptool.attach_flash(rom)
            evidence = _identity(rom, session)
            from .inventory import RuntimeCatalog
            if isinstance(inventory, RuntimeCatalog):
                require(rom.get_psram_cap() == 1, "expected embedded 8 MiB PSRAM")
            inventory.check(evidence)
            rom._post_connect()
            stub = rom.run_stub()
            esptool.attach_flash(stub)
            loader = _Loader(stub, session)
            require(loader.inspect() == evidence, "loader evidence changed")
        yield loader
    finally:
        if rom is not None:
            rom._port.close()
