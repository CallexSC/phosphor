#include <Arduino.h>
#include <esp_core_dump.h>
#include <esp_private/system_internal.h>
#include <esp_rom_sys.h>

// 3.3.12 wraps esp_panic_handler. Never return to register printing.
// Keep this path independent of tasks, logging, heap and the filesystem.
static void IRAM_ATTR privatePanic(arduino_panic_info_t *, void *)
{
  esp_reset_reason_set_hint(ESP_RST_PANIC);
  esp_rom_software_reset_system();
  for (;;) {}
}

// The IDF startup object calls this before Arduino opens NVS. Supply both
// entry points in the sketch so the archive's flash and ELF writers are
// never linked, even for a panic before callback registration. Check the
// final link map on every build. No changes to the SDK or partition table.
extern "C" void esp_core_dump_init(void)
{
  set_arduino_panic_handler(privatePanic, nullptr);
}

extern "C" void IRAM_ATTR esp_core_dump_write(panic_info_t *)
{
  privatePanic(nullptr, nullptr);
}
