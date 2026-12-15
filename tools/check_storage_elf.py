"""Verify the native Windows build's storage mode and linked panic paths."""
from pathlib import Path
import subprocess
import re
import sys

build = Path("build")
sdk = Path.home() / "AppData/Local/Arduino15/packages/esp32/tools"
tool = sdk / "esp-x32/2601/bin/xtensa-esp32s3-elf-nm.exe"
elf = build / "firmware.ino.elf"


def symbols(path):
    out = subprocess.check_output([tool, "--defined-only", path], text=True)
    return {line.split()[-1] for line in out.splitlines() if len(line.split()) >= 3}


names = symbols(elf)
required = {"esp_core_dump_init", "esp_core_dump_write", "nvs_flash_init",
            "__wrap_esp_panic_handler", "set_arduino_panic_handler"}
secure = {"nvs_flash_secure_init_partition", "esp_hmac_calculate",
          "esp_efuse_get_key_dis_read", "esp_efuse_get_key_dis_write",
          "esp_efuse_get_keypurpose_dis_write", "esp_aes_crypt_xts"}
flags = (build / "build.options.json").read_text(encoding="utf-8")
protected = "PHOSPHOR_REQUIRE_PROTECTED_NVS" in flags
if protected:
    required |= secure
elif "nvs_flash_secure_init_partition" in names:
    sys.exit("Unexpected secure initialization in development build")
if missing := required - names:
    sys.exit("Missing linked symbols " + str(sorted(missing)))
for name in names:
    if re.match(r"(esp_efuse_(write_key|burn)|nvs_flash_generate_keys|generate_keys_hmac|"
                r"nvs_sec_provider_register_hmac|esp_core_dump_(flash|uart|to_flash|to_uart))", name):
        sys.exit("Unexpected linked symbol " + name)
for path in (sdk / "esp32s3-libs/3.3.12/bin").glob("bootloader*.elf"):
    if any("core_dump" in name for name in symbols(path)):
        sys.exit("Check bootloader dump paths")
print("ELF storage checks passed", "protected" if protected else "development")
