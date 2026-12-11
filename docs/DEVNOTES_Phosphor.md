# Phosphor — Development Notes

**Last updated:** 2026-12-11
**Status:** Baseline and Windows regression build passed; initial offline-startup refactor implemented, pending custom firmware compilation and hardware validation.

## 1. Scope and upstream baseline

Custom firmware for the Waveshare ESP32-S3-Touch-LCD-3.49 V2 (Case A), with 16 MiB flash, 8 MiB PSRAM and a 640 × 172 touchscreen. Three devices will share one firmware build, with individual runtime configuration. Hardware is expected December 14–15; Christmas Eve is the delivery deadline. The device requiring shipment to Belgium takes priority.

- Upstream: https://github.com/melihkoray/phosphor
- License: GPL-3.0; retain attribution and comply with source-distribution obligations.
- Uploaded baseline: `main`, commit `4524626a31975dd51b442edacfd0264057f1cf63`, version v2.0.3 (as identified in the initial audit).
- Personal GitHub fork setup: completed by developer; current remote URLs and active branch not independently checked. Use `origin` for the fork and `upstream` for the original project.
- Keep upstream `build.sh` intact. Develop on a separate branch, preferably `christmas-2026`, and make small, reversible commits.

## 2. Windows development environment

| Tool | Version | Status |
|---|---|---|
| Windows PowerShell | 5.1.26100.9711 | Available |
| Git | 2.55.0.windows.3 | Available |
| Python | 3.14.6 | Available |
| Arduino CLI | 1.6.0 | Installed |
| Arduino ESP32 core | 3.3.12 | Installed |
| esptool | 5.7.0 | Installed; module invocation verified |
| Native PowerShell build | 5.1 compatible | Baseline passed; diagnostics revision pending validation |
| Baseline firmware build | v2.0.3-1-g4ae21a8 | Passed on Windows |

Versions above are reported by the developer. Use `python -m esptool` rather than depending on the Python Scripts directory being in PATH. Pip script-location warnings are harmless for module invocations when installation succeeds; other warnings require inspection.

### Build contract

Source of truth: upstream `build.sh`, `firmware/partitions.csv` and GitHub Actions workflow. Port the build to Windows PowerShell 5.1, preserving these settings:

```text
FQBN=esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc
DEFINES=-DBOARD_TOUCH349 -DAUDIO_NO_FLAC -DAUDIO_NO_OPUS -DAUDIO_NO_VORBIS
APP_MAX=4718592
ASSETS_OFFSET=0x910000
```

Pinned Library Manager dependencies:

- U8g2 2.36.18
- WiFiManager 2.0.17
- SensorLib 0.3.1

Use the existing vendored ESP32-audioI2S and QRCode libraries in `libraries/`. Preserve the firmware version define derived from `PHOSPHOR_VERSION` or `git describe --tags --always`. The Windows port uses explicit Windows argument quoting and `System.Diagnostics.Process.ExitCode` to detect native-command failures; PowerShell 5.1 does not automatically throw for native nonzero exit codes.

Expected outputs: `build/firmware.ino.bin`, `build/phosphor-full.bin`, `build/assets.bin`. Prefer the core-generated merged image; preserve upstream merge offsets if a fallback is required. The asset pack is separate from the merged application image and must also be flashed at `0x910000`. USB/OTA paths exist in the script but remain untested until hardware arrives. Never commit secrets, Wi-Fi credentials or generated build artifacts.

### Native Windows build workflow

The original PowerShell port successfully compiled the untouched firmware on December 8, 2026. A second revision adds stage timestamps, elapsed durations, a compiler heartbeat after 15 seconds without output, live console output and a persistent latest compilation log (`build/compile.log`, overwritten per compilation). The active log is temporarily outside the build directory so Arduino CLI can clean its build path without deleting an open log. It is moved into `build/` after compilation, including on compiler failure. The log covers compiler stdout/stderr, not OTA credentials or deployment commands. Review verbose logs before sharing, since they may contain local paths or compiler definitions.

```powershell
.\build.ps1                                        # pinned dependency installation and compile
.\build.ps1 -SkipLibraryInstall                    # normal incremental development build
.\build.ps1 -SkipLibraryInstall -VerboseBuild      # detailed compiler output
.\build.ps1 -SkipLibraryInstall -Jobs 8            # explicit worker limit (example)
.\build.ps1 -SkipLibraryInstall -Clean             # forced clean build
```

`-Jobs 0` (default) delegates worker selection to Arduino CLI. The stable `build/` path and Arduino CLI's default cache are retained; actual incremental build speed and cache reuse still need measurement. No custom global cache configuration is introduced. Use `-Clean` only when intentionally testing a full rebuild or troubleshooting stale output. The diagnostics revision preserves the established compiler flags, dependencies, version format and partition checks. The uploaded build log and handoff confirm a successful regression build on Windows.

## 3. Architecture and integration plan

Existing application registration, lifecycle, rendering, gestures and theme support reside under `firmware/src/boards/touch349/gadget/` (`Apps.h`, `Apps.cpp`, `SettingsUi.cpp`, `RadioFace.cpp`). Reuse these extension points; do not introduce a second UI framework.

