"""Check the pinned Arduino linker map without reading any flash or RAM."""
import re
from pathlib import Path

link_map = Path("build/firmware.ino.map").read_text(encoding="utf-8", errors="replace")
for symbol in ("esp_core_dump_init", "esp_core_dump_write"):
    if not re.search(rf"^{symbol}[ \t]+.*CrashPrivacy\.cpp\.o\s*$", link_map, re.M):
        raise SystemExit(f"Privacy gate failed for {symbol}")
for component in ("core_dump_flash", "core_dump_common", "core_dump_elf", "core_dump_uart"):
    if f"libespcoredump.a({component}." in link_map:
        raise SystemExit(f"Unexpected dump implementation: {component}")
for symbol in ("__wrap_esp_panic_handler", "set_arduino_panic_handler",
               "esp_system_include_coredump_init"):
    if not re.search(rf"^{symbol}[ \t]+", link_map, re.M):
        raise SystemExit(f"Missing panic integration: {symbol}")
print("Project owns dump entry points. SDK flash, UART and ELF writers absent.")