### A — On-device Wi-Fi configuration (essential)

- Existing `firmware/src/core/net.cpp` implements WiFiManager provisioning, saved credentials and reconnection. `Net_Begin()` (line 463 in baseline) calls `autoConnect()` and then waits in a portal loop at lines 494–495 onward. This is the principal startup obstacle.
- Offline startup implementation (2026-12-11): WiFiManager provisioning runs in a temporary FreeRTOS task while the normal UI loop starts immediately. See the implementation record below.
- Allow offline startup and recovery when the configured network is unavailable.
- Add asynchronous scanning, SSID selection, compact touchscreen password entry (case, digits, symbols, visibility toggle), connection status, persistent credentials and network changes. Hidden SSID entry if practical.
- Do not expose credentials in logs or status endpoints. Preserve existing working credentials where possible after failed connection attempts.
- Validate actual keyboard usability on the 640 × 172 display.

### B — Local MP3 player (high priority)

- `gadget/Radio.cpp` and `Radio.h` provide the existing audio engine, codec/I2S integration and visualization. Reuse the single audio instance and coordinate speaker ownership with `Apps.cpp`.
- `libraries/ESP32-audioI2S/src/Audio.h` already exposes `connecttoFS()` (line 137), `pauseResume()` (143), `getAudioFileDuration()` and `getAudioCurrentTime()` (159–160). No new decoder is anticipated.
- Implement microSD mounting after verifying V2 SDMMC pin assignments against manufacturer resources. Keep music files on the card.
- Extend the existing playback task to distinguish radio streams and local files; pause, EOF and missing media must not trigger radio-style reconnect behavior.
- Add bounded track browsing, play/pause, previous/next, volume, title/filename, duration and progress. Handle missing/removed cards and corrupt files safely.
- Reuse existing spectrum/VU rendering for a retro VFD-inspired interface after playback is stable. Existing hardware output is mono; do not present separate stereo measurements unless supported by the actual signal path.
- Optional: ID3 metadata, background playback, folders, shuffle/repeat. Confirm speaker quality, buffer headroom and concurrent UI/network operation on hardware.

### C — Appointment manager (medium priority)

- Reuse `gadget/Settings.cpp`, `SettingsPage.cpp`, existing HTTP service and RTC/NTP implementation.
- Proposed separate bounded persistent appointment store in existing LittleFS, with validated input and recoverable writes. Browser-based CRUD is preferred for the initial version; direct touchscreen entry is optional.
- Display upcoming entries sorted chronologically, including title, date and time; persist across restart and operate offline.
- Investigate fixed-offset timezone behavior and DST rules before relying on future appointment times. Review local HTTP access protections before exposing private records.
- Defer recurrence, external calendars and advanced reminders. Do not delay the shipping build for appointments.

## 4. Resource constraints

Verified from `firmware/partitions.csv`:

| Partition | Offset | Size |
|---|---|---|
| nvs | 0x9000 | 20 KiB |
| otadata | 0xE000 | 8 KiB |
| app0 | 0x10000 | 4.5 MiB |
| app1 | 0x490000 | 4.5 MiB |
| assets | 0x910000 | 6 MiB |
| ffat | 0xF10000 | 896 KiB |
| coredump | 0xFF0000 | 64 KiB |

### Measured baseline — December 8, 2026

Developer-reported successful native Windows build of unmodified firmware, version `v2.0.3-1-g4ae21a8`, Arduino CLI 1.6.0 and ESP32 core 3.3.12.

| Resource | Used | Capacity | Remaining | Utilization |
|---|---:|---:|---:|---:|
| Application binary | 2,200,800 B | 4,718,592 B | 2,517,792 B | 46.64% |
| Static RAM (compiler report) | 120,152 B | 327,680 B | 207,528 B | 36.67% |
| Asset pack | 932,532 B | 6,291,456 B | 5,358,924 B | 14.82% |

Arduino CLI reported 2,200,646 bytes of sketch program storage; the actual application binary was 2,200,800 bytes. Use actual binary size for the OTA slot check. Asset pack contains 76 items; the size matches the initial asset-only test. The merged image and separate assets were generated successfully. Build duration was not measured. USB/OTA deployment and runtime heap/PSRAM remain unverified. Compiler-reported remaining static RAM is not available runtime heap. Free asset capacity is not executable capacity. Do not repartition unless measurements justify it.

Initial source audit identifies existing PSRAM-heavy display and audio buffers; reuse them. Record baseline and feature-build flash size, static RAM, runtime free/minimum heap, largest internal free block, DMA-capable heap and free PSRAM. Exercise scanning, playback and rendering concurrently. Check OTA slot limits and prevent upstream firmware updates from unintentionally replacing the fork's custom features. Verify OTA preserves configuration.

## 5. Implementation and validation checklist

- [x] Clone upstream and inspect repository.
- [x] Create personal fork (developer-reported).
- [x] Install Arduino CLI, pinned ESP32 core and esptool.
- [x] Verify asset packaging against uploaded baseline.
- [x] Create and test native `build.ps1` (compile-only baseline passed).
- [x] Prepare diagnostics revision of `build.ps1`.
- [x] Regression-test diagnostics revision, log capture, timings and incremental cache behavior.
- [x] Compile untouched firmware and record actual binary/static RAM sizes.
- [x] Implement non-blocking provisioning and offline startup (source change; compilation and hardware validation pending).
- [ ] Implement touchscreen Wi-Fi setup and recovery.
- [ ] Verify V2 SDMMC pin mapping; mount microSD.
- [ ] Extend existing audio engine for local playback and add player UI.
- [ ] Implement appointment storage, browser editor and display if schedule permits.
- [ ] On hardware arrival: validate revision detection, display, touch, RTC, charging, Wi-Fi, SD and audio on the prepared custom firmware. Keep the upstream build available as a diagnostic fallback.
- [ ] Test fresh boot, incorrect passwords, unavailable networks, card removal, EOF, long playback, memory pressure, reboots and OTA on custom firmware.
- [ ] Freeze and ship stable Wi-Fi/music build first; prepare remaining devices with the same tested build.

Suggested initial commit: `build: add native Windows PowerShell build support`.

## 6. Open issues and evidence status

Source audit is based on the uploaded checkout, not a live view of the current fork. Hardware specs and delivery dates are from the project handoff; automatic V2 detection was identified in the initial audit but awaits physical validation. Exact SD pin mapping, runtime memory, playback quality and final delivery feasibility remain open. Baseline and diagnostics regression compilation succeeded on the developer’s Windows machine. The first custom firmware change is implemented but not yet compiled or physically validated.

Hardware references:

- https://www.waveshare.com/esp32-s3-touch-lcd-3.49.htm
- https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49
- https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49/Resources-And-Documents

Update this file after meaningful decisions, verified builds, measurements and completed milestones. Keep measured results distinct from estimates; avoid including recipient credentials or private appointment data in the repository.


## 7. Offline startup implementation record — 2026-12-11

Source baseline: branch `christmas-2026`, commit `d098754` (Windows build support). The extracted tracked files differ from HEAD only in line endings before this change. The uploaded compile log reports 2,200,646 bytes of sketch storage and 120,152 bytes static RAM; application binary is 2,200,800 bytes. Regression timing from handoff: 33.44 s total, 31.26 s compilation. New build measurements pending.

- `Net_Begin()` initializes persistent state, frame buffer and timezone, then starts `wifi_setup` (core 0, priority 1, 8192-byte stack). The UI loop, watchdog and audio initialization can proceed immediately. WiFiManager 2.0.17 still performs synchronous waits during both `autoConnect()` and portal save processing; moving only the outer loop into `Net_Loop()` would not remove these waits from the UI thread. Keep WiFiManager and USB Improv owned by the setup task until it exits; the main loop resumes ownership afterward.
- Captive portal remains available indefinitely on an unconfigured device, or for the existing 180-second timeout on a configured device with an unavailable network. Set an explicit 20-second WiFiManager save-connect timeout. USB Improv is polled during portal operation and after the task finishes, but not during WiFiManager's synchronous initial connection attempt or save processing. The main UI remains independent of those waits. No new UI framework or decoder dependency.
- Portal state is communicated using atomics. The worker never renders or modifies `DeviceState`; a dismissible five-second hint and the existing Settings > Wi-Fi page expose the setup SSID and QR. A successful portal name change is published to the main loop and persisted before the existing restart behavior. Normal HTTP starts only after the portal has released port 80. RTC fallback remains independent; mDNS, NTP and HTTP start on connection, weather/update tasks already guard their own network access, and the original saved-network retry path remains. Reset requests during provisioning are serviced by its owner, avoiding simultaneous driver resets.
- A failed setup-task allocation falls back to normal offline UI, saved-network retries and USB Improv; captive portal is not available in that exceptional case. WiFiManager debug output is disabled. The inherited open captive portal and its existing library endpoints are unchanged; portal security and credential rollback on a failed portal save are not solved by this change. USB Improv already restores previous credentials on failure. Library-internal asynchronous scans may still overlap USB scans and need hardware testing.
- New runtime cost includes an 8192-byte task stack plus task control/manager allocations while provisioning is active. The task stack is released after provisioning (subject to FreeRTOS idle cleanup); actual heap, largest block, DMA heap, PSRAM and stack high-water mark are unmeasured. No partition or build-script changes. The touchscreen keyboard remains a separate milestone.

Validation required: incremental Windows compile; compare sketch, binary, static RAM and assets with baseline; test fresh offline boot and touch/audio, saved network unavailable, valid and invalid portal credentials, USB Improv success/failure/scan, portal timeout, saved name restart, BOOT and Settings resets, connection recovery, HTTP/mDNS/NTP/weather, concurrent UI while saving credentials, and runtime memory with the setup task alive and after it exits. Use the existing upstream firmware only if needed to isolate a hardware or regression problem.
