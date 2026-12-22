# Phosphor — Development Notes

**Last updated:** 2026-12-21
**Status:** Round 13 alarm correction in §57 awaits independent review and Wavy02 retest. Golden master remains blocked.

**Earlier status:** Wavy01 dispatched; Round 1 and Round 2 implemented and host/build verified (latest integrated source `714a0d4`). Physical acceptance remains pending. Current Golden Master RC scope and reconciled backlog: §38. Deployment remains developer-controlled.

**Historical Christmas status:** Corrected Day 3 development firmware `4d42d7e` physically running on Wavy01; basic functional acceptance and logical test-data cleanup passed on December 15. E1/E2 protected build compiled but not enrolled; S1–S3 implemented and partially hardware-validated. Developer explicitly deferred irreversible enrollment for the Christmas gift; development storage limitations must be disclosed. No general production/security release approval. See sections 26–33, especially section 33 for current evidence, outstanding sanitization and packaging gates, and next-session handoff. Earlier schedules, checklists and pending-test statements are historical unless reaffirmed there.

## 1. Scope and upstream baseline

Custom firmware for the Waveshare ESP32-S3-Touch-LCD-3.49 V2 (Case A), with 16 MiB flash, 8 MiB PSRAM and a 640 × 172 touchscreen. Three devices will share one firmware build, with individual runtime configuration. Hardware arrived December 15; Christmas Eve remains the delivery deadline. The device requiring shipment to Belgium takes priority.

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
| Native PowerShell build | 5.1 compatible | Baseline, diagnostics regression, A1 and A2 builds passed |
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
- Do not expose credentials in logs or status endpoints. Preserve existing working credentials after failed connection attempts through transactional profile updates. See section 8 for approved requirements.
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

Arduino CLI reported 2,200,646 bytes of sketch program storage; the actual application binary was 2,200,800 bytes. Use actual binary size for the OTA slot check. Asset pack contains 76 items; the size matches the initial asset-only test. The merged image and separate assets were generated successfully. Initial build duration was not measured; the subsequent regression timing is recorded in section 7. USB/OTA deployment and runtime heap/PSRAM remain unverified. Compiler-reported remaining static RAM is not available runtime heap. Free asset capacity is not executable capacity. Do not repartition unless measurements justify it.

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
- [x] Implement non-blocking provisioning and offline startup (source change; compilation passed; physical validation pending).
- [x] Compile A1, compare resource usage and push milestone (developer-reported).
- [x] A2: Implement bounded system and network diagnostics.
- [x] Compile A2, compare resource usage and push milestone (developer-reported).
- [ ] Physically validate A1/A2, including diagnostic backpressure, memory/stack usage and credential exclusion.
- [x] A3: Implement secure, explicitly activated captive portal with timeout.
- [x] A4: Centralize network operations and implement persistent multi-profile storage.
- [x] Investigate hardware-backed NVS encryption with the pinned SDK (sections 12–13).
- [ ] Validate protection and recovery on hardware before real credentials or irreversible provisioning.
- [x] A5: Implement touchscreen Wi-Fi setup and saved-network management.
- [x] Verify V2 SDMMC pin mapping and implement mounting (hardware pending).
- [x] Extend existing audio engine for local playback and add player UI.
- [x] Implement appointment storage, browser editor and display (sections 22–23, hardware pending).
- [ ] On hardware arrival: validate revision detection, display, touch, RTC, charging, Wi-Fi, SD and audio on the prepared custom firmware. Keep the upstream build available as a diagnostic fallback.
- [ ] Test fresh boot, incorrect passwords, unavailable networks, card removal, EOF, long playback, memory pressure, reboots and OTA on custom firmware.
- [ ] Freeze and ship stable Wi-Fi/music build first; prepare remaining devices with the same tested build.

Suggested initial commit: `build: add native Windows PowerShell build support`.

## 6. Open issues and evidence status

Source audit is based on the uploaded checkout, not a live view of the current fork. Hardware specs and delivery dates are from the project handoff; automatic V2 detection was identified in the initial audit but awaits physical validation. Exact SD pin mapping, runtime memory, playback quality and final delivery feasibility remain open. Baseline and diagnostics regression compilation succeeded on the developer’s Windows machine. The first custom firmware change (A1) compiled successfully on December 11 and was pushed to Git by the developer; physical validation remains outstanding. A2 also compiled successfully on December 11 and was pushed by the developer. Its build identifies pre-commit HEAD `1daca11`; actual post-A2 HEAD and remote state are not independently verified.

Hardware references:

- https://www.waveshare.com/esp32-s3-touch-lcd-3.49.htm
- https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49
- https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49/Resources-And-Documents

Update this file after meaningful decisions, verified builds, measurements and completed milestones. Keep measured results distinct from estimates; avoid including recipient credentials or private appointment data in the repository.


## 7. Offline startup implementation record — 2026-12-11

Source baseline: branch `christmas-2026`, commit `d098754` (Windows build support). The extracted tracked files differ from HEAD only in line endings before this change. The uploaded compile log reports 2,200,646 bytes of sketch storage and 120,152 bytes static RAM; application binary is 2,200,800 bytes. Regression timing from handoff: 33.44 s total, 31.26 s compilation. A1 build measurements are recorded below.

- `Net_Begin()` initializes persistent state, frame buffer and timezone, then starts `wifi_setup` (core 0, priority 1, 8192-byte stack). The UI loop, watchdog and audio initialization can proceed immediately. WiFiManager 2.0.17 still performs synchronous waits during both `autoConnect()` and portal save processing; moving only the outer loop into `Net_Loop()` would not remove these waits from the UI thread. Keep WiFiManager and USB Improv owned by the setup task until it exits; the main loop resumes ownership afterward.
- Captive portal remains available indefinitely on an unconfigured device, or for the existing 180-second timeout on a configured device with an unavailable network. Set an explicit 20-second WiFiManager save-connect timeout. USB Improv is polled during portal operation and after the task finishes, but not during WiFiManager's synchronous initial connection attempt or save processing. The main UI remains independent of those waits. No new UI framework or decoder dependency.
- Portal state is communicated using atomics. The worker never renders or modifies `DeviceState`; a dismissible five-second hint and the existing Settings > Wi-Fi page expose the setup SSID and QR. A successful portal name change is published to the main loop and persisted before the existing restart behavior. Normal HTTP starts only after the portal has released port 80. RTC fallback remains independent; mDNS, NTP and HTTP start on connection, weather/update tasks already guard their own network access, and the original saved-network retry path remains. Reset requests during provisioning are serviced by its owner, avoiding simultaneous driver resets.
- A failed setup-task allocation falls back to normal offline UI, saved-network retries and USB Improv; captive portal is not available in that exceptional case. WiFiManager debug output is disabled. The inherited open captive portal and its existing library endpoints are unchanged; portal security and credential rollback on a failed portal save are not solved by this change. USB Improv already restores previous credentials on failure. Library-internal asynchronous scans may still overlap USB scans and need hardware testing.
- New runtime cost includes an 8192-byte task stack plus task control/manager allocations while provisioning is active. The task stack is released after provisioning (subject to FreeRTOS idle cleanup); actual heap, largest block, DMA heap, PSRAM and stack high-water mark are unmeasured. No partition or build-script changes. The touchscreen keyboard remains a separate milestone.

Compilation and resource comparison completed (see below). Physical validation required: test fresh offline boot and touch/audio, saved network unavailable, valid and invalid portal credentials, USB Improv success/failure/scan, portal timeout, saved name restart, BOOT and Settings resets, connection recovery, HTTP/mDNS/NTP/weather, concurrent UI while saving credentials, and runtime memory with the setup task alive and after it exits. Use the existing upstream firmware only if needed to isolate a hardware or regression problem.


### A1 compilation and milestone completion — 2026-12-11

Developer-reported successful `git apply --check`, patch application and `./build.ps1 -SkipLibraryInstall` on Windows. The unsigned script initially hit PowerShell execution policy; process-scoped bypass permitted the build without a permanent policy change. Build version `v2.0.3-2-gd098754` identifies the pre-commit Git baseline; it is not the hash of the subsequently pushed A1 commit. The developer confirmed changes were pushed. Intended commit: `refactor(network): decouple Wi-Fi provisioning from device startup`. Actual post-push HEAD and remote state have not been independently inspected.

| Resource | Baseline | A1 | Change |
|---|---:|---:|---:|
| Compiler sketch size | 2,200,646 B | 2,203,486 B | +2,840 B |
| Application binary | 2,200,800 B | 2,203,632 B | +2,832 B |
| Application slot remaining | 2,517,792 B | 2,514,960 B | −2,832 B |
| Application slot utilization | 46.64% | 46.70% | +0.06 percentage points |
| Static RAM | 120,152 B | 120,176 B | +24 B |
| Compiler-reported RAM remaining | 207,528 B | 207,504 B | −24 B |
| Asset pack (76 items) | 932,532 B | 932,532 B | 0 B |
| Asset partition utilization | 14.82% | 14.82% | unchanged |
| Compilation time | 31.26 s | 625.21 s | — |
| Total build time | 33.44 s | 628.47 s | — |

Merged firmware and separate assets generated successfully. Build timing increase is observed, but its cause (e.g. broader cache invalidation) is not established. A1 is compile-validated, not hardware-validated. The temporary 8192-byte stack and other dynamic allocations are not represented by the static RAM delta. Do not infer runtime headroom from compiler output.

## 8. Approved networking design — 2026-12-11

### Secure captive portal (A3; mandatory shipping requirement)

- Factory-fresh boot, missing credentials and unavailable networks must never automatically start an access point. Normal applications remain usable offline.
- Activate the portal only through explicit user action in Wi-Fi settings (or an intentional recovery action). Use a temporary password-protected AP with a strong randomly generated per-session password; display connection details and QR code locally, never in logs.
- Proposed initial inactivity timeout: five minutes. Also enforce a finite absolute session lifetime; exact maximum to be selected during implementation. Do not allow arbitrary background requests to keep the portal alive indefinitely.
- Stop AP, captive DNS and portal HTTP services on timeout, successful configuration, cancellation or Wi-Fi disable; reboot returns to portal-disabled state. Verify normal HTTP service ownership and recovery afterward.
- Never fall back to an unsecured portal, including on allocation or initialization failure. Review portal endpoints, access scope and credential transport; AP protection is not equivalent to HTTPS or application authentication.
- A1 retains the inherited open automatic portal temporarily. This is a known security issue, not acceptable in the shipping build.

### Centralized network manager and saved profiles (A4)

- Support up to 16 persistent Wi-Fi profiles with add, edit, delete, priority and per-profile automatic connection. Provide explicit connection selection, disconnect, Wi-Fi enable/disable and erase-all recovery. The limit is a product decision, not a hardware maximum.
- Load profiles and scan asynchronously; attempt eligible known networks in priority order, continue to another candidate on failure, and retry with bounded backoff while offline. Keep a working connection rather than roaming solely for stronger RSSI or higher priority. Recover from dropped or persistently unstable connections with hysteresis; avoid rapid switching or interrupting playback unnecessarily.
- Stage new or edited credentials temporarily, validate connectivity, then commit the profile. On failure preserve all saved profiles and restore the previous connection where possible. Define recoverable persistence and power-loss behavior. Credentials survive ordinary reboot and OTA; explicit deletion and factory reset remove applicable stored profiles.
- One network manager owns driver operations and serializes scans, connection attempts, portal lifecycle and reconnection. Touchscreen, captive portal and USB Improv use that shared coordination layer. Avoid library-internal races and UI blocking; verify USB Improv protocol compatibility and existing network-dependent services.
- Isolate credential persistence behind a small profile-store interface. Verify capacity and write behavior of the existing 20 KiB NVS partition, including other users, before selecting storage layout. No partition change without evidence and review.

### Dedicated touchscreen Wi-Fi interface (A5)

- Settings > Wi-Fi: current connection/status, signal, saved networks, add network, disconnect, Wi-Fi enable/disable and explicitly activate setup portal.
- Saved networks screen: list up to 16 profiles, status, edit/delete, priority and auto-connect controls.
- Asynchronous network discovery, SSID selection and compact landscape password keyboard supporting upper/lowercase, numbers, punctuation and visibility toggle; clear progress and error feedback. Manual hidden SSID entry desirable.
- Reuse existing U8g2, theme, touch and lifecycle infrastructure. Validate usability on the actual 640 × 172 display. No external device required for normal setup; retain USB Improv and secure portal as alternatives.

### Credential protection and hardware-backed encryption

Hardware-backed NVS encryption is the preferred direction, approved for investigation. ESP32-S3 HMAC-based NVS key derivation from a protected device-specific eFuse key is the candidate approach; compatibility with Arduino ESP32 core 3.3.12 and its precompiled ESP-IDF configuration is not established. Reference: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/nvs_encryption.html

- Investigate supported APIs, SDK configuration, available eFuse key blocks/purposes, NVS initialization and capacity, key generation/provisioning, OTA/USB recovery, migration and factory reset. Verify on a designated test device only after reviewing irreversible operations and obtaining explicit approval to burn eFuses. Do not automatically burn eFuses on first boot or during ordinary flashing.
- Use unique device keys; no shared or hardcoded firmware keys, secrets in repository/build outputs, or keys stored alongside ciphertext in ordinary flash as a substitute for hardware protection.
- Prevent the Wi-Fi driver, WiFiManager and Improv from independently persisting plaintext copies (investigate RAM-only driver storage, existing saved credentials and migration/cleanup). Verify actual storage behavior, not merely our profile-store encryption.
- Hardware-backed NVS encryption protects against straightforward offline flash extraction; it does not by itself prevent malicious replacement firmware from requesting decrypted data. Secure boot and full flash encryption are separate decisions, not approved for this milestone.
- Standard NVS may serve as a temporary development backend with test credentials. If hardware-backed encryption cannot be validated before shipping, document the limitation and obtain an explicit release decision; do not silently claim encryption or downgrade protection.
- Never log passwords, PSKs, portal passphrases, keys, credential payloads or private appointment data, at any level, including third-party library output, serial traces, HTTP diagnostics, crash reports where controllable, and build/deployment logs. Avoid unnecessary SSID/BSSID/IP disclosure; use profile indices and sanitized event codes by default. Review debug paths and do not dump credential-bearing buffers.

## 9. A2 — Bounded system and network diagnostics (requirements; implementation and build in section 11)

Implement a small reusable logging facility compatible with existing serial output and USB Improv framing. Proposed format: monotonic timestamp, severity (ERROR/WARN/INFO/DEBUG), subsystem and sanitized message. Compile-time verbosity control; retain useful warnings/errors in release builds. Ensure concurrent logging cannot interleave with binary protocol frames, block UI/audio tasks or allocate unbounded memory. Audit library debug output for secret disclosure.

### Retention and resource limits

- Mandatory: no unbounded log accumulation, on device or in any project-managed log file. Serial output is the primary development sink; do not persist firmware logs to internal flash or microSD by default.
- If recent-event history is needed, use a fixed-capacity RAM ring buffer that overwrites oldest entries, with bounded message length and explicit truncation/drop accounting. Proposed starting budget: at most 8 KiB total for optional retained history, including metadata; validate against runtime headroom before adopting it. A ring buffer is optional, not a prerequisite for serial diagnostics.
- If persistent diagnostics are introduced later, require explicit opt-in, a hard total byte cap, bounded file count/rotation, oldest-first deletion and safe behavior when full or unavailable. Avoid flash wear and interference with music storage. Set exact limits before implementation; no persistent logger is authorized by this milestone.
- Rate-limit repeated messages and periodic snapshots; count suppressed messages rather than flood output. Never block critical tasks when a log sink is slow or disconnected. External serial capture is outside firmware retention control; configure host-side capture limits separately. Existing `build/compile.log` is overwritten per build; review a hard size cap for project-managed compiler logs without losing failure diagnostics.

### Measurements and events

| Diagnostic | Purpose |
|---|---|
| Free/minimum internal heap | Current and worst observed internal memory headroom |
| Largest internal free block | Fragmentation and contiguous allocation limits |
| Free/minimum PSRAM | External memory headroom |
| Free DMA-capable heap and largest DMA-capable block | Audio/display allocation constraints |
| Provisioning/network task stack high-water mark | Size task stack using actual observations |
| Audio task stack high-water mark | Playback stability |
| Uptime and reset reason | Long-running stability, watchdog/crash investigation |
| Hardware revision and firmware version | Identify tested configuration |
| Network state transitions, connection/scan durations | Lifecycle and performance diagnosis |
| Disconnect reason codes, retry counts/backoff, RSSI | Connectivity and instability diagnosis |
| Saved profile count, portal start/stop/timeout, IP acquisition event | Provisioning and recovery diagnosis without credentials |

Capture snapshots after hardware, networking and audio initialization; before/during/after scanning, portal activity and connection attempts; after task cleanup; during internet radio and future local MP3 playback; and periodically during soak tests. Verify capability masks and stack high-water units against the actual pinned ESP-IDF/FreeRTOS APIs. Collect task metrics while handles remain valid; never query deleted tasks. Implemented sampling intervals and queue limits are recorded in section 11. No runtime measurements exist yet.

### Physical validation additions

Test log capacity/overwrite, rate limiting, disconnected or slow serial host, concurrent Improv frames, secret exclusion with test credentials, task cleanup and memory recovery, and extended UI/audio/network operation. Test portal disabled by default, password protection, timeout/cancel/success cleanup, restart, failed profile changes, deletion, reconnect/backoff, stable connection retention, profile persistence and OTA preservation. For encryption, verify no plaintext duplicate storage, device-specific key behavior, migration, reset and recovery before release; do not use actual recipient credentials in tests.

## 10. Revised milestone order and handoff requirements

| Milestone | Scope | Status |
|---|---|---|
| A1 | Offline startup | Compiled and pushed; hardware pending |
| A2 | Bounded system/network diagnostics | Compiled and pushed; hardware pending |
| A3 | Secure on-demand captive portal | Compiled, hardware pending |
| A4 | Central network manager and persistent profiles | Compiled, hardware pending |
| A5 | Touchscreen Wi-Fi and saved network UI | Compiled, hardware pending |
| B1 | Verify SDMMC mapping and mount microSD | Compiled, hardware pending |
| B2 | Local MP3 playback through existing engine | Compiled, hardware pending |
| B3 | Retro Hi-Fi player UI | Compiled, hardware pending |
| C1 | Appointment persistence/browser management | Compiled, hardware pending |
| C2 | Appointment display | Compiled, hardware pending |

Encryption compatibility investigation can proceed alongside A2–A4; irreversible hardware provisioning remains a separate approval gate. Milestones are isolated commits, not mandatory separate flashing cycles. Continue source analysis, implementation, compilation and static review before delivery. Test prepared custom firmware first; keep upstream as diagnostic fallback. Preserve OTA layout, existing features and shared firmware for all three devices.

Next handoff must include A1 and A2 compilation numbers and pushed status, A3 as the immediate next task, the approved requirements in sections 8–9, all diagnostic measurements and validation checkpoints, log retention limits, encryption investigation and irreversible provisioning gate, outstanding A1 security limitations and revised roadmap. Inspect latest branch/HEAD and read this file before implementation; do not repeat the initial feasibility audit. Keep recipient-specific information out of public repository documentation.

## 11. A2 implementation record — 2026-12-11

Source implementation prepared against the A1 patch and the developer-supplied updated development notes. A2 is source-reviewed, packaged, successfully compiled on Windows and pushed (developer-reported). Physical validation remains pending. Build version `v2.0.3-4-g1daca11` identifies the pre-commit baseline; the post-push A2 commit hash is not supplied. A3 remains a mandatory shipping gate; A2 deliberately does not change provisioning policy.

- `firmware/src/core/Diagnostics.{h,cpp}` introduces numeric-only event records and fixed format strings; producers enqueue without USB writes. A low-priority drain task (3072-byte stack) sends at most ten ordinary records per second plus a periodic loss report. The 48-record pending buffer overwrites oldest entries, counts overwrites/suppression/sink drops, and has an enforced 8192-byte ceiling including buffer metadata. No flash or SD logging. This is a pending-output queue, not a persistent history. Repeated event types are limited to once per second; explicitly scheduled memory/stack samples are exempt. Default diagnostic level 4 (debug); set `PHOSPHOR_DIAG_LEVEL` to 0–3 to reduce output. The logger stack and RTOS overhead are additional to the buffer budget.
- Boot/reset/revision, internal heap current/minimum/largest, PSRAM current/minimum, DMA current/largest, uptime timestamps, task stack high-water marks, and task allocation failures are instrumented. Periodic sampling is every 30 seconds; additional snapshots cover initialization, provisioning, cleanup, Improv scan/join and radio state transitions. Stack task IDs: 1 loop, 2 Wi-Fi setup, 3 audio init, 4 audio output, 5 radio, 6 logger. Phase IDs are defined in Diagnostics.h. Heap values are bytes; confirm stack units with pinned SDK on hardware.
- Network events include station association/disconnection reason, IP acquisition/loss, provisioning and portal duration, retries, RSSI, Improv scan/join outcomes and service initialization. WiFiManager internal scan timing and profile count are deferred to A3/A4, where ownership is centralized. No SSID/password fields in the new event API; removed existing Improv SSID prints. WiFiManager debug output remains disabled. Existing board/settings/weather/update and third-party logs are not all routed through this module; audit/redact inherited debug paths before shipping. Improv protocol payloads are not diagnostic logs; do not capture raw provisioning input.
- Serial sink is best effort. It checks connection and available TX capacity and uses one write per record, following the existing Improv framing convention; USB driver serialization/backpressure and long record delivery need hardware verification. No change to global USB TX timeout. Producers never wait for the sink, but the drain task can wait inside the USB driver. Validate concurrent Improv frames, unplugged/slow host, loss accounting and memory headroom. The fixed queue cannot consume unbounded device memory; host-side serial capture is separate. Build log cap review remains pending.
- Audio task creation failure now reports an error and does not mark playback ready; ordinary audio behavior unchanged. No partition, dependency or build-script changes. A2 is not evidence that all inherited logs are secret-free or globally rate-limited.

Validation: Windows compilation and resource comparison are complete (see below); push confirmed by developer. Local final `git diff --check` output was not supplied; patch applicability and whitespace checks passed during packaging. On hardware, exercise diagnostics enabled/disabled, task allocation, overflow and serial backpressure, Improv, portal, network reconnect and audio playback. Record actual memory/stack measurements and verify no sensitive test values occur in diagnostic output. Keep A1 upstream-security limitations visible until A3/A4 resolve them.


### A2 compilation and milestone completion — 2026-12-11

Developer-reported successful `./build.ps1 -SkipLibraryInstall` on Windows; build finished at 21:05:41. Build version `v2.0.3-4-g1daca11` describes the pre-commit Git baseline, not the subsequent A2 commit. Developer confirmed push. Intended commit: `feat(diagnostics): add bounded system and network logging`. Verify actual HEAD before the next implementation.

| Resource | Original baseline | A1 | A2 | A2 delta vs A1 | Cumulative delta |
|---|---:|---:|---:|---:|---:|
| Compiler sketch size | 2,200,646 B | 2,203,486 B | 2,206,898 B | +3,412 B | +6,252 B |
| Application binary | 2,200,800 B | 2,203,632 B | 2,207,040 B | +3,408 B | +6,240 B |
| Application slot remaining | 2,517,792 B | 2,514,960 B | 2,511,552 B | −3,408 B | −6,240 B |
| Application slot utilization | 46.64% | 46.70% | 46.77% | +0.07 pp | +0.13 pp |
| Static RAM | 120,152 B | 120,176 B | 122,672 B | +2,496 B | +2,520 B |
| Compiler-reported RAM remaining | 207,528 B | 207,504 B | 205,008 B | −2,496 B | −2,520 B |
| Asset pack (76 items) | 932,532 B | 932,532 B | 932,532 B | 0 B | 0 B |
| Asset partition utilization | 14.82% | 14.82% | 14.82% | unchanged | unchanged |
| Compilation time | 31.26 s | 625.21 s | 589.27 s | −35.94 s | — |
| Total build time | 33.44 s | 628.47 s | 591.47 s | −37.00 s | — |

Merged firmware and separate assets generated successfully. Remaining application capacity is approximately 2.40 MiB per OTA slot. Static RAM utilization is 37.44%. The measured static RAM increase is consistent with added diagnostic state but is not a measurement of the queue alone. The 3072-byte logger stack, RTOS overhead and other dynamic allocations are additional runtime costs. Neither the compiler-reported remaining RAM nor the 8 KiB queue ceiling establishes actual runtime heap consumption. No runtime measurements yet. Build times are observations, not proof of cache behavior.

### Next task — A3 secure captive portal

Start from the latest pushed checkout and read this document. Implement the approved on-demand, password-protected portal lifecycle in section 8, including inactivity and absolute timeouts, explicit cancellation and complete AP/DNS/HTTP cleanup. Ensure fresh boot and unavailable saved networks never automatically broadcast an AP. Preserve offline operation, USB Improv and existing network-dependent services. Integrate sanitized lifecycle diagnostics through A2; never log portal passphrases or credential payloads. Review inherited logging paths and avoid introducing a second competing Wi-Fi driver owner. Keep broader multi-profile management and touchscreen keyboard work isolated unless a shared prerequisite is necessary. A1's open automatic portal remains a shipping blocker until resolved. A2 is compile-validated, not hardware-validated; retain all physical test requirements in sections 7, 9 and 11. No irreversible eFuse provisioning without separate explicit approval.

## 12. A3 secure on-demand portal — 2026-12-13

Started from christmas-2026 at ce0e0c3, matching the local origin tracking ref. No tracked changes. Leave the supplied untracked instructions and handoff alone. The older schedules and push procedures above are historical. Only the user pushes. See [consolidated physical procedure](PHYSICAL_TEST_PLAN.md) for all stages.

### Source decisions

- net.cpp/h and SettingsUi.cpp use explicit local Settings > Wi-Fi tap to activate/cancel, confirmed hold or BOOT to forget and restart offline. Startup and ordinary retries are STA only. Touch349Board.cpp/h protect the last private frame from /screen, including during service handback. /cmd touch is denied in Settings. Touch349Ui.cpp retires the obsolete open-network QR. The settings QR uses version 5-M and a 20-character uppercase/digit key. Verify small type, actual scan distance and local display clearing on hardware.
- WiFiManager 2.0.17 enables AP mode before applying its password, has a broad route set and synchronous save waits. Portal.cpp/h instead use the existing IDF and lwIP facilities. Generate 100 random bits using esp_fill_random with STA running. Stop the radio, configure WPA2-PSK/CCMP, then start AP+STA, one peer. No open fallback. One nonblocking HTTP client with a four-second request deadline, 2048-byte request ceiling, bounded DNS A replies, AP device/address binding, canonical host redirect and a separate random form token. Only a valid candidate submission refreshes the 300 s idle clock. Absolute maximum 900 s, subject to scheduling and driver teardown. No captive scans. Test Android/iOS portal probes, interface isolation and DHCP. The PSK and form token are not TLS or user authentication. Use a trusted setup phone. Normal LAN HTTP remains a trusted-network interface. The update checker only advertises a version, no automatic install. No firmware/secrets.h in this build. Do not embed real OTA tokens.
- Portal shutdown releases clients, listeners and AP, clears owned key buffers and returns normal services to the loop. Route registration is once-only. Diagnostics.h records duration and reason (0 saved, 1 cancel/reset, 2 idle, 3 absolute, 4 error, 5 USB). Improv.cpp/h hand off a framed USB request after teardown, reject overlapping scans and clear RX buffers. Check the first automatic retry in pinned STA.cpp even with auto-reconnect off. A2 diagnostics use single writes. HWCDC.cpp uses a TX mutex and potentially repeated timeout waits. Slow receivers, completed frames, queue pressure and driver-level copies remain hardware checks. Keep host capture bounded and free of raw protocol traffic. build.ps1 overwrites compile.log but has no hard byte ceiling.
- Station.cpp/h are a prerequisite for shared rollback. WiFi.persistent(false) plus explicit WIFI_STORAGE_RAM. Credentials are staged and checked for association and IP before a development-only ordinary NVS blob is written. Legacy driver import precedes restore. Validate driver cleanup, failed writes, same-SSID wrong passwords and interrupted migration before use. Clearing logical keys cannot remove stale flash pages. Owned buffers use mbedtls_platform_zeroize. This cannot clear all stack, QR library, USB, lwIP, framebuffer and SDK copies.
- Estimated transient costs include the existing 8192 B worker stack plus RTOS overhead. The portal session on that stack includes 2049 B receive storage, a 21 B token and counters. Nested response, form and DNS buffers are 900, 530 and 320 B respectively. Two 97 B station records plus 21 B published key, control state and one Preferences handle persist. Two listeners and one client, Wi-Fi/netif buffers, TLS for other services and dynamic allocation peaks require measurement. No runtime measurements.

### Security findings and open gates

Pinned ESP32-S3 3.3.12 SDK reports IDF 5.5.5. sdkconfig enables ELF core dump to flash, CRC32, up to 64 tasks, boot checking and PANIC_PRINT_REBOOT. UART full dump, GDB stub and complete DRAM capture are off. Task stacks and registers can still contain secrets. IDF panic.c calls esp_core_dump_write. Arduino platform.txt wraps esp_panic_handler and esp32-hal-misc.c walks the backtrace then invokes a registered callback before calling the real handler. CrashPrivacy.cpp supplies esp_core_dump_init at the IDF startup hook before Arduino NVS and installs a non-returning ROM reset callback with a numeric panic hint. It also supplies esp_core_dump_write as a reset-only fallback. No printing or allocation in the callback. This leaves the installed SDK configuration unchanged. Early ROM/bootloader output before this hook is outside application control and precedes credential loading. Check actual reset behavior, stale dump presence and serial output before credential tests. Never assume NVS protection covers the dump partition. No dump read, erase or panic test performed.

The installed libnvs_flash.a exports secure initialization and libnvs_sec_provider.a exports nvs_sec_provider_register_hmac and references esp_efuse_write_key. S3 KEY0 through KEY5 support purpose HMAC_UP subject to actual device availability and restrictions. CONFIG_NVS_ENCRYPTION is off. initArduino initializes shared NVS before setup and may erase it on no-free-pages or new-version errors. A provider symbol alone does not establish a safe encrypted default partition. Do not invoke generation. A future migration must validate per-device protected key purpose, use read/derive only, preserve other namespaces (rlcd, ui, gadget, games, play, radio, SDK users), survive power loss, and prevent old USB/OTA images from treating ciphertext as corrupt. Prefer a clean authorized conversion before real data. Reset must retain the hardware key. No shared or adjacent flash key. Encryption does not protect against hostile replacement firmware. Unvalidated encryption requires explicit release decision. Development only, disposable credentials after dump gate.

References include [IDF panic source](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp_system/panic.c), [dump partition implementation](https://github.com/espressif/esp-idf/blob/v5.5.5/components/espcoredump/src/core_dump_flash.c), [NVS encryption](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/nvs_encryption.html) and [random source requirements](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/random.html).

### A3 checks

Pinned versions confirmed, no dependency, partition or global changes. Source review, QR capacity, request prefix lengths, automatic AP search and git diff --check passed. First build attempt failed during pinned tool extraction (VCRUNTIME140.dll access denied). Retried the same compile-only Windows PowerShell command with approved sandbox escalation. The first compile passed (542.60 s, 544.96 s total, 2,121,568 B binary, 122,672 B static), but the map still contained SDK dump writers. The new map check rejected it. Targeted retry after replacing both entry points passed. No hardware activity.

Final A3 Windows PowerShell 5.1 build `.\build.ps1 -SkipLibraryInstall` v2.0.3-6-gce0e0c3, compile 543.62 s and total 545.92 s, no compiler warnings. Verified outputs and packaging. Deltas from A2 below.

| Metric | A3 | Delta |
|---|---:|---:|
| Sketch | 2,109,086 B | −97,812 B |
| Application | 2,109,232 B | −97,808 B |
| OTA remaining | 2,609,360 B | +97,808 B |
| Static RAM | 119,848 B | −2,824 B |
| Compiler RAM remaining | 207,832 B | +2,824 B |
| Assets (76) | 932,532 B | 0 B |
| Merged image | 16,777,216 B | — |

Run `python tools/check_crash_privacy.py` after each build. It passed, nm confirmed only the project init/write dump symbols and objdump confirmed registration in the early initializer. No linker flag or SDK change needed. Pinned FreeRTOS task.h documents stack high-water in bytes. Physical confirmation still pending. A4 is next. For B1, the [manufacturer V2 example](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.49-V2/blob/main/Arduino/examples/04_SD_Card/sdcard_bsp.cpp) specifies one-bit CLK 41, CMD 39 and D0 40. Confirm detection wiring separately.

## 13. A4 network manager and saved profiles — 2026-12-13

A3 local commit cff55b9, no push. Station.cpp/h, ProfileStore.cpp/h, net.cpp, Portal.cpp, Improv.cpp and Diagnostics.h now use one network task on core 0 (priority 1). The loop owns HTTP, mDNS, NTP, RTC and UI. It suspends normal HTTP before requesting AP mode. Callers post one bounded command or receive busy, and read only published metadata. The manager owns the Improv parser, setup and recovery. No cross-task task handles. The pinned core still has one internal first-failure retry. Verify event ordering under repeated cancellation. Network-task allocation failure leaves local apps usable, reports failure and needs restart. A3's temporary task becomes a resident 8192 B stack plus TCB. Portal buffers stay on that stack. Two copies of 16 × 36 B profile metadata and 24 × 35 B scan rows, status, a one-command mailbox, staged credential, timers and flags are static. Full profile passwords are read on demand. No additional framebuffer or library.

The asynchronous IDF scan consumes one driver result at a time (up to 96), deduplicates the first 24, checks visibility for all slots, then releases the SDK list. No allocation proportional to all results in the app. Ten-second scan deadline. Automatic selection prefers visible eligible profiles by descending priority 9–0 and slot order. Demote a link lost within a minute for the next pass. Try one rotating invisible candidate per pass for hidden networks. Automatic joins get 10 s, manual joins 20 s. Recovery waits 5–120 s with doubling, resets after 60 s stable and does not roam away from a working link. Explicit disconnect suppresses retries until enable, a successful manual connection or reboot. Disabled state persists, shuts down radio and cancels setup. Reset forgets profiles, re-enables and restarts offline. USB responses use a capacity check and single TX call. Test backpressure and protocol integrity.

Temporary ordinary NVS only. A 100 B versioned record per slot uses about six 32 B entries including blob metadata, approximately 96 entries for 16 profiles plus namespace/control records, another six for replacement and possible page splits. Five 4096 B pages provide 630 nominal entries before reserve, fragmentation, compaction, other namespaces and SDK users. nvs_get_stats reports aggregate used and available entry counts on writes. Reject short capacity and check actual write outcomes. Profile selection, portal, Improv and touch share association plus a new IP event without requiring Internet. Save one NVS blob only after success, restore previous connection on failure where possible. One profile per SSID. Separate policy-only edits need no rejoin. A3 station or legacy driver import is verified before removing its source. Erase-all uses a durable intent flag and repeats on interrupted boot. Reboot and normal app-only OTA keep the namespace. Power-cut, garbage collection, legacy removal and capacity tests are pending. A failed storage operation must be treated as a fault. Logical deletion is not physical sanitization. Section 12 encryption limits and release gate still apply.

The user authorized narrowly scoped linker safeguards and verification. build.ps1 now calls tools/check_crash_privacy.py before packaging. Upstream build.sh, linker flags and SDK remain unchanged. Source review, ownership searches and whitespace checks passed. A4 Windows PowerShell build .\build.ps1 -SkipLibraryInstall v2.0.3-7-gcff55b9 passed including the privacy check, 538.14 s compile and 540.67 s total. No compiler warnings. Sketch 2,116,470 B (+7,384), application 2,116,624 B (+7,392), OTA remaining 2,601,968 B (−7,392), static RAM 122,816 B (+2,968), compiler remaining 204,864 B (−2,968). Merged image 16,777,216 B and 76 assets 932,532 B unchanged. Hardware untested. A5 next.

## 14. A5 touchscreen management — 2026-12-13

A4 local commit e04e50c. SettingsUi.cpp/h opens WifiUi.cpp/h by tapping the Wi-Fi panel. Touch349Board.cpp shares the existing U8g2 canvas for case-sensitive input, uses the theme palette and keeps active or stale private frames out of snapshots. Wi-Fi setup is local only. The existing QR for browser settings remains on the parent panel. Tap Phone setup AP for the explicit A3 fallback, tap the setup panel to cancel. BOOT and confirmed hold on the parent panel retain recovery.

Home exposes status, RSSI, enable/disable, resume/disconnect, saved and nearby screens. Lists show four rows per page with Prev/Next or vertical swipes. Saved network policies use 0–9 priority (9 highest) and Auto toggle followed by Save policy. Edit name/key requires fresh password entry. Delete and erase-all require confirmation. Add network supports scan, rescan, and manual hidden SSID. Keyboard provides all printable ASCII on four layouts, per-byte limits, deletion, password visibility, validation and asynchronous progress. Non-ASCII names can be selected from discovery, subject to font coverage. New full-screen labels are English. Verify text fit, hit areas and gestures on hardware. No additional framebuffer, driver task or font package. Static draft 97 B plus pointers and small UI state. Wipe on cancel, submission, page exit, screen off or two minutes of inactivity. No password readback. Host checks verified 33 keys per layout, complete printable ASCII and bounds across every key cell. Source and whitespace review passed. A5 Windows PowerShell .\build.ps1 -SkipLibraryInstall v2.0.3-8-ge04e50c passed including the privacy check. Compile 539.99 s, total 542.40 s, no compiler warnings. Sketch 2,122,570 B (+6,100), application 2,122,720 B (+6,096), OTA remaining 2,595,872 B (-6,096), static RAM 122,960 B (+144), compiler remaining 204,720 B (-144). Merged image 16,777,216 B and 76 assets 932,532 B unchanged. Physical validation pending. B1 next.

## 15. B1 microSD lifecycle — 2026-12-13

A5 local commit b63a4b9. Verified the [Waveshare V2 drawing](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.49-V2/blob/main/schematic/ESP32-S3-Touch-LCD-3.49%20V2.pdf), TF1 and GPIO table against [04_SD_Card](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.49-V2/blob/main/Arduino/examples/04_SD_Card/sdcard_bsp.cpp) and board source. One-bit SDMMC CLK 41, CMD 39, D0 40. Socket pin 9 CD is tied to ground. GPIO38 is DAT3, not a switch. Leave GPIO8 alone. The PCB drawing carries Rev1.1. Preserve the existing TE test and only attempt storage on detected V2.

MediaCard.cpp/h and Radio.cpp use the existing core-0 radio task as single filesystem owner. Mount once at startup without waiting in the UI. Use pinned IDF FAT VFS and Arduino FS wrapper at /music, normal frequency, three files maximum, 500 ms per command, no format or application writes. Do not equate this timeout with a total mount deadline. Check status when opened, retry missing/stale media, support explicit remount, and probe at 1.8 s intervals only during use. Close the decoder file before unmount. Timeout/not-found indicates no response, including some bad cards. Other failures map to card error. Diagnostics.h records state and count. B2 supplies active player calls and B3 the confirmation dialog.

Bounded browser uses batches of eight root entries, first 128 supported paths among at most 1,024 entries, 159 filename bytes maximum, skipping hidden and out-of-scope paths. No recursion. A PSRAM list of 20,608 B is allocated only when browsing, retained during playback and freed on exit/error. One card descriptor, VFS wrapper/mutex, FAT volume and driver buffers while mounted. No extra task or audio buffers. Actual DMA and stack headroom pending. Verify startup with/without card, large directories, first-boot inserts, read errors, failure cleanup, speaker responsiveness and repeated remount. A host model checked count limits and batch boundaries. Reviewed source ownership, pin map, error paths and git diff --check. B1 Windows PowerShell .\build.ps1 -SkipLibraryInstall v2.0.3-9-gb63a4b9 passed including the privacy check. Compile 543.30 s, total 545.56 s, no compiler warnings. Sketch 2,172,982 B (+50,412), application 2,173,136 B (+50,416), OTA remaining 2,545,456 B (-50,416), static RAM 123,288 B (+328), compiler remaining 204,392 B (-328). Merged image 16,777,216 B and 76 assets 932,532 B unchanged. Physical validation pending. B2 next.

## 16. B2 local playback — 2026-12-13

B1 local commit 8221976. Apps.cpp adds the sixth Tools tile and preserves radio resume across direct app switches. Md349.cpp, LocalPlayer.cpp/h and Radio.cpp use the same ES8311, mono amplifier, I2S output, core-0 radio task, vendored Audio instance and spectrum feed. The radio task handles local commands only outside streaming and closes local playback and directory resources before a radio takeover. No app UI file operations. A one-command mailbox prioritizes open/exit. Browse one filename at a time with wrapping previous/next, play, pause/resume, stop and volume. Track changes while playing start the selection. End stops without reconnect. Playback has a 15 s time-progress watchdog, and card checks continue while paused. Probe failure closes the decoder before unmount. No automatic replay on retry.

Verified existing connecttoFS(fs::FS&, const char*, int32_t), pauseResume, stopSong, getAudioCurrentTime, getAudioFileDuration, getBitRate, getSampleRate and evt_eof. Supported subset targets MP3, ADTS AAC, unprotected AAC-in-M4A and PCM WAV (one/two channels, 8/16 bit). Container checks are conservative and do not guarantee successful decoding. Reject files under 128 B or beyond signed 32-bit file size. M4A preflight checks up to 64 ordinary top-level atoms and scans bounded moov metadata (2 MiB maximum per atom, 2.5 s scan deadline) for audio and protection markers. Unusual files can be rejected. No new decoder, no change to FLAC/Opus/Vorbis exclusions, no EQ or second engine. Filename display avoids optional ID3 allocations.

Targeted vendored Audio.cpp/h fixes cover invalid opens, short reads, paused-file closure, decoder/owner exclusion, one step per local output lock, header bounds and EOF formatting. Local MP3 skips ID3v2 (8 MiB block limit) instead of following unbounded lyrics reads. The decoder task signals stop on local failure and leaves filesystem closure to the feeder. Review under removal, decode failure and rapid transitions on hardware. Ownership checks and git diff --check passed. Host model covered wrapped indices and split M4A markers. These are not decoder tests. Additional storage consists of two small views with 160-byte filenames, command flags, and a 516 B M4A window on the existing radio stack. B1 storage allocation applies. Measure stack high-water and audio headroom before release. First attempt exited with Windows 0xc0000142 without a source diagnostic. Retried unchanged. B2 Windows PowerShell .\build.ps1 -SkipLibraryInstall v2.0.3-10-g8221976 passed including the privacy check. Compile 547.70 s, total 550.02 s, no compiler warnings. Sketch 2,180,826 B (+7,844), application 2,180,976 B (+7,840), OTA remaining 2,537,616 B (-7,840), static RAM 123,720 B (+432), compiler remaining 203,960 B (-432). Merged image 16,777,216 B and 76 assets 932,532 B unchanged. Physical validation pending. B3 next.

## 17. B3 integration and MD-349 — 2026-12-13

B2 committed locally at 90d497b. During cross-feature recovery review found an A4 regression. Station.cpp published Scanning before switching to AutoScan, then retained Scanning through retries or successful connections, blocking later foreground commands. Separated foreground and automatic scan startup. A manual request can still adopt an automatic scan. Checked call sites, result paths and whitespace. No new allocations. Isolate this fix in Git and verify with the B3 boundary build. On hardware check manual scan and setup immediately after automatic recovery with and without local audio.

The B3 build includes the isolated Station.cpp fix 976129d. Md349.cpp uses the existing 640 × 172 VFD canvas with a turquoise, green or amber face, PHOSPHOR / MD-349 / DIGITAL AUDIO SYSTEM, clipped scrolling filename, index and list-limit indicator (+), file extension, engine bitrate and sample rate when available during play, volume, elapsed/total and progress. Unavailable duration shows dashes. Display text follows VFD uppercase and glyph coverage. One 14-band analyzer uses existing mono-output player data. Six 100 × 48 controls share drawing and hit rectangles. No new task, canvas or decoder. A few timer/flag fields plus short stack strings, a view and 14 levels. Check visual contrast, text fit, actual refresh, audio and input timing on device.

NO CARD opens “Restart MP3 player?” on tap. No dismisses, Yes sends only the player retry. CARD ERROR and NO TRACKS have direct retry. LocalPlayer.cpp clears the published view only when the mailbox accepts retry. Existing owner halts, remounts and refreshes without automatic playback or a network restart. Host checks covered key geometry inside the theme border, no overlaps, long-name scroll range, metadata bounds, labels, No path and scan call sites. Reviewed source changes and git diff --check. See PHYSICAL_TEST_PLAN.md for pending stress, I/O fault and setup tests.
First B3 attempt exited with Windows 0xc0000142 without a source diagnostic. Unchanged Windows PowerShell retry .\build.ps1 -SkipLibraryInstall passed including the privacy check, no compiler warnings. Build ID v2.0.3-12-g976129d reflects the pre-commit HEAD. Compile 556.34 s, total 558.68 s. Sketch 2,182,446 B (+1,620 vs B2), application 2,182,592 B (+1,616), OTA remaining 2,536,000 B (-1,616), static RAM 123,728 B (+8), compiler remaining 203,952 B (-8). Verified 16,777,216 B merged and separate 932,532 B asset pack (76 items), both sizes unchanged. Application SHA-256 F754803F35561A019196692AE4F44C4C40896F7A33504899257B0B0FE383411F. Below soft limits for application, static RAM and assets. Physical performance, NVS utilization, runtime memory margins and security remain unverified. Local work only, no push or deployment.

### Scope after B3

Keep the shipping checkpoint free of C1/C2. The existing LAN HTTP routes in core/net.cpp expose settings reads and allow a custom header for writes without authenticating a user. Remote screenshots and synthetic commands would also need explicit appointment privacy controls. In gadget/Settings.cpp the ffat partition is actually mounted as LittleFS with format-on-failure and settings replacement deletes before rename. Do not copy those behaviors for private records. The settings time zone converter produces a fixed POSIX offset even though the network time service accepts POSIX rules. Adding private calendar data safely would expand the security, storage recovery and timekeeping test scope before the first hardware pass. No appointment data or endpoints added.

For later C1, address authenticated private editing, non-destructive mount handling, bounded versioned records with recoverable replacement and offline civil-time semantics including DST gaps, overlaps and zone changes first. C2 requires a valid clock indication, chronological local display and snapshot protection. Prioritize the consolidated hardware plan and credential gates over both.


## Manual Notes: Regression test

P2 · Stopping radio can also stop the SD player. The existing web commands for radio stop and stream preview stop both call Radio_Stop(). The radio task handles that by calling audio->stopSong() on the shared engine, even when the SD player owns it. If a local track is playing, the player can report it as invalid. If it’s paused, the UI can stay on Paused after the file has been closed. The radio stop path should stop the engine only when radio owns it. Local playback already has its own Stop action. Radio.cpp:435 · Gadget.cpp:1401
## 18. D1 independent Wi-Fi and music checkpoint — 2026-12-14

Clean christmas-2026 at a2c692a, matching local origin tracking. The last commit added instructions and notes only. The manual regression above was present. Radio.cpp now gates both stream and radio stops on the feeder's Connecting/Playing state. Off or Failed can pump SD, including pause when isRunning is false. Apps closes before switching and Radio play yields local ownership before connecting. LocalPlayer probes before the paused return, closes before release, distinguishes EOF from invalid input and retries without autoplay. Network loss does not drive local retries. Check delayed connects, repeated app switches, actual pause/EOF and card removal on hardware. No additional runtime storage.

Station.cpp retains the earlier 976129d foreground result fix and now prevents automatic recovery replacing displayed nearby rows between draw and tap. Manual adoption still fills results. Three source contract checks passed via python tools/check_regressions.py plus diff checks. No device evidence.

One Windows PowerShell 5.1 .\build.ps1 -SkipLibraryInstall build v2.0.3-14-ga2c692a (pre-commit plus D1 changes), 637.95 s compile, 640.64 s total, no compiler warnings. Versus B3 sketch 2,182,482 (+36), binary 2,182,624 (+32), OTA free 2,535,968 (−32), static 123,728 and compiler remainder 203,952 unchanged. Merged 16,777,216 and assets 932,532 (76) unchanged. Mandatory and separate crash map checks passed. Offline partition, embedded app and asset comparison passed. SHA-256 below.

- firmware.ino.bin 9e3b567b9766050ca8f49cc7d3f2005b35eb6ffaefd784114233ce1c43ef4736
- phosphor-full.bin ab33a4bf363c6863ce955700b84f4d9b64fb416cab44bbdb55908cd3bf0290be
- assets.bin f2e5fcffbbe3a31d371e55f422d525a67e2d28cdf8f91fb592886b7f3850d363

## 19. D2 credential safeguards — 2026-12-14

Independent D1 checkpoint 9b61cb9. See [credential recovery](CREDENTIAL_RECOVERY.md) for SDK evidence, audit, migration and approval gates. ProfileStore.cpp uses typed IDF reads and explicit commits with the same development namespace, control bytes and 100-byte records. Read errors and malformed flags fail closed, interrupted erase blocks access and migration checks the new record before legacy cleanup. One NVS handle, latch and about 97 extra transient credential bytes on the network worker during migration. No encryption enabled. A protected requirement or verbose Arduino library output rejects compilation. No key access or generation. No partition, dependency, push or device operations.

D2/D3 shared Windows PowerShell 5.1 boundary .\build.ps1 -SkipLibraryInstall v2.0.3-15-g9b61cb9 (pre-commit D1 plus D2/D3 edits). One successful attempt, 571.14 s compile, 573.55 s total, no compiler warnings. Versus D1 sketch 2,182,834 (+352), binary 2,182,976 (+352), OTA remaining 2,535,616 (−352). Static 123,728, compiler remainder 203,952, merged 16,777,216 and assets 932,532 (76) unchanged. No runtime measurements. Map gate and separate checker passed. ELF nm and objdump confirmed the same retained initialization, absent generation symbols and panic callback as D1. Package checks passed. SHA-256 below.

- firmware.ino.bin e94e8a059e0db89924e46da4f709336f6436e59831762541f5dbcb3eeff71188
- phosphor-full.bin 70b4a8225ad3fbc5a3288536409df99532e420e4c9858dd21ac4774379acda64
- assets.bin 96cf00774cd29b3efa6a3c0d60c39f69693dc63a7fd51ae415b5e7e84b40adc5

## 20. D3 bounded compiler diagnostics and host checks — 2026-12-14

Storage commit 981c27d. Shared build and hashes in section 19. No device overhead from host tooling. build.ps1 and tools/CompilerLog.ps1 retain a single latest UTF-8 build/compile.log of at most 4 MiB. The active temporary log has the same cap. On overflow compact in place to complete initial lines within 1 MiB, an omission marker and complete recent lines within 2 MiB, then continue appending. Middle diagnostics can be lost. Shorten individual retained lines longer than 131,072 UTF-16 units to their first and last 65,536 with a marker. Live console output remains complete. Native exit status, heartbeat, timings and cache path preserved. A hard process interruption can leave an orphan temporary file. No deployment arguments are logged.

Passed git diff --check and the following checks on Windows. The sandbox denied the Python launcher, temporary MSVC work area and Xtensa loader. Used installed tools outside it for those operations. Corrected an initial duplicate retries fixture declaration. No failed firmware builds.
- python tools/check_regressions.py — six source and arithmetic checks covering ownership, commit order, foreground recovery, limits, navigation, retry, geometry and storage errors.
- python tools/check_native.py — MSVC host compilation of actual extracted radio dispatch plus Station.cpp and ProfileStore.cpp with simulated driver, storage and clock. Stop and takeover, migration failure, adopted scan, recovery, failed association and save, read fault and interrupted erase passed. No concurrency or device evidence.
- powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/check_compiler_log.ps1 — repeated overflow, UTF-8, long lines, stdout and stderr plus intentional child exit 17 passed.
- python tools/check_artifacts.py — mandatory crash checker, application embedding, partition offsets and sizes, asset table/version prefix and all source blobs, SHA-256. No signature or hardware verification.

## 21. Hardware preparation — 2026-12-14

D3 fd24855. HARDWARE_ARRIVAL.md and PHYSICAL_TEST_PLAN.md cover the first custom image, separate assets, persistent/destructive boundaries and D1–D3 validation. Firmware source matches 981c27d. No build for documentation alone. OTA admin endpoints are disabled without a token. No irreversible actions or testing performed.

## 22. C1 Agenda editor — 2026-12-14

Storage foundation 70287b6. Settings.cpp verifies the whole blank partition before initialization and uses nonformatting mounts. No blanket formatting on error. AgendaData.h implements 16 rows, two validated generations and a fixed staging file. See [Agenda](AGENDA.md) for privacy, time assumptions, deletion, recovery and browser instructions. Agenda.cpp/h and AgendaPage.h expose only an explicitly opened, short-lived STA listener with rotating access, bounded parsing and matching Host and Origin. HTTP is for a trusted network only. No private routes on the public server. Apps, Gadget and Touch349Board enforce physical entry, synthetic input exclusion, display shutdown and stale snapshot protection. Tools has seven tiles with text pitch reduced only where needed. Define PHOSPHOR_NO_AGENDA to omit the application. No extra tasks or framebuffer. About 11 KiB PSRAM per open app plus VFS and socket overhead. Mount check uses a 512 B stack buffer. Check first boot, all themes, clock, flash faults, browser interoperability and concurrent resources physically.

Existing clock analysis: firmware.ino can seed local RTC from compilation. net.cpp uses configTzTime and copies local time to the RTC. Weather supplies a current offset, Settings.cpp converts to a fixed POSIX TZ. The calendar never uses that offset to resolve future dates. It explicitly applies CET/CEST and rejects gap and overlap hours.

Windows PowerShell .\build.ps1 -SkipLibraryInstall v2.0.3-18-gf20ac43 with C1 edits. First attempt passed, 569.42 s compile, 571.93 s total. No compiler warnings. Versus D2/D3 sketch 2,192,422 (+9,588), application 2,192,576 (+9,600), OTA free 2,526,016 (−9,600), static 123,736 (+8), compiler remaining 203,944 (−8). Merged 16,777,216 and assets 932,532 (76) unchanged. Crash checker and package checks passed. Extended MSVC tests passed for date transitions, bounds, failed replacement, corrupt-copy recovery, real parser and CRUD with simulated transport, replay, origin and lockout. node tools/check_agenda.js passed with simulated DOM and fetch. Neither proves device behavior. SHA-256 below.

- firmware.ino.bin 2e8cf94b44ea8edc1c08ac81364a5ec21a7ee1ac84cb7560fa4ef46743161523
- phosphor-full.bin d074532a092ff75981438794c036937027c6c74ae5cc5cfcbe75628ac53f83d7
- assets.bin 7f3013898841b806d037bbc1c08fd9d46e0ea4711b5174dffd961aaa48f6330b

## 23. C2 first-device candidate — 2026-12-14

C1 f21d89c. Agenda.cpp and AgendaData.h use the shared 640 × 172 VFD canvas, bounded previous/next and an explicit Edit tap. Current minute retained. The net.cpp/h SNTP callback marks the system UTC clock synchronized for this boot. Filtering continues offline after sync. After offline reboot the local RTC can be build-seeded or reflect another offset, so show all rows with CLOCK UNVERIFIED until a new sync. Browser lists all records. No extra tasks or canvas. One atomic flag, selection and small transient text buffers. Reuse section 22 PSRAM. See AGENDA.md for limits. Do not use real private data. No release decision.

Windows PowerShell 5.1 .\build.ps1 -SkipLibraryInstall v2.0.3-20-gf21d89c identifies pre-commit C1 plus these C2 changes. Compile 568.64 s, total 571.06 s. Four successful builds across D1, D2/D3, C1 and C2, zero failed firmware attempts, no compiler warnings. All below application, static and asset soft thresholds.

| Bytes | C2 | Change vs C1 | Change vs B3 |
|---|---:|---:|---:|
| Sketch | 2,193,442 | +1,020 | +10,996 |
| Application | 2,193,584 | +1,008 | +10,992 |
| OTA remaining | 2,525,008 | −1,008 | −10,992 |
| Static RAM | 123,736 | 0 | +8 |
| Compiler remaining | 203,944 | 0 | −8 |
| Assets (76) | 932,532 | 0 | 0 |
| Full image | 16,777,216 | 0 | 0 |

Mandatory crash gate, separate python tools/check_crash_privacy.py, final nm/objdump checks and python tools/check_artifacts.py passed. Seven Python checks, MSVC host tests including minute cutoff, simulated JS editor and diff checks passed. See section 20 for compiler log tests. SHA-256 below.

- firmware.ino.bin 40869fc1d8e8f28f6952f7695a440a966536ce4c01f32280a3c156fc55945a81
- phosphor-full.bin 63f803221f9947a5b0a416a43e8ff5a68fbfe3fd1aba6ed0ba5ffc22d4cc4b1a
- assets.bin 405408dac96c8b45f27dbcbad62136276d2de1ba39c2e72972df58c60e3cb1d9

Next use HARDWARE_ARRIVAL.md and PHYSICAL_TEST_PLAN.md. Confirm arrival and obtain deployment approval first. No hardware evidence yet for startup, privacy, RTC, SNTP, storage safety, Wi-Fi, display, battery, sound, USB, OTA, crash behavior or runtime margins. Resolve the credential release decision, admin authorization and physical gates before release. Local commits only.

## 24. Post-review fixes — 14 December 2026

Scope approved for H1–H3, M1, M2, M4 and L1–L2. M3 (stale row index) remains outside this pass. See [AGENDA.md](AGENDA.md) and [PHYSICAL_TEST_PLAN.md](PHYSICAL_TEST_PLAN.md).

- H1/H2. The first Agenda save commits an empty baseline then a populated generation. A lone surviving generation can include deleted records. Require a physical hold on each opening before revealing it or enabling editing. Swipe out to cancel. A subsequent save restores redundancy. Both files absent still means empty. A complete unsupported version header blocks opening and writing even for different file sizes.
- H3. Verify settings before persisting fsmove/done. Prefer valid destination data on retry. Stage, sync, compare, rename and verify migrated bytes before marking success. No delete-before-rename or automatic format on failure. Previously set markers remain authoritative. Missing source or unsuccessful migration can retry on boot.
- M1/M2. Accept commands only after station startup. Replay pending profile erase before validating the enabled flag, then fail closed on invalid state. Explicit reset stays available.
- M4. Hide records immediately on End session. Queue logout behind pending work and use the updated token. Revoke before acknowledging with HTTP 204. A lost response or browser timeout leaves closure unconfirmed. End editing on the device.
- L1. One compiler log per checkout, 4 MiB total across active and retained paths. Rename it in place and reuse it after interruption. An exclusive handle serializes builds. The ignored empty lock file can remain after exit. No deletion of old anonymous system temp files of uncertain ownership.
- L2. Seven Python checks, MSVC production-code host tests, Node browser simulation and Windows PowerShell 5.1 compiler log tests passed. Added lone-copy deletion recovery, incompatible sizes, migration mount/rename/marker failures and retry, station startup failure, damaged enabled flag during erase, logout during pending work and missing acknowledgement, interrupted log reuse and exclusive access. Initial lock cleanup test failed with DeleteOnClose. Switched to handle lifetime with a persistent empty file and reran successfully.

Source estimates only. Same three 912-byte Agenda books within the existing session allocation, additional state flags, no new task or framebuffer. Settings comparison uses a 256-byte stack buffer and transient file strings bounded at 32 KiB each. Compiler log changes are host only. Measure heap, PSRAM, task stacks and filesystem headroom on hardware.

One Windows PowerShell 5.1 build with `.\build.ps1 -SkipLibraryInstall` on christmas-2026 at 4ce0aa3 plus the review changes before commit. ID v2.0.3-21-g4ce0aa3. Compiler exit 0, no compiler warnings observed. Compile 579.49 s, total 582.07 s. Sizes in bytes.

| Metric | Post-review | Change from section 23 |
|---|---:|---:|
| Sketch | 2,194,562 | +1,120 |
| Application | 2,194,704 | +1,120 |
| OTA remaining | 2,523,888 | −1,120 |
| Static RAM | 123,736 | 0 |
| Compiler remaining | 203,944 | 0 |
| Assets (76) | 932,532 | 0 |
| Full image | 16,777,216 | 0 |

Build crash gate, separate check_crash_privacy.py and check_artifacts.py passed. Xtensa nm and objdump confirmed the private panic handler registration and ordinary NVS initialization. No linked SDK dump writers. Development only. SHA-256 for this build follows.

- firmware.ino.bin 074ba95f90ff0502a0afe8516f734d4ccd2f867bec175e6690c442aa47832c82
- phosphor-full.bin 04eb312e19d9e79dc73719e84fa8259d4a31592669b4776964b8180e3d4af080
- assets.bin 8e0cb157e3658c73d098bcab80781bb55a002c0e0ffb1e304eaf9d0d763fc861

Next follow HARDWARE_ARRIVAL.md after arrival confirmation and separate authorization. Section 23 physical and release gates still apply, including credential storage and admin authorization. No hardware operations or push.

## 25. Approved design direction and next-session backlog — 2026-12-14

Planning record following the post-review candidate and consolidated diff discussion. These are new requirements and proposed implementation choices, not completed milestones or verified hardware capabilities. Section 24 remains the last compile-validated candidate (`0cabf28`, developer-reported local commit); check actual HEAD and remote status. Preserve its artifacts and hashes before rebuilding. Retain `f20ac43` as the existing pre-Agenda fallback; a current-source `PHOSPHOR_NO_AGENDA` build may preserve newer fixes but must be separately validated. Hardware arrival, initial baseline testing and all existing release gates remain outstanding. Prioritize the device requiring shipment to Belgium.

### E1 — Dedicated encrypted NVS feasibility and layout (highest priority)

The developer prefers repurposing the existing unused 64 KiB core dump partition at `0xFF0000` for a dedicated encrypted NVS partition (proposed label `secure_nvs`, data/NVS subtype). This narrowly scoped layout change is approved for investigation and implementation only if the evidence supports it. Preserve all other offsets and sizes, both OTA slots, assets and ordinary shared NVS. Do not encrypt the default Arduino NVS partition, enable full flash encryption or Secure Boot in this pass.

- Audit pinned Arduino ESP32 3.3.12 / IDF 5.5.5 headers, archives, initialization order, bootloader, partition discovery, panic paths and artifact tooling. Determine whether HMAC-derived NVS keys can be obtained from an already provisioned, protected device-specific HMAC_UP key without invoking generation. Investigate explicit secure initialization of the named partition (`nvs_flash_secure_init_partition` or the supported equivalent). API presence alone does not establish feasibility. See sections 12, 19, 24 and CREDENTIAL_RECOVERY.md.
- Verify that no bootloader, SDK, panic or recovery path can interpret or overwrite the former dump region as a core dump. Preserve the existing crash privacy safeguards and strengthen the ELF/map and partition artifact checks where appropriate. Do not remove the dump safeguards merely because the partition subtype changes.
- Measure/estimate actual NVS usable entries, page reserve, blob overhead, garbage collection, replacement and worst-case migration capacity; 64 KiB is gross capacity, not payload. Preserve ordinary settings namespaces and other internal files. Update build and deployment documentation if layout changes; explicitly distinguish partition-table installation from app-only OTA.
- Document compatibility with older firmware, old merged images (including padding across the flash), factory firmware, USB recovery and OTA. Do not allow a downgrade or stale deployment artifact to silently corrupt the new store or resume plaintext credential storage. No partition-table flashing, whole-chip erase, raw dump of personal data or destructive migration without separate approval.
- If the pinned SDK cannot support safe read/derive-only operation, stop that implementation path, document exact evidence and alternatives, and continue independent SD work. Do not modify the global SDK installation or introduce a weaker software-key workaround.

### E2 — Protected Wi-Fi profiles and provisioning/recovery

Mandatory protected data: Wi-Fi passwords and profiles (up to 16, including policy metadata). Reserve capacity for future OTA authentication secrets, but do not implement or enable OTA authentication merely as part of this milestone. Use separate namespaces for distinct private data. Reuse ProfileStore and the centralized Station owner; preserve transactional connection validation, rollback, migration verification, typed error handling, durable erase intent, factory reset and offline startup.

- Use a unique protected key per device, never a shared key, hardcoded secret or key stored beside ciphertext. No automatic eFuse burning, key generation, read-protection changes or irreversible provisioning in ordinary firmware, startup, flashing or OTA. Prepare a separate documented provisioning procedure with read-only preflight, explicit user approval, designated test device, key-purpose checks and verification; never execute irreversible steps autonomously.
- A protected build must fail closed if the secure partition/key/backend is absent, invalid or unusable. Keep `PHOSPHOR_REQUIRE_PROTECTED_NVS` or an equally explicit enforced build contract; development-only ordinary NVS must remain clearly distinguishable and must not silently become the protected build's fallback. Local non-network functions should remain available on a storage fault. Preserve explicit physical recovery.
- Prefer clean initialization before real credentials exist. If migrating existing development records, verify encrypted copies before removing plaintext sources, account for stale pages and legacy driver storage, document limits of logical deletion, and do not silently migrate or erase unrelated NVS data. Never claim secure deletion merely because a logical key was deleted.
- Maintain RAM-only Wi-Fi driver storage and secret-free diagnostics. Verify no independent plaintext copies from Wi-Fi, USB Improv, portal, crash data or logs. Hardware-backed NVS protects at-rest data from straightforward offline flash extraction, not arbitrary replacement firmware with access to the hardware key. It does not secure HTTP transport.
- Host tests: missing/wrong key or partition, initialization failure, capacity exhaustion, interrupted writes/migration/erase, retry, downgrade and namespace isolation. Physical tests: read-only eFuse preflight; approved provisioning only; reboot/OTA/recovery; encrypted raw storage checks using disposable credentials only after physical crash privacy is validated. Do not use actual recipient credentials before release approval.

### E3 — Encrypted Agenda persistence (conditional)

If E1/E2 demonstrate sufficient capacity and reliability, move the existing Agenda records into the dedicated protected partition under a separate namespace. The two current 912-byte generations total 1,824 bytes of payload before metadata and temporary replacement overhead. Wi-Fi reliability and capacity take precedence. Retain two-generation recovery, schema/version rejection, integrity validation, physical consent for recovered records, deletion semantics, session authorization and clock behavior. Assess whether the staging/commit model needs adaptation to NVS; do not assume FAT/LittleFS rename semantics apply. Preserve appointment-only erase independent of profile erase. Avoid plaintext duplicates and document old-file migration and remanence. If infeasible, retain existing development Agenda behavior with explicit plaintext limitation and release decision, or use the validated appointment-free fallback. Trusted-LAN HTTP remains a separate limitation.

### S1 — Centralized SD lifecycle and safe eject (high priority)

Extend `MediaCard.cpp/h`, `LocalPlayer.cpp/h` and the existing Radio task ownership model, rather than introducing competing filesystem owners. Current implementation uses IDF FAT VFS and Arduino FS wrapper at `/music`, not necessarily Arduino `SD_MMC.end()`; use the matching teardown API for the actual mount. Preserve V2-only support, one-bit SDMMC pins and existing decoder ownership. The V2 schematic has no usable independent card-detect input (section 15); do not invent one.

- Expose the same storage controls from the MD-349 storage symbol and Settings. Provide explicit Eject SD card and Mount card/remount actions, with visible progress, errors and confirmation. Proposed lifecycle: unmounted, mounting, ready, ejecting, safe-to-remove, error. Distinguish intentional eject from absent card.
- On eject, reject new SD operations, request cooperative cancellation/quiescence from every consumer, stop active or paused local playback gracefully, close decoder and directory/index handles, finish or safely abandon pending transactions, flush/close writes, release references, then unmount. Confirm safe removal only after successful teardown. Do not kill shared FreeRTOS tasks, stop unrelated internet radio, or force unmount beneath active handles. Fade-out is optional if it does not complicate ownership or reliability.
- On timeout/failure, present a truthful error and recoverable state, never a false safe-to-remove message. Suppress automatic remount/probing that would re-open the card after deliberate eject until explicit mount request. No automatic playback on remount. Unexpected physical removal still needs bounded error recovery, including during paused playback, directory scans and index writes.
- Design the consumer contract so future screensavers/games/apps can release their SD resources without changing ownership rules. No extension runtime in this milestone. Keep built-in functions usable without a card.
- Test eject during play/pause, scan, write and idle; concurrent requests, stale handles/card swaps, failed unmount, mount failure, repeat cycles, card removal, no remount after eject, and radio handover. Update UI hit geometry and host regression tests; measure teardown and real SD behavior on hardware.

### S2 — Nested music folders and persistent media library (high priority, after S1)

A 32 GB microSD card is the intended initial media capacity. Users should be able to copy ordinary audio files directly to its root, Music directory or arbitrary nested artist/album folders without a companion application, proprietary synchronization service or enforced naming convention. Current root-only 128-track browser is a fallback, not the desired final limit. Preserve MP3, ADTS AAC, unprotected AAC/M4A and supported PCM WAV, existing decoder exclusions and mono VFD playback display. No new audio engine.

- Add bounded, cooperative directory traversal with configurable/justified depth, path-byte, directory-entry, file-count, time-slice and memory limits; support long paths within documented bounds and show skipped/limited counts rather than silently truncating. Skip hidden/system entries and reserved Phosphor extension/index directories; never follow paths outside the mounted volume. Use deterministic folder/track ordering (track-number prefixes where appropriate). Do not require ID3 tags for playback.
- Provide on-demand paged folder browsing independently of the library, including read-only cards and failed/missing/corrupt index. Avoid a full scan on every boot or player launch. Preserve responsive built-in UI and bounded watchdog/decoder/network work. Prefer stopping local playback during library mutation initially if safe concurrency cannot be established.
- Store a persistent, portable, versioned library index on the card, e.g. `/Phosphor/Library/music.idx` relative to the card root (not the ESP VFS mount path). The audio files are authoritative; the index is a rebuildable cache. No device-specific binding, credentials or appointments in the index. Do not persist the index to internal flash. Proposed initial target 10,000 indexed tracks, subject to measured resource and performance evidence. A hypothetical 512 bytes/record gives about 4.88 MiB for 10,000 tracks; this is a sizing estimate, not a required record size. Stream/page records from SD and use bounded PSRAM caching, never allocate the entire library or an unbounded sort table.
- Minimum record: normalized card-relative path, display filename, format, size and modification timestamp when available. Optional bounded metadata: title, artist, album, track number, duration and bitrate. Use filename/folder fallback and defer expensive metadata parsers if needed. Validate UTF-8/path handling, display clipping and unsupported glyphs independently. Reject invalid or oversized records and indexes before allocation/seek; account for malicious or malformed SD content.
- On first player use without a library, offer an explicit create/scan action (cancel and browse folders remain available). Display scan progress, folder/track counts and cancellation. Reopen an existing valid index without rescanning all audio. Provide explicit Update library (discover additions, removals and changed files using path/size/timestamp; reuse unchanged metadata where safe) and Rebuild library (full scan) plus storage capacity/free space and track count. Timestamps are only a heuristic; handle unreliable FAT timestamps and stale/missing indexed tracks gracefully.
- SD writes are a new authorized capability limited to project-owned index files/directories in this milestone; existing audio files must never be modified, deleted or reformatted. Stage updates in bounded temporary files, sync, validate version/length/count/checksum, then publish using a recoverable FAT-compatible protocol. Do not assume rename/replace or fsync alone is atomic under power loss. Keep old valid index available until replacement is verified; bound number and total size of index/staging/recovery files and require sufficient free space. On cancel, failure, full/read-only card, removal or reboot, recover valid old index or offer rebuild. Never format a card automatically.
- Integrate library operations with S1 eject barrier, card-generation identity and owner coordination so an old handle or scan cannot affect a replacement card. No app UI direct filesystem operations. Verify large directories, nested folders, zero tracks, 128+ tracks, proposed 10,000-track limit, long/malformed paths, stale entries, unsupported files, corrupt/incompatible index, canceled/failed update, full/read-only cards and interrupted publication. Simulate I/O faults in host tests; measure actual SD throughput, scan time, memory, UI responsiveness and concurrent audio on hardware.

### S3 — Playback/navigation improvements (conditional)

Prioritize sequential playback with automatic next-track on valid EOF, folder and all-track navigation, preserving user stop, pause, ejection and radio ownership semantics. Shuffle all/folder and repeat track/folder are desirable if time and memory permit; avoid unbounded shuffle tables and retry loops on invalid media. Artist/album browsing and bounded tag metadata are secondary to the reliable index and folder browser. Retain the distinct retro MD-349 playback face. Playlists, recently-added views and album artwork can wait. Do not add FLAC/Opus/Vorbis or additional decoders in this pass.

### X — Future SD extension architecture (post-Christmas; design direction only)

The SD card should eventually support user-installable content without firmware reflashing: `/Phosphor/Screensavers/`, `/Phosphor/Apps/`, `/Phosphor/Games/`, and potentially `/Phosphor/Playlists/`. Start with versioned manifests and data-driven images, sprites, animations, clock faces, configurable dashboards, digital pets and game levels using the built-in renderer/lifecycle. Later investigate a small restricted scripting interpreter or VM (Lua, Berry or other measured candidate) for applications and mini-games. No interpreter, native loader or package engine is authorized for the current session. No arbitrary native executable loading; treat SD content as untrusted. Future extensions require explicit capability boundaries, bounded execution/memory/storage quotas, validated assets, cooperative termination and safe eject participation. Default deny access to Wi-Fi credentials, appointments, other private data, arbitrary filesystem paths, network, raw flash, eFuses and firmware modification. Keep offline-first, no account/cloud requirement.

### Next-session execution order and budget

| Milestone | Priority | Gate |
|---|---|---|
| Baseline hardware arrival | First when available | Confirm arrival and obtain deployment approval; section 24 candidate first, before introducing additional variables |
| E1 | Highest software priority | Evidence-based layout and pinned SDK feasibility |
| E2 | Mandatory release goal | Protected profile backend and documented provisioning/recovery; hardware approval separately |
| S1 | High | Safe eject/remount and owner lifecycle |
| S2 | High, time permitting | Nested folders, persistent index, update/rebuild, read-only fallback |
| E3 | Conditional | Only after credential capacity/protection are established |
| S3 | Optional | Sequential playback first; remaining modes if budget permits |
| X | Deferred | Document only |

Read AGENTS.md, CODEX.md, current DEVNOTES, HARDWARE_ARRIVAL.md, PHYSICAL_TEST_PLAN.md, CREDENTIAL_RECOVERY.md and AGENDA.md before acting. Verify checkout/HEAD and local modifications; do not repeat already completed audits. Keep the existing known-good compile candidate available. Implement independent reversible commits, preserve established UI/audio/network architecture, pinned toolchain and resource budgets. No push by Codex. No hardware operations without explicit authorization, no irreversible operations without separate specific approval. If hardware arrives during software work, preserve a clean checkpoint and prioritize baseline validation over feature expansion.

Aim to complete feasible work in one five-hour usage window without exhausting it; target at least 10% remaining for review/handoff where possible, minimum 5% reserve. Usage percentages are not reliably observable from every environment; do not pretend otherwise. Group compatible changes into sensible boundary builds rather than rebuilding after every minor edit (recent native builds take roughly 9–11 minutes). Run focused host tests early, then all applicable regression suites, independent review, targeted fixes and a final native build with crash-privacy and artifact verification. Preserve 4 MiB combined project compiler-log cap. Record exact commits, results, warnings, hashes, measured/estimated resources, unresolved findings, and updated physical test/handoff procedures. Stop optional milestones before risking incomplete commits or losing the handoff. If blocked by encryption feasibility, document it and continue S1/S2 independently. Do not sacrifice a stable Christmas build for optional functionality. No real credentials or private appointment records until release gates are satisfied.

## 26. E1 and E2 — 15 December 2026

Started clean at aad1770708537c07f3e1c1063b413a2c379a2bcc (tracking origin/christmas-2026). Only DEVNOTES changed since 0cabf28. Verified section 24 hashes and archived the binaries, map, ELF, source archive, provenance and SHA256SUMS at .git/section24-0cabf28. Keep that old-layout candidate first for authorized testing on clean hardware.

Replaced only coredump with secure_nvs. See CREDENTIAL_RECOVERY.md for archive inspection, direct HMAC domains, lock checks, enrollment, recovery limitations and capacity. ProfileStore uses one named encrypted namespace when required. Development remains explicit in the Windows build output. Windows deployment temporarily blocked for layout review. No provider registration, generation, automatic conversion or provisioning. The separate enrollment utility, flash inspection and approval are outstanding. E3 deferred because reliable enrollment and recovery are unproven. Agenda stays development-only.

Windows PowerShell 5.1 build -SkipLibraryInstall -ProtectedKey 0 -Clean (partition and flag change), v2.0.3-23-gaad1770 plus changes, Agenda enabled. Compile 593.22 s, total 595.84 s, no compiler warnings. Sketch 2,198,082 (+3,520), app 2,198,224 (+3,520), OTA free 2,520,368, static RAM 123,976 (+240), compiler remainder 203,704. Assets 932,532 (76), merged 16,777,216. Derivation material 128 B transient plus driver config, NVS object/cache and crypto context heap unmeasured. Python regression, MSVC both modes, Node, compiler log, diff, crash map, storage ELF and artifact checks passed. SHA-256 follows.

- app 23505733f627086d8a36834337a82e86587d1edd7ec3507e104f8c43e8d02b24
- full 48e53e6f1d925b50eca8731afe218e63744483cb81509d44bdee5d3c71302ba3
- assets ce7e343cc3e19449ee035f0d373c394bba8c888423361dd609002938f85f6da6

No hardware, push or release. Next group S1/S2. Test the actual driver, protected storage, crash handling, rollback, migration refusal and runtime margins before real data.

## 27. S1 source checkpoint — 15 December 2026

After 266db37, Radio services a serialized SD command even when streaming. LocalPlayer alone stops its decoder, including paused files, before MediaCard closes traversal handles, detaches the wrapper and calls esp_vfs_fat_sdcard_unmount. Generation checks discard stale commands. Deliberate eject suppresses probing and reopen until mount. An uncertain teardown latches an error requiring restart. Two-tap confirmation shared between MD-349 and Settings. No new task or queue. Existing Python and MSVC regression suites passed. Source checkpoint only, combined S1/S2 build, full media tests and physical timing still pending.

## 28. S2 source checkpoint — 15 December 2026

S1 commit 06bb8a8. MediaCard now owns iterative FAT traversal and two bounded library slots using the mounted drive. MusicIndex.h defines record validation and natural prefix ordering. LocalPlayer and MD-349 add page, folder and library controls. One PSRAM catalog capped at 32 KiB. No new task. Host tests passed for a 10,000-track index, nested pagination, erase and teardown faults, stale metadata, read-only/full media, generation swaps, interrupted staging and fallback. Corrected the stale-row fixture and excluded per-record CRC fields from the rolling checksum after a change detection test. Compilation grouped with playback and review below. Real FAT, audio and UI remain unverified.

## 29. S3 and first integrated build — 15 December 2026

S2 commit e69ac19. Qualified local EOF in the existing vendored engine, added page-spanning sequence, repeat one and scope, and bounded shuffle. See MEDIA_LIBRARY.md. New media host cases cover handoff, explicit stop, error, repeat, shuffle, active write failure and malformed media. Host and geometry checks pass. No changes to codecs or decoder selection.

Windows PowerShell 5.1 -SkipLibraryInstall, Agenda development, v2.0.3-26-ge69ac19 plus S3. Compile 558.47 s, total 560.78 s, no compiler warnings. Sketch 2,204,738, app 2,204,880 (+10,176 from section 24), OTA remaining 2,513,712, static 123,992 (+256), compiler remainder 203,688. Assets 932,532 (76), merged 16,777,216. Xtensa debug type sizes 22,080 B Catalog and 308 B View. Crash, storage ELF and artifact checks passed. Intermediate outputs superseded by review builds.

- app c36779d008d96cba0d63cd5dab0ea80cec044ee40b2a822caff948f520384de2
- full 26c21fea214794ddf14705f042a25c78a72627ea71ea5c99894b5ac320f1f6c6
- assets b2c00266da79508bc33156e79ea84fa66da4669cb3a81da6370399d1d4105b25

Physical audio, storage, power loss and runtime measurements remain open. Next apply separate review findings and reverify both configurations.

## 30. Review corrections — 15 December 2026

Compared all implementation paths against aad1770 separately after the first tests. S3 checkpoint 454c15a. Development now refuses any HMAC_UP purpose even if the enrollment namespace was lost. Station suppresses partial profile publication, requests radio shutdown on startup storage faults and rejects reset on an unopened backend. Block synthetic MD-349 taps because they can authorize FAT writes or eject. Keep pending app reopen when closing without radio takeover. Show delayed teardown at ten seconds without forcing release, refresh the Settings SD panel, prefer a free staging slot to a foreign file, and prevent failed index paging from auto-starting a root track. MSVC and Python passed after corrections. Final builds follow this local source checkpoint.

## 31. Final integration results — 15 December 2026

Firmware ends at aa5d251586b77bb748dd408b91d459592d3e7f94, correcting 454c15a. See [standalone report](Phosphor_Codex_Day3_Final_Integration_Report.md) and [media guide](MEDIA_LIBRARY.md) for all checkpoints, mode selection, tests, limitations and physical gates. No push or device operations. Both final Windows PowerShell 5.1 builds include Agenda, ID v2.0.3-28-gaa5d251. No compiler warnings observed. Final bootloader pin matches the section 24 binary. No new appointment-free build.

- Development .\build.ps1 -SkipLibraryInstall, 560.42 s compile, 562.85 s total. Archive .git/development-aa5d251.
- Protected same command with -ProtectedKey 0, 557.46 s compile, 559.77 s total. Archive .git/protected-aa5d251 and active build. Test block choice only. Separate clean enrollment required, with no automatic provisioning or import.

Bytes with deltas against section 24

| Metric | Section 24 | Development | Protected |
|---|---:|---:|---:|
| Sketch | 2,194,562 | 2,205,726 (+11,164) | 2,208,546 (+13,984) |
| Application | 2,194,704 | 2,205,872 (+11,168) | 2,208,688 (+13,984) |
| OTA free | 2,523,888 | 2,512,720 (-11,168) | 2,509,904 (-13,984) |
| Static RAM | 123,736 | 124,240 (+504) | 124,240 (+504) |
| Compiler remainder | 203,944 | 203,440 (-504) | 203,440 (-504) |
| Assets (76) | 932,532 | 932,532 (0) | 932,532 (0) |
| Merged image | 16,777,216 | 16,777,216 (0) | 16,777,216 (0) |

The compiler remainder is a static estimate. The compiled Catalog type measures 22,080 bytes, one PSRAM allocation on player open versus the previous 20,608-byte track array. The compiled View measures 308 bytes, with two static copies plus snapshots. No new task, decoder, framebuffer or unbounded queue. Temporary HMAC material is 128 bytes before other locals and SDK internals. Verify real internal free/minimum/largest heap, DMA free/largest, PSRAM, 8 KiB Radio task stack, Wi-Fi task stack, crypto and filesystem allocations, decoder buffers and release under stress. The OTA and asset thresholds remain satisfied. No runtime headroom claim.

### SHA-256

| Output | SHA-256 |
|---|---|
| Development firmware.ino.bin | `f47f4637e60fa1e9fb7ac95b640395c9f3ddf179a23d1d5275e40dab73ead095` |
| Development phosphor-full.bin | `5286a1e4a977da33d61513100d75d3fa4f29d5d5c86b36e25446db046cfcbd59` |
| Protected firmware.ino.bin | `b9fc751d80d073ad008ad006237ac2ed3f4094cf56721e6c272f5f46b24db117` |
| Protected phosphor-full.bin | `e92fd909c414c166aba76d172ce29f801fb06802a66c36912908883c82887562` |
| Both assets.bin | `3a21dc3d02d857a8613fda70446d290be35d3e28e51b71793fb0b074a2cdd9a6` |
| Both firmware.ino.partitions.bin | `37a892ce917cc09c676a2fe235f5cbe09ef7ced3eea2d8e8bfa922a49f54ee13` |
| Both firmware.ino.bootloader.bin | `84bb365666003b051f564d04380d0cf5d9d85c420ddafe9fc863071b49e49bfc` |

All seven Python regression groups, native MSVC development/protected and media harnesses, Node editor, PowerShell compiler log, diff, crash map, storage ELF and artifact checks passed. Physical validation, enrollment utility and procedure approval, admin/OTA authentication, private Agenda handling and runtime resource evidence remain open. No release approval. Use the archived section 24 firmware first after explicit permission on clean hardware.

## 32. External review corrections — 15 December 2026

The correction started at 62b9fa8d8ba3f4a994ed614cac2eb83e9368c1cd on christmas-2026. All six earlier commits and archives remain intact. Source commit 4d42d7e8cf6ad2b4808f1f50630c90aaf58d7f01, git version v2.0.3-30-g4d42d7e, both modes with Agenda. The untracked developer review diff was excluded.

| Finding | Evidence and correction |
|---|---|
| R1 | The production comparator failed transitivity across parents. Numeric comparison put /z/2.mp3 before /a/10.mp3, but full-path lexical comparisons put /a/10.mp3 before /m/x.mp3 and /m/x.mp3 before /z/2.mp3. Compare leaf names consistently and break ties with the full path. Same-folder ordering stays intact. Tested pair signs, equality, triples, leading zeros, case, UTF-8, directories and a complete 156-entry forward/reverse walk. No library sorting change. |
| R2 | A one-record shuffle page broke surrounding navigation. The owner now samples, counts predecessors while retaining the nearest 64, then restores the selected page. At most three cooperative folder passes per draw. With 10,000 synthetic tracks the test restored track 9977 at zero-based page 155, row 57, checked PREV/NEXT and advanced to 9978 after switching to sequence. |
| R3 | UI and owner check availability before transport changes. Tests cover first/last page, root, active library, playing, paused and rejected navigation during pending EOF. Accepted asynchronous I/O may still fail and use existing recovery. |
| R4 | MP3 reports -1 for recoverable frame errors and -100 for stop. AAC returns negative FAAD errors. Audio::decodeError resets AAC on -21 and otherwise seeks sync for nonterminal errors. A later successful decode must consume bytes and produce samples to restore eligibility. Terminal failure remains latched until the next file. Tested the production EOF predicate with recovery, zero progress, stalls, partial input, read errors and recognized versus invalid 128-byte tails. Simulated stop, eject and radio takeover. No guarantee of detecting truncation exactly on a valid frame boundary. |
| R5 | Free-space cache was refreshed only before mutation or on open. The Radio owner refreshes dirty capacity after close and verification or fallback. Simulated allocation changes, cancellation, full media and repeated reads with no UI filesystem calls. |
| R6 | After secure initialization, namespace/schema failure formerly left the mount active. Publish only a validated writable handle. Close the probe and attempt named deinitialization on failure. Tests cover both open failures, wrong and absent schema and failed cleanup. Station stays offline until reboot and revalidation, with no reset of an unopened store. No erase, repair, generation or plaintext fallback. XTS provides confidentiality without authentication. Earlier plaintext may remain in flash. See [recovery boundaries](CREDENTIAL_RECOVERY.md). |

A separate focused diff review checked page cursor bounds, cancellation, selection during EOF, file identity, namespace lifetime and cleanup failure. Added a predecessor bound, rechecked path, size and time after shuffle, and blocked empty-page navigation. Repeated the MSVC tests after these changes. No new task, filesystem owner, runtime sorting table or decoder. The additional record and counters are in the bounded PSRAM catalog. Device scan latency, decoder recovery with real files, FAT accounting and NVS behavior still require physical validation.

Windows PowerShell 5.1 with the pinned Day 3 tools, no clean rebuild or deployment target. Passed seven Python regression groups, native MSVC development/protected and media tests, Node Agenda simulation, compiler-log retention test and git diff --check. Both builds passed check_crash_privacy.py, check_storage_elf.py and check_artifacts.py. Git line-ending advisories are separate from compiler diagnostics. The development build intentionally warns of plaintext storage. Exact validation commands are in the Day 3 report.

### Corrected Windows builds

| Configuration and command | Compile | Total | Archive |
|---|---:|---:|---|
| Protected `.\build.ps1 -SkipLibraryInstall -ProtectedKey 0` | 568.87 s | 571.37 s | .git/protected-4d42d7e |
| Development `.\build.ps1 -SkipLibraryInstall` | 605.36 s | 607.72 s | .git/development-4d42d7e and active build |

Bytes with deltas against each corresponding aa5d251 build. No compiler warnings observed. The active build uses ordinary plaintext profiles. Block 0 remains a compile-test choice only.

| Metric | Development | Protected |
|---|---:|---:|
| Sketch | 2,206,966 (+1,240) | 2,210,306 (+1,760) |
| Application | 2,207,120 (+1,248) | 2,210,448 (+1,760) |
| OTA remaining | 2,511,472 (-1,248) | 2,508,144 (-1,760) |
| Static RAM | 124,248 (+8) | 124,248 (+8) |
| Compiler remainder | 203,432 (-8) | 203,432 (-8) |
| Assets | 932,532 (0) | 932,532 (0) |
| Full image | 16,777,216 (0) | 16,777,216 (0) |

Protected ELF inspection confirmed both named secure initialization and named deinitialization. Xtensa debug type sizes are 22,344 bytes for Catalog (+264, PSRAM) and 312 for View (+4 per copy). Runtime heap, DMA and stack margins remain unmeasured.

| Corrected output | SHA-256 |
|---|---|
| Development firmware.ino.bin | `ed8698517bff8f97b8e319bc10873346de227672c5eb1cc028f8347585333cd6` |
| Development phosphor-full.bin | `533bbe195291eefbe48d17d19deada74cb4b0352cf2ec56c7f76243ae7f7c21f` |
| Protected firmware.ino.bin | `357d3fa2913331376df1ecda98d809fe922acaa4f789605d3cda4f242cf26b9b` |
| Protected phosphor-full.bin | `a6ab29388815dbf1009882d6b844707eec95f61a38d3cc5bad554140dd5cd163` |
| Both assets.bin | `2f2bf1b6ff4eb71e53026e84f0ee0343dfebcf046717fdb21072772eb80e52c4` |
| Both partition tables | `37a892ce917cc09c676a2fe235f5cbe09ef7ced3eea2d8e8bfa922a49f54ee13` |
| Both bootloaders | `84bb365666003b051f564d04380d0cf5d9d85c420ddafe9fc863071b49e49bfc` |

Both new archives include SHA256SUMS, build metadata, ELF, map, source and binaries. No push, device operation or provisioning. The prior section 24 baseline remains first for authorized testing. Protected enrollment, recovery, physical validation and release approval remain outstanding.


## 33. First physical deployment, functional acceptance and Christmas handoff — 15 December 2026

Evidence: developer-reported console output, direct device observations and interactive tests during the hardware-arrival session. This is a basic functional acceptance record for one unit, not a complete execution of PHYSICAL_TEST_PLAN.md or independent security certification. No firmware source changes or recompilation were required during the physical session.

### 33.1 Source and deployment provenance

- Branch `christmas-2026`; source commit `4d42d7e8cf6ad2b4808f1f50630c90aaf58d7f01`, version `v2.0.3-30-g4d42d7e`. The developer reported pushing eight commits from `aad1770` through documentation HEAD `2f20397` to `origin` (CallexSC/phosphor); working tree clean before push. Remote state not independently rechecked.
- First physical unit Wavy01 (blue Case A), ESP32-S3 rev 0.2, 16 MiB flash, 8 MiB PSRAM, USB Serial/JTAG COM4 on the Windows workstation. Read-only inspection reported secure boot and full flash encryption disabled and six empty/USER eFuse key purposes. No eFuse programming performed. Device-specific identifiers and local backup paths are intentionally omitted from repository-facing notes.
- Two independent complete 16 MiB factory reads matched SHA-256 `10AE9EB99CD53F2209794FEDDBD579FA1269874139114334E10F05CAD0591EBD`. Retain privately, together with the original checksum.
- Installed the archived section 24 `0cabf28` candidate first, merged firmware plus separate assets. First boot, display, touch, Wi-Fi discovery and Agenda screen worked. Root-only music discovery did not find the nested collection, as expected for that checkpoint. Two complete reads of the installed checkpoint matched SHA-256 `96F7F7308D696505882A0AE4593F8428EDEA36D4E9F87495CAD073E7BF3D62A2`. Preserve this recovery checkpoint privately.
- Subsequently installed the corrected **development** archive `.git/development-4d42d7e` after matching artifact hashes against section 32. Used explicit esptool writes at `0x0` (merged image, DIO, 80 MHz, 16 MB) and `0x910000` (assets); both verified, followed by physical RESET. First boot succeeded. Protected archive was not installed. These observations do not validate OTA or automatic deployment scripts; retain the documented deployment restrictions.

### 33.2 Basic physical test results

| Area | Observed result / scope |
|---|---|
| Boot and UI | Both checkpoint images booted on first attempt; display and touchscreen functional. Corrected image also booted offline after explicit reboot with saved test Wi-Fi profile removed. |
| Network | Discovery, connection to test guest WLAN and ordinary reboot persistence observed. Internet radio played successfully. Saved test profile subsequently deleted. Full provisioning, failover, rollback and portal/Improv security matrix not executed. |
| Clock | Initial displayed time was two hours ahead; corrected via browser timezone settings. Corrected setting survived reboot. No independent RTC drift or DST transition test. |
| Agenda | Explicit browser editor opened on port 8081; temporary session code accepted. Guest WLAN peer isolation initially blocked the iPad; permitting guest-client communication enabled access. Test appointment created, persisted across reboot and subsequently deleted. Trusted-LAN HTTP limitation remains. |
| SD lifecycle | Confirmed safe eject (including second confirmation tap), physical removal, reinsertion and explicit remount successful. Library creation and repeated update worked. No fault injection, power interruption or full/read-only media tests. |
| Music discovery | Nested folders and local MP3 playback functional. Library and tracks remained accessible after cleanup and offline reboot. |
| MD-349 UI/transport | Retro display and spectrum analyzer functional. Play, previous, next, pause, resume and stop worked. Sequential EOF advancement confirmed; shuffle selected track 004/004 from 002/004 in a folder. One shuffle transition demonstrates basic operation, not distribution or exhaustive navigation correctness. Repeat modes not separately validated. |
| Audio compatibility | Native Apple Voice Memos M4A recordings discovered but rejected as INVALID TRACK. MP3 conversions played successfully. See 33.3. |
| App lifecycle | Switching from MD-349 to another display stops local audio. Treat as current behavior, not a newly diagnosed regression; background playback deferred. |
| Battery | Standalone battery playback/display confirmed. USB power connection while paused did not restart or shut down unit. Reported charge rose from 95% to 99% on a power bank; charging indicator subsequently observed. Factory firmware had also charged the battery successfully. No uninterrupted playing USB transition or measured endurance claim. |

No measured runtime heap, DMA, stack high-water, index performance at scale, sustained playback endurance, crash privacy fault test or complete security acceptance was captured. Preserve the outstanding physical test plan.

### 33.3 Apple recording compatibility and workarounds

Two supplied sample recordings, originating from iPhone and Apple Watch (individual origin not established here), were reported as mono AAC-LC at 48 kHz in M4A containers with extended-size `mdat` atoms. Conservative ordinary-atom preflight (section 16) is a plausible cause of rejection, not a verified root cause. Reproduce with original files, inspect exact parser failure and test bounded 64-bit atom-size handling, malformed/truncated containers, overflow, deadlines and decoder compatibility before changing acceptance policy. Keep recordings private; use consented or synthetic fixtures in the repository.

Successful workaround: FFmpeg with libmp3lame, 128 kbps CBR, 44.1 kHz mono, ID3v2.3; map first audio stream and input metadata into a separate output directory, retain originals. The converted purring recordings play on Wavy01. Standard tags can be carried into MP3; current player uses filenames, not a verified tag browser. Small mono speaker has limited low-frequency reproduction; do not treat that as a decoder defect. The Windows installation used winget/FFmpeg; PATH refresh was needed when the existing PowerShell session did not resolve ffmpeg.

### 33.4 Explicit Christmas security decision and final state

The developer explicitly elected to defer protected NVS enrollment rather than rush irreversible eFuse programming late at night. Keep corrected development firmware installed for the gift preparation. This is a limited personal-gift decision, not approval of the protected implementation or a general production release. The recipient must receive a prominent, plain-language warning before entering any credentials or private appointments. Recommend an isolated guest/test network with disposable credentials, preferably client isolation except when deliberately needed for local editing. Do not recommend ordinary sensitive home/work credentials.

- Development Wi-Fi profiles are stored in ordinary, unencrypted NVS. Logical deletion is not secure erasure; residual records may survive in flash. Test appointment data is also unencrypted in LittleFS and older generations may retain deleted content.
- Agenda uses temporary local session authorization over trusted-LAN HTTP, not HTTPS. Ordinary LAN settings/admin authentication and OTA security remain unresolved. Secure boot and full flash encryption are disabled. Future HMAC-backed NVS protects credential confidentiality at rest, not against hostile replacement firmware; it does not automatically protect Agenda.
- User confirmed deletion of the test appointment and saved Wi-Fi credentials, then successful offline reboot and music access. This establishes logical cleanup only. Before dispatch, address possible credential/appointment remanence by verified sanitization or a reviewed clean-image reflash and retest, or ensure disposable test credentials are revoked/rotated and residual appointment content is non-sensitive. Do not claim physical sanitization without evidence. Preserve the SD library and music.
- Final clean device readback and matching checksum verification are still pending. Any readback from a previously configured unit is private, even after logical deletion. Never put device-specific dumps, private recordings, test credentials, private appointments, or enrollment keys on a public repository or firmware distribution CD. Use the clean build archive for redistributable firmware.
- Enrollment remains a separate approved operation on a designated non-gift test unit first. Review enrollment tool, key purpose/lock state, key generation, named partition initialization, fail-closed behavior, migration/cleanup, plaintext absence, power loss and recovery compatibility before recipient use. No automatic burn or plaintext fallback. No protected build deployment authorized tonight.

### 33.5 Prioritized follow-up backlog (after Christmas)

1. Complete enrollment and recovery validation on a separate unit; verify credential exclusion from logs/dumps/driver storage and validate secure storage on actual hardware. Address trusted-LAN settings/admin and OTA authentication; revisit secure boot/full flash encryption separately. E3 encrypted Agenda remains conditional.
2. Reproduce Apple M4A rejection and fix bounded parser/decoder compatibility if justified; preserve conservative malformed-media handling.
3. Optional background MD-349 playback across non-audio displays, with correct ownership handover to radio, safe eject from every display, and UI restoration; consider user-selectable behavior.
4. Improve playback-mode discoverability; user found shuffle after guidance. Confirm actual labels/hit targets from final source for the manual. Test repeat-one/all, shuffle boundaries and long-running playback.
5. Agenda QR-assisted local authorization and optional device PIN; review threat model, token expiration, screenshot privacy and recovery before implementation. PIN must not be presented as storage encryption.
6. Complete outstanding physical test plan, including runtime resource measurements, card/flash fault paths, provisioning, RTC/DST and battery endurance. Charging indicator already observed; no need to add a duplicate feature. Keep future SD extension architecture in section 25 as deferred design.
7. **MD-349 library initialization after cold boot.** Following a complete power-off/power-on cycle, opening the library initially appeared to show an empty index. Tapping Library a second time restored the expected contents without rescanning or rebuilding. Library persistence therefore appears intact. Investigate asynchronous index loading, initial view synchronization and UI refresh timing. The root cause remains unverified. Ensure the library displays a loading state rather than appearing empty while initialization is pending. Reproduce across repeated cold boots and different library sizes. Non-blocking for Christmas delivery. Current workaround: reopen the library view.
8. **Unexpected audio and battery-only startup behavior.**
   Wavy01 emitted an unexplained beep both with the display
   active and after apparent shutdown, while disconnected
   from USB power. A subsequent battery-only startup failed
   until USB power was connected. Investigate shutdown
   semantics, RTC alarms, inherited chimes, power-management
   behavior and battery contacts. Root cause unverified.
   Reproduce on the spare unit before modifying firmware.
9. Turn the mp3 player and agenda into a top level screen; agenda needs some 1980's style rework for that. 1980s electronic personal organizer aesthetic:
- Monochrome phosphor typography.
- Prominent date and weekday header.
- Inverted rectangular selection highlights.
- Chronological appointments with aligned time columns.
- Compact month overview with marked appointment dates.
- Period-appropriate abbreviations and minimal iconography.

### 33.6 Immediate handoff — documentation and gift preparation

Freeze firmware source at `4d42d7e`; do not recompile or integrate optional features for this gift. Confirm local Git state before committing these notes; only the developer pushes. Next session should focus on the following pending work, not repeat the successful basic acceptance tests.

- Close the residual-data and private-backup gate above; record exact final readback evidence separately.
- Produce an English 1980s consumer-electronics-style owner's manual PDF for Phosphor / MD-349, using technical line drawings or text instructions rather than requiring new screenshots. Ground all control descriptions in final source and observed behavior, including the mode selector, storage confirmation, Wi-Fi setup, offline use, charging, Agenda editor, media formats and troubleshooting. Explicitly document the security restrictions, Apple M4A workaround, playback stopping on app exit, and unverified features. Do not imply protected storage or broad release approval.
- Prepare a CD using the corrected clean development archive: exact matching firmware and assets, SHA-256 checksums, corresponding GPL-3.0 source and required build/install materials, license and upstream notices, recovery/deployment instructions and manual. Confirm source correspondence and verify the burned disc; no private dumps or protected enrollment material. Do not include an older image as the default update.
- Power down, wrap the device and accompanying gifts, finish the card and package securely. Confirm current carrier rules for the installed lithium-ion cell before purchasing/printing the label; shipment is planned for December 16, delivery target Christmas Eve. No carrier eligibility or delivery guarantee established in this session.

End of December 15 session: first hardware unit functional, logical cleanup confirmed, development build frozen by decision, enrollment deferred, sanitization/readback and documentation/packaging still open.



## 34. Post-dispatch backlog update — 16 December 2026

Developer reports Wavy01 was packaged with the printed manual and gifts at approximately 02:00 and shipped. The Christmas development candidate remains the frozen shipped baseline; no new firmware has been built or deployed in this session. Completion of final readback, physical sanitization and CD preparation is not independently established. The spare unit is the development and validation target. Section 33 remains the historical acceptance record; this section supersedes its scheduling and gift-preparation priorities, not its security limitations.

### 34.1 Upstream review

The developer identified five new upstream commits and supplied a comparison diff. The conversational review identified the following candidate changes. Recheck exact commit IDs, patch contents and dependencies against the fetched upstream checkout before implementation; this is a planning record, not a verified integration result.

| Upstream commit (reported short ID) | Scope | Disposition |
|---|---|---|
| `e6e1ffe` | Backlight PWM curve / low brightness cutoff | Adopt after source reconciliation and physical brightness sweep. |
| `436cf95` | Movement reminder, battery saver, one-time alarm, shutdown touch protection | Split into independent changes; adapt to fork architecture. |
| `8cfa2d64` | Snooze, weekday/custom repeat and alarm volume persistence | Adopt with audio ownership and migration checks. |
| `3a136bf` | Alarm settings keyboard focus | Adopt alongside alarm changes. |
| `fe58310` | Shutdown latch protection after button release | Adopt together with preceding shutdown fix. |

Do not merge upstream wholesale. Preserve fork-specific network ownership, provisioning, protected-storage gates, crash privacy, Agenda privacy, SD lifecycle, build tooling and partition layout. Retrieve actual binary artwork from upstream if Move is adopted; a textual diff is not sufficient. Reconcile mode IDs, navigation, API mode mappings, settings and preference migrations explicitly. Retain attribution.

### 34.2 Consolidated backlog — historical priorities, reconciled 18 December

Original priority categories retained for traceability. Status annotations reconciled against §§35–37 and developer observations. §38 supersedes this execution order. Implementation and host/build verification are not physical acceptance. Duplicate H3, DOC-01 and UI-01 entries consolidated.

| ID | Historical priority | Work item | Reconciled status |
|---|---|---|---|
| H1 | P0 | Reproduce and diagnose battery-only startup failure and apparent shutdown behavior on the spare unit. | Wavy02 starts with ~3 s PWR hold (§35.1); original failure not reproduced on Wavy02. Wavy01 unverified. |
| H2 | P0 | Reproduce unexplained double beep and investigate audio regression; add bounded source-tagged beep diagnostics. | 31 sources instrumented (§35.2); timer sound is a plausible explanation per developer, not confirmed attribution. |
| H3 | P1 | Investigate inaccurate battery state-of-charge telemetry and rapid percentage fluctuations during charging and discharging; verify ADC calibration, voltage conversion, load-dependent voltage sag, charging compensation and percentage smoothing. Establish reliable battery telemetry before implementing automatic battery saver (U5). Additional observation: 86% → 87% → 86% on battery. | ADC error handling and diagnostics implemented; curve unchanged (§35.2). See separate voltage lab notes and §38. |
| U1 | P0 | Integrate upstream backlight PWM correction; validate off, low brightness, full brightness, fades and wake. | Integrated and host/build verified (§35.2). Developer reports scheduled 15% night dimming did not occur (23:00–07:00); build identity unconfirmed. |
| U2 | P0 | Integrate both upstream shutdown latch protections; test touch during and after shutdown, intentional wake, USB and battery transitions. | Integrated and host/build verified (§35.2); full physical matrix not documented. |
| S4 | P1 | Complete protected NVS enrollment/recovery validation on the spare unit, subject to separate explicit approval for irreversible actions. | Explicitly deferred; no enrollment approval. |
| S5 | P1 | Complete Wi-Fi provisioning/rollback validation, USB Improv fallback, credential/dump exclusion, trusted-LAN administration and OTA authentication review. | Open; see §38 for current priority. |
| M1 | P1 | Fix MD-349 cold-boot library view synchronization; expose a loading state instead of a misleading empty index. | Implemented in Round 1 (§35.2); cold-boot physical acceptance pending. |
| M2 | P1 | Reproduce Apple M4A rejection; investigate bounded extended-size atom handling and decoder compatibility. | Open; see §38 for current priority. |
| A1-next | P1 | Coordinate shared audio ownership, notification priorities, background playback and safe handover/eject. This identifier is distinct from historical networking milestone A1. | Open; see §38 for current priority. |
| N1 | P1 | Promote MD-349 and Agenda to top-level screens; restyle Agenda as a 1980s electronic organizer. | Open; see §38 for current priority. |
| U3 | P1 | Integrate alarm recurrence, one-time alarms, snooze, volume persistence and keyboard focus fixes. | Open; see §38 for current priority. |
| U4 | P1 | Establish centralized performance policy before adapting upstream battery saver. | Open; see §38 for current priority. |
| U5 | P2 | Integrate battery saver with audio, indexing, alarms, network and UI performance safeguards. | Open; see §38 for current priority. |
| M3 | P2 | Improve playback-mode discoverability; validate repeat, shuffle, long playback and supported MP3/AAC/M4A/WAV formats. | Open; see §38 for current priority. |
| L1 | P2 | Investigate deliberate button-activated screen lock, swipe-to-unlock, optional six-digit PIN and background MD-349 playback. | Open; see §38 for current priority. |
| C3 | P2 | Agenda QR-assisted local authorization and optional PIN; review privacy, expiration, recovery and access control. | Open; see §38 for current priority. |
| U6 | P2 | Adapt Move reminder, artwork, background timing and navigation restoration without interrupting playback or bypassing lock. | Open; see §38 for current priority. |
| V1 | Release gate | Complete outstanding physical test plan, resource measurements, security checks, artifact validation, upgrade and rollback testing. | Open; see §38 for current priority. |
| DOC-01 | NA | Prominently document the LAN settings interface, how to find the device's IP address and which additional configuration options are available. | Open; see §38 for current priority. |
| UI-01 | NA | Make the configured location label visible on the weather screen, provided it fits the design. | Open; see §38 for current priority. |
| UI-02 | NA | SET TIME and TIME ZONE poorly positioned	Group under CLOCK | Open; see §38 for current priority. |
| UI-03 | NA | Custom weather location methods not discoverable on-device	Expose natively or explicitly advertise LAN configuration | Open; see §38 for current priority. |
| UI-04 | NA | Alarm time format: Respect the configured 12/24-hour clock preference in the alarm interface. In 12-hour mode, display an AM/PM indicator to the right of the ALARM heading. Retain the existing hour/minute tap targets, 24-hour cycling behavior and internal alarm storage. No additional touch controls required. | Open; see §38 for current priority. |

E3 encrypted Agenda, secure boot, full flash encryption and future SD extension architecture remain conditional or deferred. No irreversible provisioning, automatic updates or recipient deployment authorized.

### Battery telemetry observations — 2026-12-16

- Device: Wavy02 (laboratory unit).
- Firmware: Archived Christmas release candidate `4d42d7e`.
- Battery: Samsung INR18650-35E, 3500 mAh.
- Initial indicated charge after approximately 30 minutes of charging: ~56%.
- Indicated charge after flashing and approximately five minutes of UI interaction: 32%.
- Indicated charge after reconnecting external power for several minutes: 85%.
- Charging indicator displayed correctly.
- Actual battery voltage and charging current not measured.
- Suspected voltage-based state-of-charge estimation issue; root cause unconfirmed.
- Establish a fully charged baseline and compare factory firmware against custom firmware before modifying the estimation algorithm.
- H3 must be addressed before enabling automatic battery saver thresholds in U5.

### 34.3 Hardware and unexplained audio investigation

Section 33.2 establishes that battery-only playback worked during initial acceptance; section 33.5 records a subsequent failed battery-only startup and unexplained beeping with the display active and after apparent shutdown. Distinguish display-off, logical sleep and actual latch-off. Establish a reproducible baseline before changing behavior. Inspect battery contacts, power-button/latch sequencing, charging transitions, RTC alarms, inherited chimes and all shared audio/beep callers. Upstream shutdown fixes address accidental reassertion of the latch, not necessarily failure to start on battery.

The upstream Move feature reportedly uses shared Radio_Beep() calls including a two-beep notification. It was not integrated into the frozen gift firmware, so the new feature is not itself an established explanation for the observed sound. Verify call sites in the actual shipped source, identify recurring or scheduled double-beep paths, and instrument request source and monotonic time through existing numeric bounded diagnostics. Avoid private payloads, unbounded logs and audio-task blocking. Record requested versus actually emitted audio where feasible. Do not label the root cause or the beep regression fixed until reproduced and verified.

### 34.4 Cross-feature requirements and feasibility gates

- Background MD-349 playback: preserve a single audio engine and filesystem owner; distinguish foreground navigation from playback lifecycle; safe eject and stop from other displays; defined alarm/radio takeover and resume behavior; no autoplay after media faults.
- Top-level navigation: retain existing gesture/theme framework; reconcile mode identifiers and API mappings. Agenda design retains monochrome phosphor typography, prominent date/weekday, inverted selections, aligned chronological time columns, compact marked month overview and period-appropriate abbreviations.
- Screen lock: feasibility review before implementation. Define button gesture, accidental-touch prevention, swipe, optional six-digit PIN, retry limits, recovery, reboot behavior, local versus remote commands and snapshot privacy. A UI lock is not encryption or a guarantee against physical access. Keep playback and authorized alarm controls functional without unlocking private screens.
- Alarm/Move: define notification priority and return-to-screen behavior, including active MD-349, locked/sleeping display and deliberate shutdown. Test repeat preference migration, snooze across midnight, volume restoration and offline behavior. Move must not silently bypass lock or reactivate a shut-down device.
- Battery saver: establish an explicit performance policy; initially retain full CPU speed for active audio, indexing and other timing-sensitive work until measured safe. Review frequency-change return values and peripheral timing. Validate hysteresis, brightness cap, animation cadence, charge transitions and real battery endurance.
- Media compatibility: use synthetic or consented fixtures, preserve bounded parsing and malformed-file recovery. Retain existing format exclusions unless separately justified by measurements.
- Release discipline: preserve known-good build artifacts; isolate reversible commits; run existing host checks and both applicable build configurations, crash/storage ELF checks and artifact checks. Measure internal heap, DMA, PSRAM, task stacks and soak behavior. Test on spare unit first. No automatic push or flash; developer controls deployment. Do not represent development NVS as encrypted or the gift candidate as a generally approved security release.

### 34.5 Next planning checkpoint

Discuss and approve the Codex implementation sequence separately. Prefer reproducible hardware diagnosis and narrowly scoped upstream hardware corrections before larger behavioral changes; preserve a small hardware-fix release option independent of optional features. Actual source compatibility, binary asset retrieval, builds and physical validation remain pending. Update this document with measured evidence after each milestone.

## 35. Wavy02 lab round 1 — 17 December 2026

This section supersedes the planning status of §34 for H1–H4, U1/U2 and M1 only. See the [implementation report, hashes and rollback](LAB_ROUND_1.md) and [ordered physical plan](PHYSICAL_TEST_PLAN.md). The dispatched Wavy01 remains historical. This round used the clean christmas-2026 checkout at 7bd7dd6. Only documentation differed from the Christmas source 4d42d7e. Both Christmas archives verified before compiling. Fetched upstream/main through fe58310 without merging. Local commits only.

### 35.1 Developer evidence

Wavy02, reported Christmas development firmware and Samsung INR18650-35E 3500 mAh. Battery startup worked with a roughly three-second PWR hold. Wavy01's reported startup failure and unexplained beep were not reproduced. The indicated plateau was 95% including with a MacBook USB-C charger, then 94% to 91% over 15 minutes on the clock, then 90% on restarting after an unmeasured several hours off. The intended 30-minute result is unknown. Indication alone establishes neither capacity, charger termination nor power cutoff.

Berlin clock readings were 11:53 versus 15:01 and 15:28 versus 18:35, spanning reported shutdown. Offsets −188 and −187 minutes and elapsed 215 versus 214 minutes suggest continued timekeeping with an initial error. RTC validity and accuracy remain unknown. H5 withdrawn as a misunderstanding. No format change.

### 35.2 Evidence and implementation

- **H1/U1/U2.** No speculative startup change. Backlight.h and Touch349Board adapt Melih Koray e6e1ffe, sharing the lit duty range across preferences and fades. WakeGuard and the board adapt 436cf95 and fe58310, requiring PWR release and two seconds before fresh touch wake. A new PWR tap still wakes on USB. A failed expander read no longer writes a guessed high latch. App exit, amplifier mute, Radio stop and cancellation precede the latch request. Display off alone leaves background work running. USB can sustain execution after latch release. This is neither deep sleep nor a guarantee that asynchronous cleanup finishes before battery cutoff.
- **H2 open.** Radio, Gadget and game/tool callers now tag 31 request sites. Explicit pairs are timer 1, Fener 10, hourglass 18 and Study 24. Alarm fallback uses triples. No Move. Existing Diagnostics records monotonic requests, decisions, generation, cancellation, mixing and stand-alone first-buffer writes with rate/loss limits. No proof of audible output or attribution to Wavy01.
- **H3 open.** V2 example and fork agree on ADC1 channel 3, 12 bits, 12 dB and ×3. adc_bsp rejects failed conversions and invalid raw data, names the channel in calibration, avoids resampling from getters and reports raw, mV, filtered mV, percentage, inferred charge and valid count. Existing curve, rounding, 5 s cadence, eight samples, 0.1 smoothing and two-minute voltage trend retained. Measure sag, plateau, independent cell voltage and current before considering saver thresholds.
- **H4.** firmware.ino no longer seeds the RTC from a stale compile timestamp. RtcCalendar, i2c_equipment, Board, Touch349Board and net implement checked calendar reads, RTC-only or unset status, callback-gated UTC and readback after SNTP, correction or zone change. Local calendar plus offset metadata in PCF RAM supports offline conversion without compounding offsets. Legacy times remain unverified. Settings and Weather now separate the Berlin DST rule from transient weather responses and reject stale revisions. Other cities still depend on weather for offset changes. Agenda retains its own civil rules and SNTP gate. Original offset remains unattributed.
- **M1.** MediaCard previously browsed root first and only checked saved generations on a later library action. LocalPlayer and Md349 now expose pending opens and cooperative validation, then automatically show the newest valid library or folder recovery. No new filesystem owner, rebuild or autoplay. Missing cache, invalid index, valid empty index, card error and missing card have distinct handling. Confirm cold entry physically.

### 35.3 Validation and limits

Host passes include seven regression checks, native MSVC ownership, storage, civil time, media and lab cases, check_lab.py using installed dateutil, Agenda JavaScript and Windows PowerShell compiler log tests. New coverage includes a queued open over boot publication, 10,000 tracks, brightness and guard wraparound, ADC failures, tone source IDs, PCM timing and shutdown cancellation, RTC validity and Berlin winter, summer and both transitions. Separate review retained deliberate BOOT recovery after the guard and aligned Runner event names. Git whitespace checks passed.

No new tasks, persistent diagnostic records or dedicated sample arrays. Protected ELF debug sizes show Catalog 22,344 bytes in PSRAM, View 312 bytes, diagnostic Buffer 2,544 bytes for 48 records and WakeGuard 8 bytes. The retained zone String and transient SDK allocations require workload measurement. Static RAM remainder is not a runtime heap measurement.

### 35.4 Integration builds and rollback anchors

Both lab images use source `a044769` (`v2.0.3-43-ga044769`). Windows PowerShell ran `.\build.ps1 -SkipLibraryInstall -ProtectedKey 0` first and `.\build.ps1 -SkipLibraryInstall` second. There were no retries, compiler warnings or compiler errors. The development storage warning is intentional. Both passed check_crash_privacy.py, check_storage_elf.py and check_artifacts.py. Values in parentheses compare against the matching §32 Christmas image.

| Metric | Development | Protected |
|---|---:|---:|
| Compile / total seconds | 561.46 / 563.82 | 587.89 / 590.20 |
| Compiler sketch B | 2,210,434 (+3,468) | 2,213,794 (+3,488) |
| App B | 2,210,576 (+3,456) | 2,213,936 (+3,488) |
| OTA used | 46.85% | 46.92% |
| OTA free B | 2,508,016 (−3,456) | 2,504,656 (−3,488) |
| Static RAM B | 124,368 (+120) | 124,368 (+120) |
| Compiler remainder B | 203,312 (−120) | 203,312 (−120) |
| 76 assets B | 932,532 (0) | 932,532 (0) |
| Merged B | 16,777,216 (0) | 16,777,216 (0) |

Both remain below the application, static RAM and asset review thresholds. Bootloader and partition bytes match Christmas. The pack differs only within its 28-byte header. All 17 manifest entries per lab archive and 16 per Christmas archive verified after packaging. Active build matches development.

| Local archive | File | SHA-256 |
|---|---|---|
| `.git/lab-development-a044769` | assets.bin | `51d6608288ae0758ca2c84d41c32839b1e51d0822849fee185b6a635a82e0928` |
| `.git/lab-development-a044769` | firmware.ino.bin | `5a31e85e49536d836931dfbfead4b097a9060647ec5f11878d84a8c9dc647a5f` |
| `.git/lab-development-a044769` | phosphor-full.bin | `c852f8b243b11d25534156f7ea048f85532a8f8ee880ba8c0917d08b029a8847` |
| `.git/lab-protected-a044769` | assets.bin | `51d6608288ae0758ca2c84d41c32839b1e51d0822849fee185b6a635a82e0928` |
| `.git/lab-protected-a044769` | firmware.ino.bin | `693ef7161175328dd6f38aa91e6783591a5c3e2bf198f18eaad4e07226197bed` |
| `.git/lab-protected-a044769` | phosphor-full.bin | `e6fe87ba35a09064c383e260937d628ce9bb3aff240db65bb557eca7c4881a91` |

Next is the ordered Wavy02 procedure, only under separate developer deployment control. Check actual latch and amplifier state, battery telemetry against a meter, the clock and DST before and after synchronization, index latency, audio attribution and runtime resource margins. Development storage remains plaintext. Protected operation requires verified prior enrollment. Neither build establishes physical privacy or release approval. Preserve both §32 archives and follow the lab report recovery gates.

## 36. Revised Lab roadmap and product decisions — 17 December 2026

This section supersedes the execution order in §§34.5 and 35.4, not their evidence, security limitations or outstanding physical validation requirements. Wavy02 is the laboratory unit; Wavy01 remains on its dispatched firmware unless its owner deliberately chooses an update. Accuracy first, offline first, no mandatory cloud accounts, and economical resource use are the guiding principles. The developer prefers a worthy integration candidate before flashing Wavy02; preserve the independent Christmas and Round 1 archives. No calendar deadline overrides correctness.

### 36.1 Execution order

| Round | Scope | Status |
|---|---|---|
| 1 | H1–H4, U1/U2, M1: hardware reliability and diagnostics | Implemented, host/build verified; physical validation pending. H5 withdrawn. |
| 2 | T1–T3, W1: authoritative timekeeping, RTC migration, offline timezone selection, custom weather location and Agenda time semantics | Next implementation round; feasibility and compatibility review first. |
| 3 | S4/S5: credential protection and connectivity | Pending; irreversible enrollment requires separate approval. |
| 4 | A1-next, M2/M3: shared audio ownership, background playback and media compatibility | Pending. |
| 5 | N1: top-level MD-349 and Agenda, retro organizer UI | Pending. |
| 6 | U3/U6: alarms and notifications | Pending; depends on reliable timekeeping and audio ownership. |
| 7 | U4/U5, L1/C3: performance, battery saver, lock and private access | Pending; battery thresholds depend on H3 evidence. |
| 8 | V1: integrated physical, security, upgrade and rollback acceptance | Release gate, not the first opportunity for physical testing. |

The startup-screen feature (B4, below) is an additional deferred backlog item; schedule independently when the asset and startup lifecycle contracts are understood. After Round 2, review the candidate and decide explicitly whether to deploy it to Wavy02. Do not accumulate further behavioral rounds without reassessing the outstanding physical tests. Preserve isolated commits and matching artifacts for fault isolation. Only the developer flashes or pushes.

### 36.2 T1 — Authoritative timekeeping and RTC integrity

Accuracy takes precedence over convenience for appointments and alarms. Investigate storing UTC directly in the hardware RTC, with one timekeeping owner and one authoritative UTC system clock. Convert to civil time only at the presentation and scheduling boundary. Verify actual RTC/library behavior before adopting this representation. Round 1's local calendar plus offset metadata is a distinct existing format, not a validated migration mechanism.

- Audit all RTC readers/writers, oscillator-stop and calendar validity checks, I2C failure paths, synchronization callbacks, boot sequencing and concurrent consumers.
- Specify a versioned representation and recovery contract for Christmas, Round 1 and new firmware. Investigate RTC RAM marker and compact durable metadata, including stale marker after rollback, corrupt but plausible metadata, interrupted calendar/marker writes and repeated migration. Do not infer UTC or local time when evidence is ambiguous. Require explicit manual correction or successful synchronization in that case.
- Prefer UTC if reliable migration and rollback can be achieved. Document any necessary operator steps and limitations; do not silently reinterpret valid-looking legacy time. Verify readback and ensure failed writes cannot mark a clock as trusted.
- Distinguish invalid/unset, manually set, RTC-retained and NTP-synchronized time. Keep source/quality and persistence status explicit; do not imply that retained time is freshly synchronized. Provide offline manual date/time setting, validated local-to-UTC conversion, and optional NTP without an account. Network failure must not invalidate an otherwise valid clock.
- Preserve monotonic timers independently of wall-clock changes. Define handling of forward/backward corrections, duplicate notifications, DST gaps/overlaps and timezone changes. No alarm or Agenda calculation should silently rely on invalid time.
- Test leap years, month/year rollover, supported fractional offsets, DST boundaries, shutdown spanning DST, repeated boots, missing network, failed I2C, failed writes, corrupt metadata, migrations and rollback. Measure actual RTC drift and retention on Wavy02; software cannot guarantee oscillator accuracy.

### 36.3 T2/W1 — Independent timezone and weather configuration

The developer reports that a substantial offline location/timezone selection list already exists. Inspect and reuse it; do not add a wholesale timezone database or duplicate city catalog. Verify whether entries contain actual transition rules or merely locations/fixed offsets. Correct rule coverage where needed for accurate offline time. Preferred timezone choices are Europe/Berlin and Europe/Brussels; preferred weather locations include the developer's municipality (Limbach-Oberfrohna) and the recipient's chosen Belgian municipality, exact latter location not yet specified. Keep personal configuration out of distributed defaults and public logs. Add only missing preferred entries and a small justified selection of others, with exact additions subject to review.

- Separate timezone selection, weather coordinates/display label and device identity. A weather response, IP lookup or weather location change must never silently change the clock's timezone. Changing timezone preserves the absolute instant.
- Use the existing offline list and compact verified civil-time rules, including Berlin and Brussels DST, without a weather request. Document rule validity horizon and update mechanism. Do not silently substitute a fixed offset for an unsupported DST rule.
- Retain built-in weather locations and optional explicit IP lookup. The developer reports IP lookup selects Halle rather than the intended municipality; do not treat IP geolocation as precise.
- Provide custom weather location via bounded city search using an account-free geocoding service if feasible with the existing provider; also allow manual coordinates and a display label without connectivity. Validate coordinate ranges, text length, ambiguous results and persistence. Search and weather retrieval may require Internet; saved location and timezone configuration must not.
- Migrate existing preferences without overwriting user choices. Reject stale asynchronous responses after location changes. Keep network time, geocoding and weather failures independent. Review request privacy, TLS, timeouts, rate limits and resource usage. Do not add a mandatory service registration.

### 36.4 T3 — Agenda semantics and economical storage

Retain the existing bounded 16-row, recoverable two-generation Agenda store (see §§22–23) unless measured evidence justifies a change. Ordinary local appointments are the current use case. Do not implement overseas/timezone-specific appointments, recurrence or a general calendar database in Round 2.

- Audit current civil-date/time semantics and existing synchronization gate; allow trustworthy offline use where the revised clock validity contract permits. Preserve private editing and snapshot protections.
- Define local appointments as local civil date/time under the device's selected timezone, with explicit behavior on timezone changes. Reject nonexistent DST times and require an explicit choice for ambiguous times where conversion to an instant is necessary. Preserve existing records without silent reinterpretation; document limitations.
- Keep a compact versioned format with bounded records, validated lengths and recoverable writes. Reuse existing storage; do not duplicate records into NVS or require microSD for essential appointments. Consider future timezone-specific events as a separately versioned extension only when needed. Any schema change needs migration and rollback evidence.
- Measure actual serialized size, filesystem overhead, free space and peak RAM; protect essential settings and records from optional assets. Avoid unbounded history and unnecessary flash writes. Encryption remains a separate security decision; do not claim plaintext records are protected at rest.

### 36.5 B4 — Replaceable startup screens (deferred)

Support a small collection of optional, interchangeable startup screens, including humorous fictional designs (e.g. SKYNET MOBILE). These are cosmetic assets only: no network scanning, takeover or other behavior implied by their text. The developer wants to preserve flash space for future embedded applications and experimentation.

Investigate the existing asset pack and rendering pipeline first. Prefer a compact built-in fallback and bounded replaceable data assets rather than embedding multiple full-screen images in executable code. At 640 × 172, a raw one-bit image is 13,760 bytes before headers; actual encoding and supported pixel format must be verified. Consider optional microSD assets through the existing filesystem owner, with no SD dependency for successful boot. Select a bounded format, maximum count/size, validation and fallback behavior; make replacement possible without rebuilding application code where compatible with asset integrity and deployment contracts. Never execute asset contents, delay offline startup for network access, or compromise recovery/diagnostic access. Defer implementation until separately scheduled.

### 36.6 Round 2 handoff and acceptance

Read AGENTS.md, CODEX.md, §§22–23, 34–36, LAB_ROUND_1.md and the current physical plan. Verify Git state and archive integrity. Investigate the existing code and feasible migration before implementation; document design choices and unresolved cases. Keep T1, T2/W1 and T3 separately reviewable. Preserve single owners, privacy gates, bounded diagnostics, matching development/protected builds and existing partition layout. Report application, assets, persistent data and RAM deltas independently; free asset space is not executable space. No new dependency or repartitioning without justification and review.

Run existing host suites and targeted clock/location/Agenda regression tests, both build configurations, crash/storage ELF checks and artifact checks. Update physical validation to include both Round 1 and Round 2, especially RTC retention, legacy/rollback transitions, offline manual time, DST, custom location and appointment correctness. Archive matching source and artifacts with checksums. No flashing, OTA, push or irreversible enrollment is authorized. Physical acceptance and release approval remain pending.

## 37. Wavy02 Lab Round 2 — 17 December 2026

### 37.1 Decisions and implementation

[Implementation, settings guide and rollback contract](LAB_ROUND_2.md) • [Agenda](AGENDA.md) • [controlled test sequence](PHYSICAL_TEST_PLAN.md). Section 36 remains historical. The Belgian preset is Diest 3293 (Kaggevinne). No person is tied to a default. Work began at a3f71b8, with §36 then committed separately as 8474fea. Round 2 integrated source is 714a0d4.

- T1. SensorLib init writes RAM during its probe. Older calendar writers cannot prove offset provenance. Touch349Board, i2c_equipment, RtcCalendar, CivilTime and net now use checked UTC v2 with RAM 0x5A, shifted weekday and four-byte NVS witness. Never convert uncertain legacy fields. Require explicit correction or validated SNTP. SettingsUi and Gadget distinguish unset, manual, RTC and network time from failed retention. Use FORGET RTC before rollback. No physical verification yet.
- T2/W1. Cities, Settings, SettingsUi, SettingsPage, Location, BoundedBody and Weather separate identity, zone and weather. Existing name, tz and settings.txt remain. The 76 presets include 72 clock choices. Unsupported rule sets remain weather-only. Fixed offsets are labeled. Manual coordinates and browser geocoding reuse the existing trusted-LAN interface. Lookup requires an explicit tap and confirmation. No background IP discovery or weather writes to TZ. Device HTTP remains unencrypted.
- T3. Agenda, AgendaData and AgendaPage preserve the 16-row, 912-byte v1 LittleFS generation and recovery checks. Local wall minutes follow the selected zone. Reject skipped or repeated new minutes. Flag changed-zone conflicts without losing rows. A verified retained clock can filter offline. Keep the two plaintext generations, 1,824 bytes plus up to 912 temporary before filesystem overhead. No NVS copies.
- Host checks passed including both MSVC modes, clock and RTC fault injection, Python rule and privacy contracts, JavaScript Agenda and location cases, compiler log checks and whitespace. See the report for the independent timezone comparison and scope. No new tasks, framebuffer or partition changes. ELF Session is 11,020 bytes in PSRAM when open. Network body caps are 8 KiB forecast and 1 KiB IP plus parsing and transport. Browser search cap is 16 KiB. Runtime peaks, LittleFS overhead and NVS usage require device measurements.

### 37.2 B4 deferred

Keep PHOSPHOR as an homage to the original project, KIDD AUDIO MD-349 as a retro childhood MP3 player, Captain Kidd and MiniDisc reference, SKYNET MOBILE as fictional humor and WAVY as the preferred everyday identity. THE LAB and NO CARRIER remain undecided. Artwork and wording are separate work. Cosmetic only, with no scanning, network takeover or other implied functionality. No startup code or assets added.

### 37.3 Integration evidence

Windows PowerShell ran `./build.ps1 -SkipLibraryInstall -ProtectedKey 0` then `./build.ps1 -SkipLibraryInstall` at 714a0d4, version v2.0.3-53-g714a0d4. No compiler warnings, errors or retries. The development storage warning is intentional. Deltas compare with Round 1 then Christmas in the same mode. Both remain below soft thresholds. Compiler remainder is separate from runtime heap.

| Measurement | Development | Protected |
|---|---:|---:|
| Compile / total seconds | 514.85 / 517.08 | 543.64 / 546.14 |
| Sketch B | 2,214,770 (+4,336 / +7,804) | 2,218,102 (+4,308 / +7,796) |
| App B | 2,214,912 (+4,336 / +7,792) | 2,218,256 (+4,320 / +7,808) |
| OTA used | 46.94% | 47.01% |
| OTA free B | 2,503,680 (−4,336 / −7,792) | 2,500,336 (−4,320 / −7,808) |
| Static RAM B | 124,448 (+80 / +200) | 124,448 (+80 / +200) |
| Compiler remainder B | 203,232 (−80 / −200) | 203,232 (−80 / −200) |
| Assets B | 932,532 (0 / 0) | 932,532 (0 / 0) |
| Merged B | 16,777,216 (0 / 0) | 16,777,216 (0 / 0) |

Both passed crash privacy, storage ELF and package checks. Each local .git/round2-{development,protected}-714a0d4 archive has 17 verified manifest entries. The [report](LAB_ROUND_2.md#builds-and-archives) records checksums. Existing Christmas and Round 1 archives verified again. Active build is development. No deployment, provisioning, push or release. Next decision is a controlled Wavy02 trial after developer review. Round 1 and Round 2 physical validation and security gates remain open.


## 38. Golden Master RC — consolidated active backlog, 18 December 2026

This section supersedes the execution order in §§33–36. Christmas Eve is the target, not authorization to waive safety or privacy gates. Wavy01 is reported awaiting pickup in Diest. Wavy02 is the validation target. Latest documented integrated source is `caea854` (§41); confirm actual checkout and installed firmware before testing. Freeze feature scope to practical daily-use improvements; deferred work is not a prerequisite for a personal development RC unless it exposes a release-blocking defect.

### 38.1 P0 — RC feature scope and targeted fixes

| ID | Scope | Status / acceptance |
|---|---|---|
| GM1 / N1 | MD-349 top-level display | Implemented and host/build checked in §39. Wavy02 pending. Normal display navigation, existing retro player appearance and controls; reconcile mode IDs and API mappings. |
| GM2 / N1 | Agenda top-level display | Implemented and host/build checked in §39. Wavy02 pending. Retro organizer design in §34.4; preserve offline time, bounded storage and private editor/snapshot protections. |
| GM3 / T2/W1, UI-01–03, DOC-01 | On-device settings page alongside existing LAN settings | Round 2 underlying location/time functions implemented, not physically accepted. Group manual date/time and timezone under CLOCK; expose independent weather preset/custom coordinates and label, device identity, and clearly advertise LAN-only options and IP address. Display configured weather label where it fits. Preserve LAN interface, preferences and offline operation; avoid duplicating implemented logic. |
| GM4 / M1 | MD-349 cold-start library | Round 1 fix implemented, host/build verified. Validate repeated cold boots, loading state, valid empty index, missing card and large library; fix only remaining defects. |
| GM5 / A1-next | MD-349 background playback | Implemented and host/build checked in §39. Wavy02 pending. Playback survives ordinary display navigation; safe stop/eject, EOF, card removal, fault recovery and explicit radio takeover. |
| GM6 / A1-next | Radio background playback | Implemented and host/build checked in §39. Wavy02 pending. Playback survives ordinary display navigation. Live stop/reconnect and network recovery, no simultaneous radio and local playback. |
| GM7 / U1 | Scheduled night dimming regression | Developer reports 15% setting did not take effect during 23:00–07:00 window. Confirm installed build, clock validity, schedule and brightness policy; targeted fix if reproduced. |

### 38.2 P1 — desirable if feasible within RC window

| ID | Scope | Acceptance |
|---|---|---|
| GM8 / L1 | Deliberate display lock | Button-activated touch lock and swipe to unlock; preserve audio, alarms and intentional power/recovery controls. Define remote input and snapshot behavior. No PIN required for this RC. |
| GM9 / L1 | Lock screen media information and controls | Current track or station; radio pause/resume/stop; MD-349 pause/resume/stop/previous/next using the same button arrangement as the player for corresponding controls. Only intended media controls and unlock gesture active. Handle stale metadata, stopped playback and faults. Implement after GM5/6. |
| H3 | Battery telemetry refinement | Compare firmware raw/calculated/filtered voltage with meter; inspect existing lightning-bolt inference, stabilize percentage and correct mapping only with evidence. Preserve existing visual indicators. No hardware modifications or invented charge-complete status. Safe low-voltage behavior is a release gate regardless of calibration scope. |
| UI-04 | Alarm 12/24-hour presentation | Implemented and host/build checked in §39. Wavy02 pending. Respect configured format; AM/PM beside ALARM in 12-hour mode; retain existing tap targets, 24-hour cycling and internal storage. |

### 38.3 Completed implementation / targeted physical confirmation

| ID | Evidence and remaining work |
|---|---|
| H1 | Wavy02 battery startup successful with ~3 s PWR hold; original Wavy01 failure not reproduced. Document procedure; verify intentional startup/shutdown on RC. |
| H2 | Bounded source-tagged diagnostics implemented; timer sounds plausible, original beep unexplained. No speculative fix; investigate if reproduced. |
| U1/U2 | Backlight and latch corrections integrated in Round 1; host/build verified. Physical wake, shutdown and brightness checks remain; GM7 tracks night dimming. |
| T1 | Checked UTC RTC v2, manual time and migration implemented in Round 2. Verify retention, synchronization, DST and rollback (FORGET RTC procedure). |
| T2/W1 | Independent timezone, weather and identity; 76 weather presets / 72 clock choices, manual coordinates and browser geocoding implemented. Verify persistence and offline behavior; GM3 covers presentation/discoverability. |
| T3 | Offline Agenda time semantics and existing recoverable 16-row store implemented; verify clock validity, DST conflicts and privacy. |
| H5 | Withdrawn; no change requested. |

### 38.4 Deferred roadmap — not Christmas feature commitments

| ID | Scope / dependency |
|---|---|
| S4 | Protected NVS enrollment and recovery; separate explicit approval, designated test unit, no irreversible operations now. |
| S5 | Broader Wi-Fi provisioning/rollback, USB Improv and trusted-LAN/OTA authentication hardening. Essential existing-path regression and privacy checks remain mandatory; no claim of general security approval. |
| M2 | Apple M4A extended-size atom compatibility; reproduce with bounded fixtures. |
| M3 | Broader playback discoverability, format coverage and extended repeat/shuffle testing; basic regression tests remain in V1. |
| U3 | Upstream alarm recurrence, one-time alarms, snooze, volume persistence and keyboard focus fixes. |
| U4/U5 | Centralized performance policy and battery saver; depends on measured audio/indexing headroom and H3. |
| U6 | Move reminder and artwork, timing and navigation restoration. |
| L1 extension / C3 | Optional six-digit PIN, Agenda QR authorization, recovery and threat model; UI lock is not encryption. |
| B4 | Built-in styles host/build verified in §40, Wavy02 pending. Replaceable assets and further themes deferred. |
| E3 / future | Encrypted Agenda, secure boot, full flash encryption, SD extension architecture and additional codecs; separately scoped. |

### 38.5 Battery lab evidence — 18 December

Developer measurements on Wavy02: displayed 0% for at least two hours while operating; 3.28 V under load (assumed USB disconnected), 3.30 V immediately after shutdown, 3.32 V after 20 minutes off. USB insertion starts device automatically; display rose to 5–6% shortly after connection. Manual shutdown while USB connected is possible. Tiny green LED observed, meaning not established; no distinct charge-complete indication observed. Full-charge measurement and firmware ADC comparison pending. Separate voltage lab notes referenced by developer were not supplied with this document. Do not infer exact state of charge from these measurements. Preliminary external charging-controller assessment is not independently verified; inspect actual schematic and existing lightning-bolt logic before changing it. Avoid deliberate deep discharge. Do not change thresholds without evidence.

### 38.6 Execution and release gates (V1)

1. Verify checkout, archives and installed Wavy02 build; read AGENTS.md, CODEX.md and current physical plan. Run a focused baseline hardware trial of Round 1/2, including M1, time/location and power behavior, before accumulating further changes. Only developer flashes or pushes.
2. Implement shared audio lifecycle (GM5/6) with one engine and filesystem owner; distinguish view exit from stop. Define alarm/beep priority, handover, pause, EOF, safe eject, network loss and shutdown. Test transitions and resource headroom. Then integrate top-level navigation GM1/2 and settings GM3; address confirmed GM4/7 defects. Isolate reversible commits.
3. If time and resources permit, implement GM8/9 as one coherent feature, then evidence-supported H3/UI-04 refinements. Drop optional scope rather than compromise stability. No new features after RC freeze.
4. Run existing host suites, targeted regression tests, both development/protected compile configurations, crash/storage ELF and artifact checks. Physically exercise offline boot, RTC/Agenda, Wi-Fi rollback/USB fallback, playback and ownership, SD removal, lock if included, alarms, brightness, safe battery shutdown and runtime internal heap/DMA/PSRAM/stacks. Record pass/fail and untested cases; do not claim hardware acceptance from compilation. Verify update/rollback compatibility and preserve matching archives, source and checksums.
5. Release decision: no known release-blocking safety, data-loss, privacy or stability defect. Development NVS and Agenda remain plaintext; trusted-LAN HTTP limitations and prior gift restrictions remain explicit (§33.4). Protected build compilation is not enrollment or approval. No real sensitive credentials in tests, automatic updates, irreversible provisioning or recipient deployment. Developer approves any limited personal RC and owner chooses whether to install. Update manual/release notes for actual features and LAN settings discoverability.

Priority assignments and sequence are proposed planning decisions, not evidence of implementation. No repository source, separate voltage notes or live device inspected during this reconciliation.

## 39. Lab Round 3 — display and audio checkpoint, 18 December 2026

### 39.1 Scope and evidence

Started clean at d74585d on christmas-2026. The notes cleanup removed the A3 handoff and test plan. Read both from 8764125^ (2048e8d), which also retains the Round 2 rollback instructions. Source d83dd6f, Git version v2.0.3-57-gd83dd6f. No firmware deployment, credential enrollment, remote changes or new physical evidence.

- R3.1–2. Gadget, Apps, SettingsPage, state and net append mode IDs 20/21 and insert RADIO → MD-349 → AGENDA → WEATHER in the swipe ring. Both use the existing hide list, frame scheduler and app callbacks. Tools no longer duplicates them. Horizontal swipes navigate. MD taps retain their existing targets and vertical swipes adjust volume. Agenda uses vertical steps or PREV/NEXT. Synthetic swipes skip both pages, direct remote page selection is denied and menu commands cannot open them. Both pending mode and attached Agenda view protect screenshots and input. Leaving closes and clears the private session. Display-off returns Agenda to Clock.
- R3.3. Agenda shows the local date, inverse selection and up to two following appointments. Long printable titles use smaller type. Selection survives navigation and is clamped against the current book. Unverified time, changed-zone conflicts, local recovery consent and local EDIT / TRUSTED LAN pairing remain separate. No schema, DST, RTC or editor protocol changes.
- R3.4–6. Md349 exit drops confirmations. LocalPlayer retains the catalog, order, pause and file position. Re-entry is idempotent. Radio task services storage and player commands even during a stream. Only playing or paused files claim the decoder for local stops. Explicit file play cancels stream intent and stops an owned stream first. A generation check rejects a queued file start superseded by a station request. Radio play closes local audio and cancels EOF advance before connecting. Library navigation still stops a local file when changing directory. Stop and eject remain distinct. Radio uses live stop/reconnect, with no timeshift. Existing retry ceiling and stall timing remain. Alarm radio has priority over MD and does not auto-resume a displaced track. Timer and game tones use the existing mixer. Apps no longer stop/restart streams. Wave horn, breathing prompts, volume feedback and update checks account for local sound.
- Touch349Board power-off and the ESP restart handler mute, cancel tones and request owner cleanup with a 500 ms wait. The owner closes playback before releasing the catalog. No guarantee of completion before physical cutoff or while blocked in network/SD drivers. Ordinary display blanking preserves playback. Use safe eject before removing media.
- R3.7. DisplayTime, Gadget and ClockFaces format alarm and organizer times from the global setting. Hour taps still cycle 0–23. Scheduling, stored hours, minute steps and API stay canonical.
- No extra task, decoder, framebuffer, queue or persisted audio state. The existing roughly 22 KiB PSRAM catalog can now coexist with the 11,020-byte Agenda session and scene allocations. It remains until eject, shutdown or media cleanup. Scenes request 50 ms frames. Radio runs on core 0 with an 8 KiB stack. Catalog work checks its 6 ms budget between steps, up to 16 per slice. Slow synchronous I/O can exceed it. No measured audio, watchdog, heap or DMA margins yet.

### 39.2 Host and build checks

Eight check_regressions tests, check_lab, MSVC check_native (both storage modes, audio ownership, stale requests, 50 paused revisits, EOF/order, FAT faults, 10,000 rows, all 24 hours, RTC, ADC and tones), both JavaScript checks, PowerShell compiler log tests and Git whitespace checks passed. Temporary MSVC fixtures also exercised 100 round trips with production navigation and lifecycle functions, synthetic swipe exclusion, visibility and privacy, organizer text bounds with simulated glyph metrics, clock states, scroll limits and consent. Peripherals and drawing were stubbed. Neither fixture establishes touch or acoustic quality.

Pinned Windows PowerShell 5.1 build.ps1 -SkipLibraryInstall with -ProtectedKey 0 first, then development without that switch. No retries or compiler warnings. Expected development NVS warning. Crash privacy map, storage ELF and artifact checks passed including both slots, partition digest, full image and separate assets. Deltas vs §37.3 in bytes.

| Metric | Development | Protected |
|---|---:|---:|
| Compile / total seconds | 515.36 / 517.56 | 548.36 / 551.07 |
| Sketch | 2,216,598 (+1,828) | 2,219,974 (+1,872) |
| App | 2,216,752 (+1,840) | 2,220,128 (+1,872) |
| OTA remaining | 2,501,840 | 2,498,464 |
| Static RAM / compiler remainder | 124,464 (+16) / 203,216 | 124,464 (+16) / 203,216 |
| Assets / merged | 76, 932,532 / 16,777,216 | 76, 932,532 / 16,777,216 |

Local .git/round3-{development,protected}-d83dd6f archives each verified 17 entries including source.zip. All 100 previous Christmas and Round 1/2 manifest entries verified before building. Active output is development.

| SHA-256 | Development | Protected |
|---|---|---|
| App | 1c2e06ef9c807e659900e21bf5ddf0fa6b14dff29c0b75ac3a9c767200183186 | 7abb2538257ec52053882d27453c40076995ee2177f1b43df3fba7d33665de2b |
| Full | 5c3a67d737f6ba4c17013ff9c24c02c23f6cf8571e24263bf9a20962b437d554 | f110e6bb6e64ea8de195c96569b1133ac1fc0355c1bb81d4bc597d47273ccca1 |
| Assets | 58edd96e694124994e13ee1b62fb246ad83099a70c0ea41844f026db2974742a | same |

### 39.3 Wavy02 acceptance still open

1. Confirm installed build and baseline first. Follow §37 recovery gates including FORGET RTC before older firmware. Keep matched source, app and assets. Use disposable data on an isolated LAN. Development profiles and Agenda are plaintext. Protected operation requires verified prior enrollment. Physical crash privacy and release approval remain blocked pending evidence.
2. Cold boot offline with missing SD, valid, empty and damaged libraries. Check hide/show, all themes, touch boundaries, long titles, invalid time, DST and recovery. Confirm only local editing starts a session. Check snapshot and remote input denial during entry, editing, exit and display-off. Test midnight, noon and 19:30, edit then switch formats and confirm the same firing minute.
3. For each source cycle Clock, Agenda, Settings, games and each ambient scene manually and automatically. Check position, pause, station, volume, repeat, shuffle, EOF, invalid files, rapid takeovers, stop isolation, eject, removal, remount and network loss. Include slow catalog loads during streaming, scans, reconnects, alarms, timer, display blanking, PWR shutdown and USB wake.
4. Compare silent, MD and radio runs on each scene over repeated 30 s diagnostic intervals and a long soak. Record internal free/min/largest, DMA free/largest, PSRAM free/min, stack minima (loop 1 and radio task 5), allocation failures, queue loss, reset reasons and recovery after exit. The separate vendored decoder stack, frame intervals and underruns lack dedicated continuous counters. Check with bounded lab instrumentation where needed, timed video and audible gap counts. Investigate sustained losses or stalls before acceptance. No physical result inferred from compiler RAM.

R3.8–11 remain separate at this checkpoint. GM3 is partial, GM4 awaits confirmation, GM7 needs reproduction. Retain the remaining §38 priorities and deferred scope.

## 40. Lab Round 3 — final integration and startup, 18 December 2026

### 40.1 Result and controls

R3.1–7 are independently recoverable at d83dd6f with documentation checkpoint 642a981. R3.8–11 are implemented at 30da9ba, version v2.0.3-59-g30da9ba. All eleven have host and compile evidence only. No new Wavy02 trial, recipient update, release assignment, push or provisioning.

- **R3.8** Maintain PHOSPHOR_RELEASE and PHOSPHOR_BUILD_INDEX as quoted labels in firmware/src/core/Release.h only when assigning a release. Both remain UNSET. Preserve leading zeros if assigned. Compiling never advances either. About and System show the same labels, configuration and existing Git-derived FW_VERSION. No build override used. Keep the revision and packaging flow unchanged.
- **R3.9** System stages a snapshot from detected CPU model, cores and current MHz, internal 8-bit heap total and free, allocatable PSRAM heap and detected physical flash. KiB units. Optional memory fields show N/A when unavailable. No claim about total installed SRAM or a successful self-test.
- **R3.10** KIDD uses a segment sweep, original stepped skull and crossed bones, MD-349 deck and optional device-name greeting. Startup.cpp and Startup.h use the VFD canvas, palette and existing frame scheduler. The animation lasts 2.2 seconds by elapsed time, requesting 50 ms frames. No sound, new task, asset, framebuffer or network/SD wait. Three 56-byte static text buffers plus small flags and timer. Confirm runtime costs during preview with audio.
- **R3.11** In Settings → Startup tap STYLE to cycle Classic (default), Phosphor System, KIDD MD-349 and None. Tap Animation or Greeting to toggle for the two new styles. Preview shows the saved choice. Tap to skip. Static mode shows the final panel. Identity comes from the existing local hostname, bounded to 31 characters. No additional LAN controls. SettingsUi stores a single byte under ui/startup, with two style bits and animation/greeting opt-outs. Invalid bytes fall back to Classic. Failed writes leave the previous choice active. NVS overhead requires physical measurement.
- firmware.ino keeps the original Classic notice. New styles start after Net_Begin loads identity and run alongside normal initialization. Gadget, Touch349Board and Touch349Ui handle skip, notices, page changes, power and alarm/timer priority. The first-visit hint waits for presentation exit. No change to existing audio initialization.

### 40.2 Verification and resource comparison

Re-ran §39 host suites and added startup_contracts.cpp to check_native.py. Passed preference validation across all 256 bytes, simulated persistence and failure, timeout across millis wrap, skip/preview, fallback, missing optional information, text bounds, truncation and greeting suppression. Additional temporary MSVC render used production VFD code and synthetic data for Agenda and KIDD. This checks host geometry only.

Same commands and verification as §39.2. Protected first, development last. No retries, compiler errors or compiler warnings. Expected development storage warning. Both passed crash map, storage ELF and package gates. Deltas in bytes compare with primary §39 then Round 2 §37.

| Metric | Development | Protected |
|---|---:|---:|
| Compile / total seconds | 522.48 / 524.66 | 519.77 / 521.94 |
| Sketch | 2,220,274 (+3,676 / +5,504) | 2,223,546 (+3,572 / +5,444) |
| App | 2,220,416 (+3,664 / +5,504) | 2,223,696 (+3,568 / +5,440) |
| OTA used / free B | 47.06% / 2,498,176 | 47.13% / 2,494,896 |
| Static RAM | 124,640 (+176 / +192) | 124,640 (+176 / +192) |
| Compiler remainder | 203,040 | 203,040 |
| Assets / merged | 76, 932,532 / 16,777,216 | 76, 932,532 / 16,777,216 |

All below soft review thresholds. Active build matches development. Archives .git/round3-{development,protected}-30da9ba have 17 files each plus SHA256SUMS. Final recheck verified 168 entries across ten archives and all four Round 3 source ZIPs against the respective Git revisions. Bootloaders, partitions and assets after the 28-byte header match Round 2.

| SHA-256 | Development | Protected |
|---|---|---|
| App | eacffa9cbb1996d80111e65bbc270ac0f29b17d1f66419d3dd6050f374e9a847 | 6a35d946f84592d77ddd796d6adbb605c605d69c1e8176f309b54ad4f92d994a |
| Full | 1410eae7702edf60b231835580092c932c10d225d7f8465381e1fead2de6f9d7 | e449480807827a676eedafd060ad51222790e35be12fa507da6254fe8448d4d8 |
| Assets | 190ee69b8203e004d01421f29508d5bef2c2d2eb6ec667f0a1dc5a2ad8c5cd28 | same |

### 40.3 Next decision

Developer-controlled Wavy02 acceptance under §39.3 and §38.6. Also verify Classic on untouched preferences, all four styles across reboot, both toggles, longest name, About consistency, every theme, first-touch skip without activating the underlying page, alarms during preview, PWR/BOOT recovery, offline startup without SD and preview while streaming. Compare actual displayed values against device diagnostics. Return to Classic for isolation or use the independent §39 candidate subject to recovery gates. Release remains blocked on physical audio, privacy, power, recovery and runtime headroom evidence. Keep GM3 partial, GM7 open and all deferred items including lock controls, PIN, further startup themes, replaceable assets, companion ideas, additional codecs and enrollment outside Round 3.

## 41. Lab Round 3 — R3-F01 startup timing correction, 18 December 2026

**Corrected source** `caea854`, Git version `v2.0.3-61-gcaea854`. Started at bdecd1f. Only Startup.cpp and tools/startup_contracts.cpp changed in the source commit. Release labels remain unset.

Before the fix, the unchanged host renderer reached Deck on its first draw after 850 ms and expired before drawing at 2,300 and 10,000 ms. Immediate rendering started in Scan. These are synthetic host delays. No Wavy02 boot time was measured.

Startup now sets an explicit first-frame-pending flag in begin(). The first active draw samples millis() once for both the start and current time. Unsigned subtraction yields zero on that frame and handles rollover. Only elapsed-time expiry waits for a draw. Cancel, priority interruption and unexpected page changes remain effective while pending. A cancelled draw returns immediately. Existing touch, display-off, shutdown, alarm, timer and network setup paths were reviewed. No added task, buffer, delay, persistent setting, dependency or dynamic allocation.

**Host checks passed.** The native fixture compiles the production startup code and inspects its drawing calls. Delays of 0, 850, 2,300 and 10,000 ms covered animated and static KIDD and System in boot and preview modes. Checked the zero-time sweep, phase boundaries, System staging, active at 2,199 ms and expired at 2,200 ms from first draw, cancellation and interruption before and after rendering, repeated requests, wraparound and first draw at zero. Existing preference, greeting, Classic, None and failure checks passed. Also passed all eight regression tests, MSVC native suites, check_lab, Agenda and location JavaScript, compiler log checks and Git whitespace checks.

Windows PowerShell ran `./build.ps1 -SkipLibraryInstall -ProtectedKey 0` then `./build.ps1 -SkipLibraryInstall`. No retries, compiler errors or compiler warnings. Expected development NVS warning. Crash privacy, storage ELF, partition, OTA and package checks passed. Byte deltas compare with §40.

| Metric | Development | Protected |
|---|---:|---:|
| Compile / total seconds | 509.90 / 512.09 | 511.45 / 513.81 |
| Sketch B | 2,220,310 (+36) | 2,223,582 (+36) |
| App B | 2,220,464 (+48) | 2,223,728 (+32) |
| OTA remaining B | 2,498,128 (−48) | 2,494,864 (−32) |
| Static RAM / compiler remainder B | 124,640 / 203,040 (unchanged) | 124,640 / 203,040 (unchanged) |
| 76 assets / merged B | 932,532 / 16,777,216 (unchanged) | 932,532 / 16,777,216 (unchanged) |

Separate local archives `.git/round3-f01-{development,protected}-caea854` each contain 17 verified files plus SHA256SUMS. Source ZIP revisions verified. All 232 entries in the 14 earlier manifests also verified. Active build matches development. Bootloader, partition bytes and asset payload beyond the version header match §40.

| SHA-256 | Development | Protected |
|---|---|---|
| App | b206bc5f2e2c9bbedf0cdd99fdbe1b03da38ef01745b2e791ef47ab6de92eb46 | 9ac2125bc09f353678a668a4a2b9a4c18997c40333ce0c46fcac178a7d9e80e4 |
| Full | d2a9ce48ff51724de48af73d2300a498f3a85587d3dfa8ce4af7392d31804cf0 | 83abc8e0e4b71a9d638bb175e4760be5ba0410f8ca55a84a7ab6d96f5138b097 |
| Assets | c2a6453b82e81840556342d4fee9e84a52151deb6de00d923509187794e193fc | same |

**Rollback** to §40 source `30da9ba` with its matching `.git/round3-{development,protected}-30da9ba` archive under existing recovery gates. That candidate retains R3-F01. Classic remains available for isolation. Wavy02 acceptance is pending. Time actual cold starts from the first rendered frame, compare previews and cold boots, check skip and priority events during startup, and retain §§39–40 physical checks. No deployment, push or provisioning.

## 42. Round 3 physical acceptance corrections — 18 December 2026

Started at 7de92ca on christmas-2026. A3 handoff read from 2048e8d per §39. Source and host tests committed locally as 0109cf5. See [ROUND3_ACCEPTANCE.md](ROUND3_ACCEPTANCE.md) for the candidate checklist and manual Windows PowerShell commands.

**Developer evidence on Wavy02, development v2.0.3-61-gcaea854 only.** Confirmed MD-349 placement after Radio, instant loading with current SD library, top-level Agenda and retro design, appointment creation/display, background playback from both sources, switching both ways, Snowy Night with both, sustained playback while rendering and automatic background track progression. Confirmed alarm 12/24-hour formatting and setup AM/PM transitions, version identification, Phosphor System, night dim, battery cold boot and retained dimming. Classic accepted unchanged. Complete KIDD observed during preview and boot but rushed. Earlier incomplete boot remains inconsistent with no confirmed cause. No speculative boot changes.

**PA-R3-02.** Startup.cpp/h share the first-render clock for animated KIDD preview and boot. Sweep 0–2 s, deck 2–5 s, flag with branding and optional greeting 5–8 s. Combined the previous flag and welcome frames to fit the three phases. Preserved static and System timing, touch dismissal, priority cancellation and unsigned rollover. Greeting line uses 56 stack bytes instead of 36.

**PA-R3-03.** Ordinary settings lacked both editors. Previously only the Wi-Fi setup name field and token-protected /name handler provided changes. SettingsUi and WifiUi reuse the private keyboard via Settings → Device Name → Edit, even offline. SettingsPage at /settings can submit a proposed name. The X-Phosphor header is a browser cross-origin safeguard, not authentication. Any LAN client can propose a name. Review LAN copies the proposed value into a separate draft for physical Save within the existing editor. The pending proposal lasts two minutes. Reload to see saved state. Existing /name still requires X-Token. No secrets in the page.

net.cpp/h keep rlcd/name as the only persisted identity. Existing values load unchanged. Saves lowercase ASCII letters, preserve digits, collapse space/underscore/hyphen separators and strip unsupported characters and edge separators. Empty normalized edits now fail instead of silently resetting to the default. Write and read-back precede publication. A failed read-back leaves the current display unchanged even if the write reached NVS. Startup personalization uses state.name immediately. Touch349Ui and About show the active network address. DHCP and mDNS keep the boot name until the next manual restart, including after reconnects. Renaming via setup or /name no longer restarts automatically. No new task, profile, playback command or settings export field. Added one boot String, a 32-byte proposal and timestamp, transient name buffers and page text. Actual resource deltas pending.

**Host verification.** One consolidated review covered timing, cancellation, offline and LAN use, storage compatibility, network ownership and playback isolation. Passed check_native.py including production startup and identity helpers with simulated preferences, both host storage configurations, all eight check_regressions.py tests, check_lab.py, check_locations.js including browser name requests, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. Manual commands syntax checked only.

**Pending.** Alex will build, verify, measure and archive both configurations manually. No firmware compilation, candidate artifact verification, deployment or device tests performed in this correction round. Preserve §41 caea854 rollback. Check candidate on Wavy02 including live keyboard, LAN confirmation and playback, then protected acceptance under existing gates. Golden Master unapproved. Deferred Agenda minimum font size and long-title scrolling, plus on-device appointment creation/editing improvements.

## 43. Lab Round 4 — settings and automatic screensavers, 19 December 2026

Started clean at 5addb54 on christmas-2026. Historical A3 handoff from 8764125~1 has the same blob as 2048e8d. Local source c89591b and review correction c3ad644. Firmware v2.0.3-67-gc3ad644. [Wavy02 acceptance, controls and scene IDs](ROUND4_ACCEPTANCE.md). No deployment, provisioning, push or release approval.

**R4.1–4.4.** SettingsUi.cpp/h group the original 18 item IDs and Screensaver in eight fixed categories. Existing HTTP menu IDs and setting handlers remain in place. The left pane retains five 30 px rows, current category and viewport. The root summary ignores taps. Back restores the viewport. Changing items clears pending confirmations and edit state. The saver uses a contextual two-column panel and the original theme, font and EN/TR page names. Browser and reset directions now include the new parent categories.

**R4.5–4.10.** Saver.h uses unsigned elapsed milliseconds, explicit scene bits and one version-tagged uint32 in Preferences ui/saver. Missing, obsolete, malformed or empty values fall back to Off, 5 minutes, Single Snow, All, 60 seconds per cycle. No upgrade write or migration of existing preferences. Only changed user choices write the new key. Failure retains the active config. The last selected scene cannot be removed. The seven named pages take precedence over the inconsistent count of six. Random excludes its previous pick if possible and never rotates. Cycle traverses the declared order independently of visibility. Preview uses the same engine even when disabled.

**R4.11, R4.13–15.** Gadget.cpp/h select a presentation and frame period over the live page. No page entry, audio commands, brightness override, new decoder, task, buffer or scene instance. The existing hidden-page check falls back to Clock. Alarm and completed countdown interrupt the saver, retain its underlying page and use the existing sound policy. Alarm has display priority. When both clear, the user sees the live context with fresh timers. Normal alarms may still acquire radio according to existing rules. Startup, notices, battery question, provisioning, temporary presentations, private Agenda, open apps, edits and confirmations inhibit idle. LocalPlayer.h and Md349.cpp expose confirmation state. Touch349Board consumes down, hold, movement and up before app input. Touch349Ui notices stop the saver and restart idle on return from synchronous update handlers, including failures. Normal Auto Page is suspended during presentation and resumes after a full interval.

Weather uses drawWeather and the existing revision-matched RAM sample, 20-minute refresh and 60-second retry. No fetch on entry or rotation. An offline cold start may show unavailable data. No separate cache or freshness policy. Motion.cpp samples acceleration only. Original gravity, shake and knock processing continues. No motion-driven idle or wake path.

**R4.12 verification.** tools/check_native.py with saver_fixture.py and saver_contracts.cpp passed MSVC tests for all 19 navigation targets, scroll restoration, both languages, four themes, invalid config, write failure, wraparound, 127 nonempty masks, preview, touch suppression, alarm return, delayed notice return and Auto Page timing. Simulated acceleration reached production filtering and Snow's stir decision. No hardware gyroscope path exists. The fixture uses production code excerpts with simulated peripherals and sample weather. Set PHOSPHOR_PREVIEWS to an output directory before running python -B tools/check_native.py to export 19 PNGs. Inspected VFD, C64 and Turkish examples at 640 × 172. Existing startup, media, native ownership, clock and recovery suites passed, plus check_lab.py, eight check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. Self-review corrected notice timing, stale instructions, root scrolling and preview initialization. Audio continuity, live weather, physical timing, dimming and motion remain device checks.

**Windows PowerShell builds.** Used .\build.ps1 -SkipLibraryInstall -ProtectedKey 0 then .\build.ps1 -SkipLibraryInstall at both source boundaries. The reviewed c89591b pair passed before the notice and navigation corrections. Development and protected binaries were 2,227,920 and 2,231,216 B, sketches 2,227,766 and 2,231,062 B, RAM 124,720 B, assets 932,532 B, total times 519.13 and 550.11 s. Both configurations rebuilt for c3ad644. Baselines from e91878f archives with identical firmware inputs to 5addb54. Values below in bytes, compile and total in seconds.

|Configuration|Sketch|Binary|OTA free|Static RAM|Assets|Compile / total|
|---|---:|---:|---:|---:|---:|---:|
|Round 3 development|2223294|2223440|2495152|124688|932532|—|
|Round 4 development|2227862|2228016|2490576|124720|932532|513.55 / 515.86|
|Delta|+4568|+4576|-4576|+32|0|—|
|Round 3 protected|2226586|2226736|2491856|124688|932532|—|
|Round 4 protected|2231174|2231328|2487264|124720|932532|515.83 / 518.43|
|Delta|+4588|+4592|-4592|+32|0|—|

Both below soft thresholds. Compiler RAM remainder 202,960 B. No new explicit dynamic allocation or PSRAM requirement. Saver formatting uses a 24-byte local array. Existing scenes retain their own allocation needs. Runtime heap, DMA, stack and NVS occupancy unmeasured. No compiler warnings. Expected ordinary-NVS warning in development. check_artifacts.py, check_crash_privacy.py and check_storage_elf.py passed for both variants. Each merged image 16,777,216 B, 76 assets. Bootloader, partition table and asset payload after the version header match baseline. New .git/round4-{protected,development}-{c89591b,c3ad644} archives verified including source ZIPs. Rechecked 368 SHA-256 entries in 22 local archives. Development remains active in build/. Protected hardware enrollment, runtime security, recovery and release gates remain open. Next step is separately authorized Wavy02 validation.

## 44. Round 4 review corrections · 19 December 2026

Clean christmas-2026 baseline 06bf573. A3 handoff from 2048e8d as in §43. Reviewed source and tests committed locally as 7047c73, firmware v2.0.3-69-g7047c73. [Wavy02 checks, artifact manifests and conditional manual installation](ROUND4_ACCEPTANCE.md).

- **R4-F01 disproven for the production tap path.** Touch349Board::trackGesture calls Gadget_Contact(false) before dispatching Tap. Only then does SettingsUi_Tap start Preview. No later release from that tap remains. The next down stops the saver and skip_contact_, long_sent_ and down_used_ suppress hold, app edges and release. No pending state needed. Tested Preview with Auto off in all modes, next tick presentation, independent wake, Settings restoration, priority cancellation and no restart.
- **R4-F02 confirmed for consumed releases.** Ordinary Settings and app gestures already timestamped before handler dispatch. A consumed down, long press or saver dismissal could outlast the Auto Page period without dispatch on lift. Screen wake bypassed normal contact tracking entirely. The extended native test failed on the original code. Gadget.cpp now records both contact edges, removing the redundant app-down assignment. Touch349Board.cpp reports dark-screen wake and tracks the suppressed contact through release. Auto Page still checks both elapsed times and active contact. Saver idle, scene periods and priority return keep their own timing. Verified tap, simulated app consumption, long hold, saver and screen wake through 32-bit wrap with no turn before 60,000 ms from release.
- **R4-F03 disproven for accelerometer input.** The nonphysical gesture caller is the touch command. Its Auto Page timestamp does not feed Engine::idleSince. Remote navigation can still deliberately enter a mode that inhibits idle. Motion consumers use gravity, shake or knock for scenes, tools and games. No gesture injection found. Repeated simulated samples did not postpone entry on Clock, Settings, Radio or MD-349. Active Snow stirred. Motion and nonphysical taps left previews running.
- **R4-F04 disproven.** Each changes only in Cycle. An invisible Each tap leaves the encoded value equal, skipping persistence. Scenes only opens outside Single with Selected. Blank slot 6 returns. Tested all mode and selection pairs, including retained Selected in Single. Layout and hit-testing unchanged.

**Host review.** tools/saver_fixture.py and saver_contracts.cpp exercise production excerpts including board polling, gesture tracking, saver dispatch, page scheduling and timer completion with simulated peripherals and app responses. Checked alarm, countdown, delayed notices, failed and successful preferences writes, 127 nonempty masks, both languages, four themes and 19 navigation targets. Passed check_native.py including both storage variants, startup, ownership, SD and recovery, check_lab.py, all eight check_regressions.py tests, check_agenda.js, check_locations.js, check_compiler_log.ps1 and Git whitespace checks. No change to audio ownership, Weather cache, brightness policy, startup, credentials, SD or crash handling. Host tests do not establish live playback, network, display, sensor or persistence behavior.

**Build results.** One Windows PowerShell 5.1 build per variant with .\build.ps1 -SkipLibraryInstall -ProtectedKey 0 followed by .\build.ps1 -SkipLibraryInstall. Deltas from §43 c3ad644 in bytes. Durations in seconds.

|Variant|Sketch|Application|OTA free|Static RAM|Assets|Compile / total|
|---|---:|---:|---:|---:|---:|---:|
|Protected|2231202 (+28)|2231344 (+16)|2487248 (−16)|124720 (0)|932532 (0)|541.71 / 544.03|
|Development|2227890 (+28)|2228032 (+16)|2490560 (−16)|124720 (0)|932532 (0)|519.15 / 521.47|

Small code and image alignment changes fit existing budgets. Compiler RAM remainder 202960 B. No added dynamic allocation, buffer, task, decoder or persistent field. No compiler warnings. Expected development ordinary NVS warning. Both packages passed check_artifacts.py including check_crash_privacy.py and check_storage_elf.py. Verified storage flags, dump writer exclusions, 16777216 B merged images, partition digest and offsets, bootloader, boot selector image and all 76 assets. Only the pack version field differs from §43. Verified 368 prior SHA-256 entries in 22 archives and 402 in 24 after archiving both variants with source ZIP integrity and revision checks. Development remains in build/.

**Pending.** No board access, deployment, enrollment, push or release approval. Confirm actual Wavy02 storage, security and slot selection before any installation. Physical validation including prolonged contact, live and offline Weather, audio continuity, Night Dim, battery, runtime memory margins, crash privacy and protected recovery remains outstanding.

## 45. Lab Round 5 · 19 December 2026

Started clean at a09a2bd on christmas-2026. Used the historical A3 handoff in 2048e8d per §39. Local source and tests 9dd16f7, firmware `v2.0.3-71-g9dd16f7`.

### Operator evidence for Round 4 only

The operator reported a partial Wavy02 test of development firmware `v2.0.3-69-g7047c73`. ESP32-S3 v0.2 reported 16 MiB flash and embedded 8 MB PSRAM. Runtime PSRAM availability and use remain unknown. Secure Boot and Flash Encryption were disabled. HMAC block 0 was unenrolled, so the operator selected development firmware for lab testing.

The full 16 MiB backup and a second independent read had identical SHA-256 hashes. Bootloader and partition table matched the candidate, OTA metadata selected `ota_0`, and the assets differed. The operator wrote the application at `0x10000` and assets at `0x910000`. Both passed esptool hash verification. Persistent storage, bootloader, partition table and OTA selection were left intact.

The restructured Settings menu worked and Screensaver was accessible. Idle activation after five minutes, random selection and timed changes at five-minute intervals were observed. Snow, Fireplace and LighthouseShip appeared. Radio continued through activation, display and observed transitions. Picking up and moving the device left the saver active. One tap dismissed it. The report does not establish which mode was active for each transition.

No functional defect surfaced in this session. The item previews invited ineffective taps and AUTO ON / AUTO OFF was unclear. All broader checks remain open, including runtime memory margins, full media and interruption coverage, protected operation and recovery.

### Implementation and feasibility

- R5.1 and R5.2 change only presentation in SettingsUi.cpp. Each category has two or three pre-wrapped lines per language beneath a heading and divider. The table adds 48 constant pointers (192 bytes on target) plus strings in flash. No new firmware buffer, heap allocation, task, preference or migration. The existing first saver button now reads ON/OFF or AÇIK/KAPALI. Hit testing, item IDs, navigation, timers, preview and media paths are unchanged.
- R5.3–R5.5 deferred after reviewing RadioFace.cpp. buildPose draws both people into one 26 × 32 cell grid and buildPoses packs seven composite poses into row masks. him draws only part of the man for steps and spin. Neither figure has independent placement or orientation. The sway includes arms across both bodies and the spinning skirt reaches column 11. Mirroring halves would cut those shapes. A future implementation could reuse beat timing, hop and drawCells, but would need separate figure geometry, new hand and arm joins, skirt clearance and pose-by-pose comparison with the original. No renderer, preference or menu changes. R5.6 SLAY depends on that work and was deferred.
- Host checks passed with check_native.py (including both storage paths), check_lab.py, all eight check_regressions.py cases, check_locations.js, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. tools/saver_contracts.cpp exercises the production list, font, palette, decoration, tap and saver drawing code with simulated peripherals. Checked line widths, ink, right margin, inactive summary taps, left activation, all 19 items, Back and scroll restoration across 8 categories × 2 languages × 4 themes. Compared both activation button states pixel by pixel with localized reference buttons.
- Local production-renderer previews in `.git/round5-previews/` include `summary-0-0.png`, `tr-summary-1-0.png`, `summary-2-5.png`, `tr-summary-3-7.png`, `off.png` and `tr-single.png`. To regenerate, set PHOSPHOR_PREVIEWS to an output directory before running python -B tools/check_native.py. Summary filenames use optional tr-, theme 0–3 and category 0–7 in menu order.

### Verification and next checks

One Windows PowerShell 5.1 build each, first `.\build.ps1 -SkipLibraryInstall -ProtectedKey 0`, then `.\build.ps1 -SkipLibraryInstall`. Byte deltas against §44. No compiler warnings. Expected ordinary NVS development warning.

|Variant|Sketch|Application|OTA free|Static RAM|Assets|Compile / total seconds|
|---|---:|---:|---:|---:|---:|---:|
|Protected|2232194 (+992)|2232336 (+992)|2486256 (−992)|124720 (0)|932532 (0)|563.65 / 565.97|
|Development|2228894 (+1004)|2229040 (+1008)|2489552 (−1008)|124720 (0)|932532 (0)|524.44 / 526.76|

Both fit the soft budgets. Compiler RAM remainder 202960 bytes. Runtime margins remain unmeasured. Both passed check_artifacts.py, check_crash_privacy.py and check_storage_elf.py including panic ownership and absence of SDK dump writers. Verified variant flags, binary version, identical merged and full images within each build (16777216 bytes), application offset, partition layout and digest. Bootloader, partition table and boot selector match the corresponding §44 archives. All 76 asset entries and payloads match outside the version field. Development remains in build/.

|Local directory under .git|SHA-256 of SHA256SUMS|
|---|---|
|round5-protected-9dd16f7|4F5D3B5C9C41CD891591C57B70DF958D1562B788462EBD53C0457B994F8A5A34|
|round5-development-9dd16f7|EEB8A71FDACE0E5EAF32038E4F151AEFF1855F49D20F08D09F72216F882840A7|

Verified 402 prior SHA-256 entries in 24 archives and 436 in 26 afterward. Both source ZIPs passed CRC, full Git revision and changed-file checks with SHA-256 590C784A90BEE8282C279813F91442D9C5329E580EC04BC671DBE91A76EDABB0.

Round 5 hardware acceptance is pending. See [Wavy02 observations and follow-up checks](ROUND4_ACCEPTANCE.md). No deployment, provisioning, push or release approval.

## 46. Lab Round 5 — Wavy02 physical acceptance · 19 December 2026

The operator completed the Round 5 physical acceptance checklist on Wavy02 using the development configuration. This supersedes the pending hardware acceptance status in §45 for the tested configuration only. Implementation, host regressions, both firmware builds, artifact/security verification, independent diff review, pre-installation backup, installation and flash verification were completed before acceptance.

|Acceptance group|Individual results|Total|
|---|---|---:|
|A — Boot and persistence|A01–A07: PASS|7/7|
|B — Round 5 usability|B01–B14: PASS|14/14|
|C — Regression checks|C01–C07: PASS|7/7|
|**Physical acceptance**|**All reported checks passed**|**28/28**|

No regression was reported during these checks. Background audio, automatic screensavers, motion interaction and battery-only startup were accepted on the lab device. This is operator-reported physical evidence, not an independent hardware measurement by the reviewer.

### Before Robin's firmware update

- Change the About screen's GitHub distribution link to `https://github.com/CallexSC/phosphor` (operator request during A02). Audit other firmware-specific support links for consistency. Preserve Melih's original authorship, upstream attribution and license notices.
- Keep this a narrowly scoped change. Preserve centralized version identification, rebuild and verify both configurations, archive the resulting artifacts and confirm the displayed link before distribution.
- Do not automatically deploy to Robin's device. The recipient update remains a separate decision.

### Deferred usability proposal

During B01 the operator suggested a bottom-edge upward swipe as a Settings shortcut. This is optional and deferred until after Christmas. Proposed gesture ownership is determined by the initial contact position and retained until release, preventing a Settings gesture from also changing Radio or MD-349 volume. Ordinary vertical volume gestures, horizontal page navigation and screensaver dismissal must remain intact. Returning to the previous page when leaving shortcut-opened Settings is a proposed refinement, not an approved implementation. Physical gesture testing is required before acceptance.

### Remaining qualification and backlog

- Runtime heap, DMA, stack, PSRAM availability/use and NVS occupancy measurements.
- Comprehensive media lifecycle and interruption coverage beyond the accepted checklist.
- Protected storage, hardware enrollment, runtime security and recovery validation under the existing gates.
- Independent radio dancer geometry and MM / FF / Random / SLAY options remain deferred as described in §45.

**Status:** Round 5 physical acceptance passed on Wavy02 (28/28). No protected-hardware acceptance or full release qualification is implied. Golden Master approval remains outstanding. The GitHub link change and gesture proposal are not implemented by this documentation update. Today's source changes are ready for the operator's Git push decision; no push is performed by this entry.

## 47. Lab Round 6 — Navigation and everyday usability

Started on christmas-2026 at ddac8de. Only documentation changed after the accepted Round 5 source 9dd16f7. The supplied untracked plan stays outside the commit. Historical A3 handoff from 2048e8d per §39. Source checkpoint 65b752e, version `v2.0.3-74-g65b752e`. No later round started.

### Decisions and limits

- **R6.1–R6.2** SettingsUi About now uses `https://github.com/CallexSC/phosphor` in both locales, including the newer-release layout. Pitch 1 fits the entire address inside the panel. The VFD font displays uppercase. Check legibility on glass. The local settings address remains separate. UpdateCheck.cpp still references the upstream notification manifest and site. Its comparison requires a plain release version and does not install firmware. The current Git-suffixed build is ineligible for that comparison. README badges, issue links, release notes and attestations, docs/index.html installer, source, license and star count refer to upstream. Do not treat those packages as fork builds. Revisit notification branding before a plain tagged release. No changes to attribution, copyright or GPL notices.
- **R6.3–R6.5** Touch349Board records initial coordinates and maximum Manhattan travel. Gadget reserves y 156–171 for opening and y 0–15 for closing shortcut Settings only. Release needs at least 72 px toward the opposite edge and twice the horizontal displacement. Existing horizontal swipes win. Under 20 px of travel preserves tap/hold. Larger cancelled edge drags are consumed, including returns to origin. This keeps them away from volume and accidental taps. Non-edge vertical input retains its existing handler. The hold test now considers maximum travel, so a drag returning to its origin cannot become a hold.
- Only physical ring-page contacts qualify. Agenda owns selection, private editing and consent. Running apps including games and tools, temporary displays, startup, active saver/preview, setup, low-battery prompts, alarms, timer completion and MD-349 confirmations are excluded. Fish Tank and other scenes remain eligible in ordinary navigation. Saver wake and startup cancellation still consume the entire contact. Top-edge return checks SettingsUi_Modal plus pending city and time-zone selections. Complete or cancel an editor first. Ordinary Settings entry, scrolling away from the top strip and horizontal navigation keep their existing semantics.
- Return uses the originating mode. While covering MD-349, Gadget_Tick skips Apps_Tick page synchronization so Md349::enter does not clear the library/storage view or request Open again. Its tick callback is null. Media and SD owners keep running. Horizontal navigation abandons the shortcut, and existing priority transitions, page hiding and explicit media changes still apply. No new persisted preferences, tasks, timers, assets or heap buffers. Added fixed state consists of two modes, two flags and a travel counter.
- **R6.6 complete, R6.7 deferred** Touch349Board::checkButtons debounces taps over 30 ms. BOOT (GPIO0) at reset is reserved for ROM download recovery. At runtime a tap acknowledges timer/alarm or steps brightness/wakes the display. Holding 5 s triggers Wi-Fi reset, suppressing the tap. Settings also has a two-hold reset path. PWR (GPIO16) is gated until startup release. Tap wakes, acknowledges timer/alarm or toggles display. Holding 3 s shuts down through the battery latch with USB dark-screen and wake guards. Holds fire while pressed. Both buttons are allocated. No safe spare short press, so no manual lock or unlock gesture and no change to automatic saver operation.
- **R6.8** The original animated sequence was Scan, Deck (MD-349 DIGITAL AUDIO SYSTEM), Welcome (flag). Interpreted the request to remove the middle presentation by its visible title. The 2 s scan now goes directly to 3 s of flag/welcome, including anonymous mode. Static KIDD retains the original standalone deck for 2.2 s. First draw remains time zero. Confirm this interpretation during physical review.

### Host verification

Passed python -B tools/check_native.py (including storage variants, startup, Settings, saver, media, calendar and recovery), check_lab.py, all eight check_regressions.py cases, node tools/check_locations.js, node tools/check_agenda.js, Windows PowerShell tools/check_compiler_log.ps1 and Git whitespace checks. Extended saver_contracts.cpp / saver_fixture.py and startup_contracts.cpp with production gesture recognition, page timing, KIDD phase boundaries, delayed draw, rollover, cancellation, repeated return, short/reversed/diagonal motion, setup during a contact, mock modal and staged guards, conventional entry, saver dismissal and app tick checks. The host fixture substitutes peripherals and records dispatched gestures. It does not measure touch precision, actual gain, SD or playback continuity. Local PHOSPHOR_PREVIEWS output in `.git/round6-previews` includes scan.png, welcome.png and about.png with fixture identity and preview version.

### Firmware evidence

Windows PowerShell 5.1, Arduino CLI 1.6.0, ESP32 3.3.12, Python 3.14.6, esptool 5.7.0. One `.\build.ps1 -SkipLibraryInstall -ProtectedKey 0` followed by one `.\build.ps1 -SkipLibraryInstall`. No compiler warnings. Expected development ordinary NVS warning. Byte deltas against §45.

|Variant|Compiler sketch|Application|OTA free|Static RAM|Assets|Compile / total seconds|
|---|---:|---:|---:|---:|---:|---:|
|Protected|2232846 (+652)|2232992 (+656)|2485600|124736 (+16)|932532 (0)|549.16 / 551.55|
|Development|2229530 (+636)|2229680 (+640)|2488912|124736 (+16)|932532 (0)|521.52 / 523.85|

Both below soft limits. Compiler RAM remainder 202944 bytes. Runtime heap, DMA, PSRAM, task stacks and storage occupancy remain unmeasured. Both passed check_artifacts.py, check_crash_privacy.py and check_storage_elf.py. Verified storage flags, version and fork URL in binaries, project panic ownership and absence of SDK dump writers, partition digest, application at 0x10000, two 4718592-byte OTA slots, full and merged image equality (16777216 bytes) and separate assets at 0x910000. All 76 asset entries and payloads outside the version field, bootloader, partition table and boot selector match §45. Development remains in build/. Verified archive copies and all manifest entries.

|Local archive under .git|SHA-256 of SHA256SUMS|
|---|---|
|round6-protected-65b752e|342879921DD32A6AF48E5D3B5805DCEFB78528C61623C0104F0B1A4971A3B8ED|
|round6-development-65b752e|7342B5C3929A4DAD1B0431737DD1D576C92DF341E61EDE06ADB5EECB520791B6|

### Wavy02 acceptance pending

After separately authorized deployment of the development candidate with disposable lab data, repeat the §46 checks and record these observations.

1. Verify About version, fork address and local hostname in four themes and both languages. Check all 19 Settings entries, persistence, category summaries, Back and scroll restoration.
2. Check animated and static KIDD at boot and in preview, name opt-out, cancellation, timer/alarm interruption and transition without a blank interval.
3. Repeat bottom-up and top-down gestures on Clock, Fish Tank, Radio and MD-349. Try short, slow, reversed, diagonal and horizontal drags, taps, holds and near-edge starts. Check unchanged gain, track, library position and controls. Verify ordinary volume swipes outside the edge.
4. Check conventional Settings scrolling, shortcut return, horizontal exits, password/name and time editors, staged location changes, SD confirmations, Agenda, games, setup and low-battery prompts. No unintended exit or activation.
5. Exercise saver timeout, rotation, gyro, dismissal and preview with background streams and SD playback. Check remount/removal, alarms, notifications and repeated transitions while monitoring resource margins.
6. Verify brightness, alarm acknowledgement, display wake, battery start, shutdown and Wi-Fi provisioning. Reserve destructive recovery tests for separate approval. No manual lock is expected.
7. On corrected development candidate `v2.0.3-77-g8456933`, play a track and note the MD-349 library position. Open shortcut Settings before the low-battery question appears. With the prompt visible, tap over an actionable row. Expect prompt dismissal, temporary 20% dim request and no row activation. Confirm the next tap works normally. Swipe back and check library position, uninterrupted sound, track progress and SD access. Check charging clears the temporary dim. Across separate prompt cycles check ordinary Clock acknowledgement, timeout without dimming and no hidden acknowledgement in full-screen MD-349 or Lamp.

Local candidate only. No push, device operation, enrollment, protected hardware validation or release approval. Round 11 remains outside this assignment.

### Round 6 targeted source review of 65b752e

- **R6-F01** Horizontal navigation is an intentional exception to edge ownership. Touch349Board::trackGesture dispatches a qualifying horizontal swipe before Gadget_EdgeRelease, including from either reserved strip. Otherwise the edge consumes a drag once peak Manhattan travel reaches 20 px, even if it reverses, falls short or loses eligibility. The 34 px vertical volume threshold cannot be reached below that cutoff. Smaller movements remain taps or holds, so a tap on an MD-349 volume key can still adjust gain. See tools/saver_contracts.cpp lines 364–386.
- **R6-F02** Apps_Tick only synchronizes the page and calls an optional tick. APP_MD349 has no tick. Radio.cpp radioTask continues serviceStorage and pump independently, including SD checks, browsing, decoding, EOF and fault handling. Shortcut return retains the same app. Horizontal exit clears returnPage in goPage. Alarm or timer replacement clears it in saverTick before Apps_Tick resumes. Priority over an active saver instead preserves the underlying page.
- **Open prompt defect** During Settings over MD-349, the retained app still reports full_screen. Gadget.cpp lines 1305–1307 render the low-battery prompt based on the visible page, but line 1443 tests Apps_FullScreen() directly. If the prompt arrives during the overlay, a tap can reach Settings instead of accepting dimming. Source finding only. No firmware changes, rebuilds or hardware checks in this review.

### Low-battery prompt correction following e7a820f

Source `8456933`, firmware `v2.0.3-77-g8456933`. Gadget.cpp now shares fullScreenApp(mode) between banner rendering and tap routing. Only Mode::App and app pages consult Apps_FullScreen(). A retained MD-349 under Settings therefore cannot veto the prompt tap. The existing acknowledgement clears the prompt, requests temporary dimming and returns before Settings dispatch. Eligibility, expiry, priority ordering, edge arbitration and global app semantics are unchanged. Reviewed adjacent touch-down, saver, startup, alarm/timer, Wi-Fi, private app and synthetic input guards. No other retained full-screen mismatch found. No new state, allocation or service changes.

Extended tools/saver_fixture.py and tools/saver_contracts.cpp. The new acknowledgement assertion failed against the original handler and passed after the correction. Production dimTick, touch routing, Apps_Tick, syncPage and MD-349 lifecycle callbacks exercised with simulated peripherals. Verified first tap consumption, second tap dispatch, temporary 20% request, charging reset, Clock, hidden prompts on MD-349 and a full-screen menu app, timeout and return with library flag and index preserved, without extra Open or storage resets. A temporary combined run using the media fixture exercised serviceStorage and pump at five checkpoints across entry, prompt, tap and return. The simulated audio loop advanced with no extra stops and ready storage. Physical audio and display behavior remain pending.

Passed check_native.py including both storage paths, check_lab.py, all eight check_regressions.py cases, check_locations.js, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. No preview exports. Exactly one native Windows PowerShell build each with `.\build.ps1 -SkipLibraryInstall -ProtectedKey 0` followed by `.\build.ps1 -SkipLibraryInstall`. No compiler warnings. Expected ordinary NVS development warning. Deltas in bytes against 65b752e.

|Variant|Sketch|Application|OTA free|Static RAM|Assets|Compile / total seconds|
|---|---:|---:|---:|---:|---:|---:|
|Protected|2232930 (+84)|2233072 (+80)|2485520 (−80)|124736 (0)|932532 (0)|544.35 / 546.70|
|Development|2229614 (+84)|2229760 (+80)|2488832 (−80)|124736 (0)|932532 (0)|522.50 / 524.95|

Both passed check_artifacts.py, check_crash_privacy.py and check_storage_elf.py including panic ownership and absence of SDK dump writers. Verified storage flags, firmware identity, partition digest, both 4718592-byte OTA slots, application offset and merged/full equality at 16777216 bytes. Boot components, partitions and all 76 asset payloads match 65b752e. All measured resources remain below soft limits. Runtime margins remain unmeasured. Development left in build/. Verified archive copies and manifest entries.

|Local directory under .git|SHA-256 of SHA256SUMS|
|---|---|
|round6-protected-8456933|0515B922425580E2A8676FD42FCE9C249DDEBB7837C19B35D7AE428E38D55A9C|
|round6-development-8456933|1394B6DB8A34DCB516525166357C20FD9FA24583ADCA27A364E765286E086029|

Source and compile correction complete. §47 Wavy02 checks including item 7 remain pending. No deployment, provisioning, push, release approval or subsequent round.

## 48. Lab Round 11 — startup design review

Started on christmas-2026 at 86aa257 with the untracked On-Wavy plan preserved. Historical A3 handoff from 2048e8d per §39. Firmware remains at 8456933 during design review.

### R11.1–5 feasibility

Reviewed [Hackers-Plymouth](https://github.com/mainframed/Hackers-Plymouth/tree/4ef388e1e9384cd3c48f7515c719f458a65ab118), README, recursive file inventory, first PNG headers, generate.sh and Lord Nikon playback script. The author describes video-derived sequences converted with FFmpeg and pngquant. No LICENSE or COPYING file or explicit redistribution grant found. Exclude third-party images, video and scripts. The generator scales to height and the player centers frames.

|Theme|PNGs|PNG bytes|First frame|Width at 172 px high|
|---|---:|---:|---|---:|
|Acid Burn|47|13,315,331|3200 × 1800|306|
|Cereal Killer|36|30,414,728|3200 × 1800|306|
|Crash Override|37|14,418,530|2403 × 1800|230|
|Lord Nikon|31|13,730,597|3200 × 1800|306|

Each original set exceeds the 6 MiB asset partition. Even 31 full-panel raw RGB565 frames would take 6,824,960 bytes. Fitting to width would crop vertically. Proposed original 640 × 172 compositions use the existing 220,160-byte canvas, theme inks, bounded integer drawing and elapsed time. No additional frame buffer, decoder, task, heap allocation or asset pack growth expected. Code size and device frame cost remain unmeasured.

Host-only opening and settled stills in `.git/round11-previews` from the MSVC saver fixture with a temporary drawing routine using production Vfd.cpp and Startup.cpp helpers, fixture name LAB. Tunnel expands nested perspective frames into a centered title and greeting. Optic pairs a pixel iris with a typed title and optional greeting. These demonstrate layout only. Existing tools/startup_contracts.cpp passed separately for baseline timing, delayed first draw, wrap, interruption, settings and preview.

### Approval and remaining acceptance

R11.6–8 require design selection. Recommend retaining Classic, System, KIDD and None with their existing preference values and opt-outs. Verify new choices, invalid bytes, write failure, greeting bounds, static mode, both languages, preview, first draw, rollover and cancellation before the two firmware builds. No Round 11 build or archive at this checkpoint.

On Wavy02 after consolidated deployment, check cold boot and Settings preview across themes, motion cadence, legibility, longest name, anonymous and static modes, preference retention, touch skip without click-through, alarm/timer and power interruption, seamless return, audio continuity and runtime memory margins. Earlier checks including §47 and protected qualification remain pending.

## 49. Lab Round 11 — approved assets and R11.5 feasibility checkpoint

Started at 46b33bc on christmas-2026. Only DEVNOTES changed since verified Round 6 source 8456933. Read the A3 handoff from 2048e8d per §39. Updated the operator's untracked On-Wavy plan in place. Retain CLASSIC by default, PHOSPHOR SYSTEM, KIDD MD-349 with Round 6 timing, and NONE/YOK as the opt-out. The operator approved CRASH OVERRIDE and CEREAL KILLER. Preserve startup bytes 0–15 including Static and Anonymous flags.

### Host evidence

Pillow 13.0.0 decoded both supplied 640 × 172 4-bit GIFs. Each uses 16 opaque colours and disposal 1 (retain previous frame). Composite partial updates before converting to the panel palette. Preserve the actual sequence of delays for one pass.

|Source|Bytes|Frames (partial)|80 / 90 ms counts|Duration|SHA-256|
|---|---:|---:|---:|---:|---|
|crashoverride_640x172_4bit.gif|71849|52 (46)|35 / 17|4330 ms|a0c56e6db52d054b14c28a52c1fe0fcc2e9aafdda79cf5ee07232ab12c7a5ec1|
|cerealkiller_640x172_4bit.gif|186473|25 (12)|17 / 8|2080 ms|0231a8ef658b795528a1e6a4f248361f643d97108b2edaddf42a2e21f2b6ff9d|

No GIF decoder found in firmware or vendored libraries. Assets.cpp maps PHPK from flash. RetroScene.cpp reads indexed .img pictures using RGB565 palettes and byte pairs for run length and colour index. Two temporary local tools/pack_assets.py trials included all 76 baseline entries (932532 bytes).

|Trial|Entries|Pack bytes|Increase|Free of 6291456|
|---|---:|---:|---:|---:|
|Raw GIFs under short names, storage only|78|1190921|258389|5100535|
|One .img per composited frame, no timing metadata|153|3941632|3009100|2349824|

For the second trial verified lossless RGB reindexing before RGB565 conversion, full index round trips with runs capped at 255 and byte equality of all packed entries. Temporary packs discarded. No production playback or device measurements. A narrow extension could share picture validation and expand runs directly into the existing canvas, avoiding the 220160-byte PSRAM background cache used by RetroPicture_Draw. No additional framebuffer or device GIF dependency expected. Validate pack offset arithmetic before reading, handle unmapping and reject malformed runs. Keep local conversion opt-in and separate from distributable builds.

### Target conflict and active backlog

The assignment specifies no PSRAM. The earlier Wavy02 report records 8 MB embedded PSRAM (§45), and build.ps1 selects PSRAM=opi. Touch349Board.cpp lines 97–115 require canvas_, scratch_ and anim_ in PSRAM (3 × 640 × 172 × 2 = 660480 bytes plus separate DMA buffers). Allocation failure returns before panel and Gadget initialization. Even one canvas exceeds the Round 6 compiler remainder of 202944 bytes. A PSRAM-free port would require display architecture changes outside Round 11. Confirm the existing PSRAM target or separately scope that port.

The [mainframed/Hackers-Plymouth](https://github.com/mainframed/Hackers-Plymouth) attribution and §48 rights findings apply. No artwork redistribution grant established. Keep inputs, derivatives and any containing builds local pending clearance. No artwork added to Git or build/.

R11.6–8 pending target resolution. Implement shared boot and preview, fallback and interruption handling, then verify timing including delayed draw and rollover, frame fidelity, malformed assets, repeated preview, cleanup, settings and Round 6 regressions. Run both builds and security checks only after host verification. No firmware changes, new dependencies, builds, deployment or provisioning at this checkpoint. Retain §48 physical checks including actual Wavy02 pacing, heap and display quality.

## 50. Lab Round 11 — local startup integration

The operator resolved §49 (094950f) by confirming 8 MiB PSRAM and preserving the Round 6 build and buffer strategy. Source and tests dd2f542 on christmas-2026, firmware v2.0.3-81-gdd2f542. R11.5–8 source and compile checks complete. See [local reproduction and physical acceptance](ROUND11_ACCEPTANCE.md). The supplied On-Wavy plan remains untracked by design.

### Playback and verification

The explicit build.ps1 -LocalStartupGifs option passes the approved directory to pack_assets.py. startup_assets.py pins both source hashes, checks timing and disposal, composites frames with host Pillow and verifies exact reindexing before RGB565 conversion. Each full picture includes a CRC32 trailer. Default packaging at equal version matched the Round 6 pack byte for byte. No artwork in Git. Keep these builds local pending artwork clearance per §49.

RetroScene.cpp shares the .img parser and expands checked unit-scale runs straight into the existing VFD canvas. Assets.cpp guards entry offset overflow. No new firmware dependency, task, heap allocation, retained mapped pointer or framebuffer. The existing mapping covers a larger flash range. Development ELF entry instructions reserve 128 bytes for startup::draw and 64 for RetroFrame_Draw, excluding callees. These are individual stack frames. Peak stack, mapping overhead, DMA and heap margins remain unmeasured.

Startup.cpp and Gadget.cpp use one playback path with unsigned elapsed time anchored at first draw. Mark dirty at source frame boundaries. If rendering stalls, resume at the current frame to preserve overall duration. Cancel on completion, skip, priority change, mode exit or invalid frame. Missing opening asset at boot selects the existing Classic notice in firmware.ino. A failed decode clears partial pixels and requests the underlying UI. No temporary decoder state needs freeing.

SettingsUi.cpp retains the old cycle through NONE/YOK then offers CRASH OVERRIDE and CEREAL KILLER when present. New stored base values 16 and 17 preserve flags 4 and 8. No migration or default change. The supplied art has no greeting overlay, so hide that control while retaining its preference. Animation off shows zero-based frame 26 or 12 for 2200 ms. Existing KIDD, System and Classic behavior preserved.

Passed check_native.py with synthetic inputs and separately with both approved GIFs. The latter used the production startup and RLE drawing code against a host canvas with fixture peripherals. All 77 frames matched source at RGB565 precision. Local stills in .git/round11-local. Tested all preference bytes, write failure, repeated previews, delayed draw, rollover, every deadline, static mode, cancellation, priority interruption, missing frames, malformed headers, runs, indices and CRC failure. Round 6 Settings, prompt, MD-349 and saver checks passed. Also passed check_lab.py, eight check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and whitespace checks.

### Local builds

One Windows PowerShell build per variant with -SkipLibraryInstall and -LocalStartupGifs, protected first with -ProtectedKey 0. No compiler warnings. Expected local artwork and ordinary development NVS warnings. Byte deltas against §47 source 8456933.

|Variant|Sketch|Application|OTA free|Static RAM|Compile / total seconds|
|---|---:|---:|---:|---:|---:|
|Protected|2233882 (+952)|2234032 (+960)|2484560|124736 (0)|549.87 / 553.74|
|Development|2230526 (+912)|2230672 (+912)|2487920|124736 (0)|530.89 / 534.89|

Both packs contain 153 items, 3941938 bytes (+3009406), 2349518 free of 6291456. SHA-256 fd4e14882957cbd788f41ecea0f61c3d0622e7dbc768e8a46e498b644a5f3f60. All measured resources below soft thresholds. Both passed check_artifacts.py with local inputs, check_crash_privacy.py and check_storage_elf.py. Verified identity, application placement, partitions and digest, protected padding, all payloads, merged/full equality at 16777216 bytes, storage modes and project dump ownership with SDK flash, UART and ELF writers absent.

|Local directory under .git (19 verified files each)|SHA-256 of SHA256SUMS|
|---|---|
|round11-protected-dd2f542|815846271DDC1D679983C1B779AD4DBDB8B2C81826070D8E08197A32B87F60F6|
|round11-development-dd2f542|768351F746234FAD6547371FBB5C070E25E66A89E6725B7484956CE2ED9034D4|

Development left in build/. Active backlog includes Wavy02 timing, fidelity, interruptions, persistence, audio and memory under load, §47 prompt acceptance, artwork rights and separate protected qualification. No deployment, provisioning, release, push or subsequent round.

## 51. Round 11 corrective optimization — R11-F01 through F05

Started at 4625dc4 on christmas-2026 with only the operator's untracked implementation plan. Historical A3 handoff from 2048e8d per §39. Preserve dd2f542 and its archives for comparison. Corrective source and tests 193208b. Round 11 remains unaccepted pending review and [Wavy02 checks](ROUND11_ACCEPTANCE.md).

### Phase A measurements

Host trials used the §49 GIFs, each with 16 distinct opaque colours across the entire animation, still 16 at panel precision. Pack growth includes the PHPK directory and alignment. The trial representations below use a 48-byte header with palette, 12 bytes per frame and a four-byte CRC per movie. Native GIFs retain their own metadata. The old RLE pack is the actual §50 reference. Only PLZ1 was implemented for playback.

|Representation|Crash bytes|Cereal bytes|Pack growth|Total pack|
|---|---:|---:|---:|---:|
|Original independent .img RLE|2534020|472870|3009406|3941938|
|Native GIF storage trial|71849|186473|258389|1190921|
|4-bit run minus one plus 4-bit colour|1437777|351733|1789577|2722109|
|Independent nibble-packed zlib level 9|293205|206258|499529|1432061|
|Every fourth frame full, other frames XOR then zlib|93932|269529|363528|1296060|
|Smaller of full or XOR zlib with same key interval|93201|179820|273085|1205617|
|Selected adaptive LZW|149411|193176|342652|1275184|

The raw GIFs meet the ideal storage goal. No native decoder is present. A streaming GIF implementation would need container parsing, compositing, a dictionary and handling of partial updates. Seeking to the static still or recovering after a stall can require replay from the beginning. An external decoder adds licensing and maintenance review. Simple RLE misses the acceptable target. Independent DEFLATE fits the acceptable range. Adaptive DEFLATE saves another 69567 bytes over PLZ1, but the SDK miniz interface uses a 32768-byte history window or full output (55040 bytes packed). XOR reconstruction also needs prior indices or conversion back from RGB565. The selected single codec avoids a second image buffer and bounds reconstruction to four frames. Rejected decoder binary costs and device throughput were not measured.

### Implementation and review

- **F01–02.** tools/startup_assets.py verifies source hashes, composites using Pillow, stores palette and per-frame elapsed durations, and picks a full or shorter retain-pixel delta per frame. Force a key at least every fourth frame. Crash has 39 deltas and Cereal 6. StartupMovie.h reads versioned PLZ1 dimensions, count, still index, total duration, offsets, lengths, delays and key flags. LSB-first codes grow from 5 to 12 bits with implicit dictionary reset. This is a private frame stream, not GIF bitstream compatibility. Startup.cpp keeps the existing absolute first-draw clock and static display period. RetroScene no longer contains the old startup decoder.
- **F03.** Selection and begin require a complete immutable mapped file and successful PSRAM allocation. Check size up to 512 KiB per movie, CRC32, dimensions, 1–128 entries, exact non-overlapping contiguous payloads, durations, key depth, codes and exact pixel counts. Validation counts phrase lengths without rendering. Rendering expands backwards within each phrase using the same checked code reader. Code prefixes refer only to earlier entries. CRC detects corruption and provides no authentication. Static and animated modes share validation. Settings and firmware fall back to Classic without overwriting NVS. On unmap the active presentation stops. The pack maps once during Gadget_Begin and remains unmapped after update until restart.
- **F04.** Zero interval already disables periodic animation in firmware.ino. Clock second changes and dirty flags can independently call render. Touch349Ui now suppresses an unchanged movie when the main canvas is already shown and no overlay or unfold requires transfer. Overlay drawing uses scratch_. Frame deadlines still set dirty. Reuse the canvas for consecutive deltas and rebuild from the nearest required key when skipping. No additional task or blocking wait. Validation and PSRAM access costs during background audio require physical measurement.
- **F05.** Operator-confirmed 8 MiB Wavy02 with earlier boot evidence in §45. FQBN PSRAM=opi selects BOARD_HAS_PSRAM and qio_opi. The selected SDK header defines CONFIG_SPIRAM_MODE_OCT and 80 MHz. The generic sdkconfig copy lists quad mode, so check the actual compile include path. No board changes. Keep the three 220160-byte PSRAM buffers and internal DMA buffers. One transient ps_malloc dictionary uses 4096 entries each of uint16 length, uint16 prefix and uint8 suffix (20480 bytes). Release after availability checks, failed validation, interruption, cancellation, restart or completion. No extra full framebuffer, firmware library or persistent heap allocation. Runtime margins remain open.

### Host evidence

Passed check_native.py with generated synthetic movies and separately with the local source files. All 77 production frames matched at RGB565 precision. Checked preview hashes, static and skipped targets, rollover, delayed draw, repeated starts, priority and touch cancellation, unchanged-frame decisions, changed still and timing metadata, allocation failure, unmapping, missing and truncated files, CRC, offsets, lengths, code and metadata corruption, preference compatibility and Round 6 regressions. Ordinary 76-item packaging matched the 932532-byte Round 6 pack at equal version. Passed check_lab.py, all eight check_regressions.py cases, check_locations.js, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. No supplied or generated art in Git. Local-only conditions in §§49–50 continue.

### Local firmware evidence

v2.0.3-83-g193208b. Exactly one Windows PowerShell build per configuration using the [acceptance checklist commands](ROUND11_ACCEPTANCE.md), protected first. No compiler warnings. Expected local-only artwork notices and development ordinary NVS warning. Deltas from dd2f542.

|Variant|Sketch|Application|OTA free|Static RAM|Compile / total seconds|
|---|---:|---:|---:|---:|---:|
|Protected|2234978 (+1096)|2235120 (+1088)|2483472|124768 (+32)|532.54 / 539.54|
|Development|2231618 (+1092)|2231760 (+1088)|2486832|124768 (+32)|525.33 / 532.24|

Both packs contain 78 entries. Movie files total 342587 bytes plus 65 bytes directory and alignment. The 342652-byte increase over Round 6 meets the preferred 384 KiB goal. Total 1275184 bytes (20.27%), free 5016272 bytes, recovered 2666754 bytes versus §50. SHA-256 dff7fa564a414b756b95e2532b0f8c2b71181681bfbf3f21984cbc39b034d6c5. All measured resources below soft limits.

Both passed check_artifacts.py including local payload regeneration, check_crash_privacy.py and check_storage_elf.py. Verified storage modes, identity, selected PSRAM flags, partition layout and digest, application placement, merged/full equality at 16777216 bytes, protected padding, project panic ownership and absence of SDK flash, UART and ELF dump writers. Verified 19 files per archive against each SHA256SUMS.

|Local directory under .git|SHA-256 of SHA256SUMS|
|---|---|
|round11-protected-193208b|45D1F859CFB98B15B8696863DB4556D8D344A8130B5CF21C5C97297823A1105A|
|round11-development-193208b|AFCC61C709714D210855B9E0D9C070D6CF7A5703EDBF43796816D51CCC305C74|

Development left in build/. Operator plan updated in place and left untracked. Pending corrective review, physical frame pacing, validation latency, overlays, audio continuity, memory recovery, prior acceptance gates and artwork clearance. No deployment, provisioning, push, release or subsequent round.

## 52. Lab Round 12 — Diagnostics and physical acceptance corrections

Started at 3f51722 on christmas-2026. Used the historical A3 handoff at 2048e8d (removed by 8764125). Updated the operator plan in place, keeping it untracked. Preserved three pre-existing review diff deletions and prior archives. Only Round 12 is in scope. See [Round 12 acceptance](ROUND12_ACCEPTANCE.md) and [updated Round 11 record](ROUND11_ACCEPTANCE.md).

### Physical evidence before Round 12

Wavy02 has the corrected Round 11 v2.0.3-83-g193208b application and assets. Operator reports independent SHA-256 readback for both writes, verified pre-flash backup outside Git and 8 MiB PSRAM confirmed by esptool. Crash Override and Cereal Killer looked excellent and ran extremely smoothly without observed lag. Primary movie playback passed. Repeated allocation and recovery checks were impractical without diagnostics.

Round 6 lower-edge entry and upper-edge return passed, including radio and MD-349 playback. Volume gestures remained usable with familiarization. The new GitHub destination was small. Some short BOOT presses had no apparent effect, longer presses sometimes showed an inconsistent, apparently Turkish brightness overlay in English, and KIDD retained the unwanted stage while dropping both intended stages. Retirement supersedes restoration.

### R12.1–7 — Diagnostics

- SettingsUi and DiagnosticsPanel add Settings → System → Diagnostics. The shared five-row list keeps BACK fixed above four scrolling rows. Select Storage to reveal System, RAM to reveal CPU or step by swipe. BACK restores the originating System row and viewport. Edge gestures and audio ownership are unchanged. Only panel draws sample, at most once per second per continuous selection using existing Settings refreshes. Hidden and dark screens invalidate the baseline. System values cache until re-entry.
- Confirmed qio_opi SDK runtime statistics, 32-bit ESP timer counters and linked ulTaskGetIdleRunTimeCounterForCore. CPU load is the scheduled non-idle fraction from unsigned idle-time deltas per core over elapsed microseconds. It has scheduler accounting granularity and cannot separate interrupt cost. First, invalid and excessively delayed intervals show N/A or YOK. No new task, spin probe, SDK change or artificial load. temperatureRead reports internal chip Celsius and uses the core's lazy sensor initialization (10–50 C expected range). Failed reads show unavailable. Uptime uses the 64-bit timer. System shows the raw ESP reset reason and chip revision codes, physical flash, running slot, configuration and Git version.
- Read byte-addressable INTERNAL and SPIRAM heaps separately. Used is total less free, including overhead. Minimum is the capability aggregate of regional low watermarks. Physical PSRAM is reported separately. Heap snapshots can vary with concurrent allocations. Startup counts all successful dictionary allocations and frees including selection probes, failures to allocate, and missing or invalid assets. Live is allocated less released. Counters stay in RAM for this boot. The panel supports before/after inspection only.
- Active application length comes from esp_image_get_metadata and the running partition, cached after success. Assets.cpp reads mapped header total and partition size. The ffat label hosts LittleFS. Read filesystem totals via esp_littlefs_info once on entry, then re-enter to refresh. Use the existing player snapshot for cached SD capacity and available MiB, with unavailable for missing, transitioning or stale unusable states. Removal is only visible after the owner notices. No diagnostic mounts, directory walks, media commands or storage writes. Values truncate to KiB or published whole MiB, so rounded totals may differ by one unit.
- Link map shows 88 B for Data and 16 B for decoder counters, included in static RAM. Navigation, timers, idle baselines, image cache and BOOT state are fixed-size. Stack temporaries include an 80-byte formatting buffer, metadata, heap info and player snapshot as applicable. No new framebuffer, task stack or application-owned heap allocation. SDK temperature driver lifetime, filesystem scratch space, actual stack peak, heap, DMA and PSRAM margins remain hardware measurements. Existing transient movie dictionary stays at 20480 B.

### R12.8–12 — Input and presentation

- GPIO0 is polled by Touch349Board::keyDown via checkButtons. The gadget returns no generic key press. GPIO0 at reset is ROM recovery. Previously the first sampled release ended a press, even on bounce, and sampled durations ≤30 ms vanished. BootButton accepts ≥20 ms sampled low with 30 ms stable release and explicit state across timer rollover. A still-down five-second hold retains the existing destructive Wi-Fi reset, suppressing the tap. Shorter holds are taps. A tap first acknowledges timer/alarm, otherwise steps brightness when lit or wakes when dark. Existing shutdown guards, PWR and Settings reset path remain. Poll gaps can still miss a complete press. Hardware cause and reliable human timing need verification. Manual locking stays deferred.
- Touch349Ui had a literal PARLAKLIK and Turkish percent order in an independent U8g2 overlay. Reuse themed VFD drawing on the existing scratch canvas and restore the original canvas. SettingsUi doubles the pitch of github.com/CallexSC/phosphor, retaining the full scheme and destination. Upstream links untouched.
- Startup removes KIDD-only graphics and timing. No dedicated asset files existed. Legacy low bits 2 map to Classic on read, preserving flags without forced NVS writes. Classic 0, System 1, None 3 and movies 16/17 keep their stored codes. Existing fallback, movie decoder, source artwork, MD-349 player and shared visuals remain. No replacement design.

### R12.13 — Verification

Passed native MSVC tests with synthetic and local movie fixtures, all 77 RGB565 frames, ten extra start/cancel cycles per movie, validation and allocation failure counts, all preference bytes, BOOT bounce/hold/rollover, five-panel navigation and restoration, screen-off sampling, CPU deltas, heap separation, unavailable/ejecting SD, filesystem caching, edge gestures and player lifecycle. The expanded host fixture initially reversed the heap API arguments. Corrected the stub against esp_heap_caps.h and reran both suites. Firmware used the correct signature throughout. Production rendering with simulated readings produced 40 category and eight brightness previews in .git/round12-previews. Inspected both languages, all themes, fixed BACK, clipping, labels, bars and About. Physical readability remains open.

Also passed check_lab.py, all eight check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. Ordinary pack separately verified at 76 entries and 932532 B without either local movie. No artwork or generated binaries committed.

### Build and archive evidence

One successful Windows PowerShell build per configuration, protected first, using the [Round 11 commands](ROUND11_ACCEPTANCE.md). Precommit version v2.0.3-84-g3f51722. Deltas from matching §51 variants. No compiler warnings. Expected development ordinary NVS and local artwork notices.

| Variant | Sketch B | Application B | OTA free B | Static RAM B | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2231398 (−3580) | 2231552 (−3568) | 2487040 | 124920 (+152) | 548.35 / 555.14 |
| Development | 2228066 (−3552) | 2228208 (−3552) | 2490384 | 124920 (+152) | 514.52 / 521.34 |

Both leave 202760 B compiler RAM remainder. 78 assets, 1275184 B (unchanged, 20.27%, 5016272 B free). SHA-256 1119750d3b4afc56d1a6c55c2e0c974e1ca9dfaaec2a0af024f8a9c5ec8a0e3c. Both passed check_artifacts.py with local regeneration, check_storage_elf.py and check_crash_privacy.py. Verified board, OPI and codec flags, application placement, partition digest, protected padding, storage mode, project panic integration, absence of SDK flash/UART/ELF writers and merged/full equality at 16777216 B. Rechecked all 19 files per local archive.

| Directory under .git | SHA-256 of SHA256SUMS |
|---|---|
| round12-protected-3f51722 | 47EA42ACEE027D97E7C855B0F603FFB0B30A9DCCC2579A7FF9BEA6DFAC88B0F3 |
| round12-development-3f51722 | 096A8F96019E46649D7A85D111E218F6A4CBD3BAF64EB0631D0AE867FD04D6F5 |

Development remains in build/. Wavy02 acceptance, protected hardware qualification, runtime margins and artwork clearance remain open. No flashing, OTA, provisioning, push, release, redistribution or subsequent round. Stop before Round 8.

## 53. Round 12 corrective checkpoint from e6de401

- Removed BOOT and generic key reset dispatch, including prompts and troubleshooting advice. Settings and network reset APIs remain. ROM GPIO0 is unaffected. The current assignment replaces historical handoff requirements.
- MediaCard retains two 64-bit counters and a pending flag across browser release, clearing them at unmount. LocalPlayer captures once on the existing radio worker after command dispatch. A FAT cluster count can block that worker. During radio ownership the reading remains unavailable until radio stops, avoiding a scan in the stream loop. Check latency with large and fragmented media on Wavy02. Index mutation still checks live space before writes and never replaces the displayed snapshot. Zero free with positive total is valid. Diagnostics uses published values, caches application and mapped asset usage at first view per boot, and checks LittleFS lazily for the single boot mount and following Settings or Agenda temporary writes (including failures). CPU and heap sampling unchanged.
- The brightness scratch image replaces the outgoing frame. ScopedCanvas saves the pointer and four clip bounds on stack and restores both. Style and underlying page pixels are untouched. No new task or framebuffer.
- Rehashed both §52 manifests and all 38 listed files. Both builds used v2.0.3-84-g3f51722. The retained build ELF SHA-256 32F5FCF22B808A3190356B0DE308518851C346A855800D54C91415C950AC32AD matches the development archive. All 133 retained build/sketch/src files match e6de401 after removing the initial Arduino line directive and normalizing CRLF and trailing whitespace. This includes all Round 12 firmware changes. Evidence supports the development source attribution. No independent protected source snapshot or complete build input attestation exists. Neither archive proves reproducible binary equivalence.
- Passed check_native.py including both storage modes, renderer clip restoration, mount, eject, full media, catalog safety, compatibility and all 77 local movie frames. Passed check_lab.py, nine check_regressions.py cases, both JS checks, compiler log and whitespace checks. Ordinary pack 76 entries, 932532 B. check_artifacts.py with local regeneration, crash privacy and storage ELF checks passed on retained Round 12 development only. Per assignment order this checkpoint is host verified. Firmware builds follow Round 13 verification. No hardware testing, release or distribution.

## 54. Round 13 ownership review at 54abe22 — recovery decision pending

Source review only. Touch349Board owns GPIO0, PWR, the shutdown guard, touch polling and backlight. Off currently permits touch wake. Touch349Ui can render non-gadget pages directly. Gate all render and touch paths including synthetic gestures, and preserve the existing scratch and canvas owners. Gadget_Tick handles alarm and timer wake, saver, startup cancellation, automatic pages and app lifecycle. An alert can change mode and start radio. Preserve the previous lock state separately and avoid page transitions that close MD-349. No controller sleep or motion wake is assumed.

R13.8 stop condition. There is no existing owner recovery credential. Agenda tokens are transient. The OTA token does not establish local ownership. Removing a PIN record alone would expose surviving private data and would conflict with current-PIN authorization for removal. Arduino 3.3.12 esp32-hal-misc.c can erase default NVS on NO_FREE_PAGES or NEW_VERSION_FOUND before setup. A missing default-NVS key alone cannot safely distinguish first use from loss. AgendaData.h uses separate LittleFS files. ProtectedStore.h requires the phos-enroll verifier from default NVS and the encrypted phos-net schema on secure_nvs. The network worker exclusively initializes that partition. A whole-flash erase destroys enrollment records while the eFuse remains. No validated re-enrollment utility is present.

Resolve recovery policy before implementation. One option is a separately enrolled per-device recovery secret with explicit authority to replace a forgotten PIN, confirmed offline during setup and stored only as a verifier. Another is destructive owner service with verified private-data erasure and protected enrollment restoration. Neither path is implemented or authorized for device operation. No Round 13 firmware, builds, previews or hardware acceptance yet.

## 55. Round 13 — Display and Access Control

The continuation from ecc3d9e supersedes the broad stop in §54. Local implementation 6d940e1 and contact correction 7102160 are on christmas-2026. [Wavy02 acceptance](ROUND13_ACCEPTANCE.md) remains pending. Round 8 remains outside scope.

## 56. Round 13 — Wavy02 Physical Acceptance (2026-12-21)

Tested development firmware v2.0.3-89-g7102160 on Wavy02.
Full flash backup verified before installation. Application and
assets flashed successfully. Existing settings retained.

### Results

- General regression checks: PASS.
- Manual locking and unlocking: PASS.
- Animated swipe-to-unlock: PASS.
- BOOT double-click unlocking: PASS.
- Interactive brightness adjustment: PASS.
- Lock screen settings and persistence: PASS.
- Screensaver and auto-lock integration: PASS.
- Background radio and MD-349 playback: PASS.
- Timer and alert handling: PARTIAL PASS.
- All four visual themes: PASS.
- English localization: PASS.
- Turkish localization: NOT TESTED.

### Observations

- Lock screen and brightness controls received particularly
  positive usability feedback.
- Settings exit gesture works more reliably with gentle swipes
  and when initiated on the left side of the display.
- Factory screen protector remains installed.
- Physical BOOT button on Wavy02 is occasionally unreliable.
- Exact inactivity timing was not independently measured.

### Outstanding defect — Alarm reliability

An initial alarm successfully woke the locked display and touch
acknowledgement returned it to sleep.

Subsequent scheduled alarms failed to trigger, including after
disabling and re-enabling the alarm. Root cause remains unknown.
The relationship to Round 13 display locking is not established.

Investigate alarm scheduling, rearming, acknowledgement and
interaction with locked/dark display states.

### Acceptance

Round 13 display access functionality accepted on Wavy02.
Alarm reliability remains an outstanding functional defect.
Extended endurance testing and Turkish localization remain pending.
PIN authentication and protected NVS enrollment remain deferred.

### Controls and ownership

- BootButton.h and Touch349Board implement a 20 ms minimum sampled press, 30 ms stable release, inclusive 300 ms second-press window and 3 s hold. Changes of display and priority context invalidate pending clicks. A stable BOOT press acknowledges an alert early and suppresses its release and following click. Physical polling gaps remain measurable. Short BOOT locks and darkens, wakes to the lock or dismisses brightness. Double-click from dark or visible lock requests unlock when enabled. Other doubles do nothing. Normal and saver holds open brightness. Startup holds are ignored while the presentation owns input. PWR retains its visibility and shutdown roles. No GPIO0 Wi-Fi reset.
- DisplayAccess.h holds the loop-owned state. A completed left-handle swipe and permitted BOOT double-click dispatch the same Unlock action. Touch must travel at least 415 px and release. A cancelled track returns over 180 ms. AccessPanel.h uses existing theme geometry and fonts. The lock requests frames every 80 ms with chevron phases every 240 ms. Measured frame rate, wake time and power are unknown. No extra framebuffer, task, network request, continuous off-screen animation, motion wake, controller sleep command or MCU sleep.
- Gadget and Touch349Ui route lock rendering ahead of pages. Display off gates rendering, with the original backlight transitions. The clock, alarms, timer, network and audio workers continue. A locked alert preserves the underlying page and returns to dark when appropriate. Existing alarm radio takeover remains. Private Agenda still closes on display-off. Screenshots are rejected while locked. Remote synthetic touch and app commands are blocked during access panels. Other LAN services retain their existing policy. This is a local swipe guard only. Restart returns to normal startup.
- Settings → Personal → Lock Screen stores one versioned 32-bit ui/lockUI preference on changes. Defaults are Swipe, BOOT unlock enabled, auto-lock disabled and five minutes. Delays are 30 s, 1, 2, 5, 10, 15 or 30 minutes. Activity tracks physical contact and buttons independently of saver start or background events. The brightness bar previews the percentage during drag and applies a changed value once on release through the existing 5–100% brightness and dimming path. DONE, BOOT tap or eight idle seconds close the panel. Timeout does not reset auto-lock.
- R13.7–8 remain deferred in full, including PIN activation, setup, keypad, throttling, recovery and PIN-specific previews and tests. The findings in §54 remain unresolved. No PIN records, bypass, recovery code, enrollment or provisioning added. Protected profile storage retains its separate qualification requirements.

### Review and host verification

- Review caught automatic brightness dismissal extending inactivity. Corrected before the first builds. A second review found an outstanding app touch when locking or opening brightness during a held game input. At 7102160 isolateContact balances the app edge once and suppresses the rest of the contact. Native coverage exercises both interruptions. Both variants were rebuilt because production input handling changed.
- Native MSVC check_native.py passed with both storage modes, simulated board input, BOOT bounce, rollover, timing, interruption and release, locked contact isolation, slide completion and rejection, button enable/disable, preferences and failed writes, saver coexistence, auto-lock, alert return, brightness persistence, existing player/catalog faults, storage snapshots, startup compatibility, renderer restoration and all 77 RGB565 movie frames. Host fixtures use simulated peripherals and preferences. Physical restart persistence, GPIO timing, audio continuity, radio power, PSRAM fragmentation, NVS occupancy and touch accuracy require Wavy02.
- Passed check_lab.py, all 10 check_regressions.py cases, check_locations.js, check_agenda.js, check_compiler_log.ps1 and Git whitespace checks. Ordinary test packaging produced 76 entries and 932532 B. Production-renderer fixtures generated 64 access PNGs under .git/round13-previews with simulated readings. Files use an optional tr- prefix and theme indices 0 VFD, 1 C64, 2 Amiga, 3 Atari. Lock views 0–2 show idle phases, 3 repeats the first phase, 4 and 5 show partial and full travel. Reviewed examples across all themes and both languages. PIN views unavailable.

### Build provenance and measurements

Windows PowerShell build.ps1 -SkipLibraryInstall -LocalStartupGifs with the hash-pinned local adaptation directory, adding -ProtectedKey 0 for protected. Arduino CLI 1.6.0, ESP32 core 3.3.12, Python 3.14.6, esptool 5.7.0, U8g2 2.36.18, WiFiManager 2.0.17 and SensorLib 0.3.1. No dependency or partition changes.

The superseded 6d940e1 builds v2.0.3-88-g6d940e1 remain in .git/round13-{protected,development}-6d940e1. Protected sketch/app/OTA remaining/static RAM were 2235430/2235584/2483008/124992 B and compile/total 524.84/531.63 s. Development 2232086/2232240/2486352/124992 B and 516.80/523.57 s. Use the corrected source below for review.

Final source 7102160fe455c50d5b8eccaf74e1c0d2527c0cf7, version v2.0.3-89-g7102160. All builds started with three unrelated review-diff deletions and the untracked implementation plan. Build inputs clean. Independently compared a Git archive of 281 tracked inputs (firmware, libraries, assets, tools and build.ps1) to the working files and 136 firmware/src files to Arduino's copies plus the reconstructed .ino. Allowed line endings, terminal newlines, Arduino line directives, generated declarations and Arduino.h insertion. Validated version in binaries, board, OPI, codec flags and storage mode. This establishes source correspondence for these inputs without claiming bit-reproducible compilation.

| Variant | Sketch B | Application B | OTA free B | Static RAM B | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2235510 (+4112) | 2235664 (+4112) | 2482928 (−4112) | 124992 (+72) | 515.33 / 522.09 |
| Development | 2232166 (+4100) | 2232320 (+4112) | 2486272 (−4112) | 124992 (+72) | 512.72 / 519.64 |

Deltas from §52 include Round 12 corrections. The roughly 4 KiB increase covers input handling, settings and procedural rendering. Compiler RAM remainder 202688 B. Link map shows 32 B for displayAccess::ui. Other state is fixed size, with small stack formatting buffers and the existing scratch canvas. No additional application heap allocation for lock rendering. Both below review thresholds. 78 assets, 1275184 B unchanged (20.27%, 5016272 B free). Payload after the 28-byte header matches Round 12. No compiler warnings. Expected local artwork notice and ordinary NVS warning for development.

check_artifacts.py with local regeneration, check_crash_privacy.py and check_storage_elf.py passed per variant. Verified bootloader, application offset, partition layout and digest, protected padding, panic integration, absence of SDK dump writers and exact merged/full equality at 16777216 B. Archived 19 outputs plus source.zip, source.sha256 and provenance.txt per build. Rehashed all 88 entries in four local archives independently with PowerShell. Both final source ZIPs have the same digest. Development remains in build/.

| SHA-256 | Value |
|---|---|
| Protected firmware.ino.bin | `dc9bf3f1252737d735408802cfc65b3a627e5b5f53407123205a3a05ba5e6ad9` |
| Protected phosphor-full.bin | `b780bf3ed4ed4f40b986ef41e42be261482f6de3c9ac8fa7fe7e022563f700e9` |
| Development firmware.ino.bin | `34e392310ca7ce31379cc5e08632d8451ab15fd7f94aaea7cfd86593082f3a7c` |
| Development phosphor-full.bin | `521edcbb466f32fef6bf45752b604d3679da10e5799d12e8e768933a345418d7` |
| Both assets.bin | `89684df785c37665940b85048f49cbaca9e8efcdff5392ec2205eff5c3fd087b` |
| Both source.zip | `8c29b2d2a9ef5159bbf7bd71f245c7fd372515c99e1e373ce6ed24602d6cd8de` |
| .git/round13-protected-7102160/SHA256SUMS | `68cf10336d41b2171fdd86b883dead05b27fe7929b3940563c15bccb52ee9931` |
| .git/round13-development-7102160/SHA256SUMS | `c5f0e1793908c2a7cb0e31adf838bfb6c61c46686ae160537dbf8f25a4410b4c` |

Pending independent source review, Wavy02 acceptance, runtime measurements, protected hardware qualification and artwork clearance. No flash, OTA, enrollment, Secure Boot changes, push, release or distribution.

## 57. Round 13 corrective checkpoint — repeated alarms (2026-12-21)

### Evidence and correction

Wavy02 report from 20 December, recorded in §56. Initial clean christmas-2026 HEAD cf0b3fb, firmware unchanged since 7102160. In firmware/src/boards/touch349/gadget/Gadget.cpp, Gadget_Tick set fired_day before startAlarm at 23:35. Touch reached Touch349Board::accessTouch → accessAction(Acknowledge) → Gadget_ButtonPressed → stopAlarm. This cleared ringing and released alarm-owned audio. The guard still equalled today's date. Neither tapClock, the hold toggle nor Gadget_Command updated that guard, so 23:40, 23:45 and 23:55 all failed before wake or sound. The same guard exists at 54abe22 before Round 13. The original host run stopped at the first missed time with `Missed 23:40`.

Firmware source 1d4a10d750d19cdc052c9fce0df99636f018ddf5, v2.0.3-92-g1d4a10d. Gadget_Tick now compares the last local calendar minute only after matching an enabled schedule against usable time. The existing date code has 400 slots per year and 32 per month. Multiplying by 1440 and adding the minute of day fits uint32_t over the supported RTC years. A different scheduled minute can ring immediately when due. Dismissal, editing away and back, toggling in the same minute or repeating that local time after a clock adjustment cannot replay the last occurrence. This tracks one occurrence, with no history of earlier schedules after another fires. No catch-up for skipped minutes or second simultaneous alarm. Manual ring commands do not mark scheduled occurrences.

Gadget_Begin restores gadget/al_last alongside al_on, al_h and al_m. Previously only the schedule survived restart. One new uint32 preference write per scheduled start supports same-minute reboot suppression, including restart during ringing. Active ringing remains transient. Missing key defaults to zero. A failed write or interrupted commit leaves cross-restart suppression uncertain, while RAM still prevents repeats during that boot. No retry loop or new settings writes on acknowledgement. One 32-bit value replaces the old int, with scalar stack temporaries, no new task, buffer or application heap allocation. NVS occupancy, write latency and runtime memory remain unmeasured.

### Lifecycle review

- firmware.ino calls board().tick before render throttling. Touch349Board::tick calls Gadget_Tick before lock, touch and inactivity returns. Radio_Shutdown suppresses alerts during actual shutdown. Clock_Usable gates local time independently of connectivity. DisplayTime.h formats the same 0–23 hour used by taps and HH:MM commands.
- startAlarm wakes the display. Startup yields, saverTick inhibits the saver, Touch349Ui prioritizes alerts, and presentation selects the clock over locked or saver content. Ordinary unlocked alarms select Clock. Locked alerts preserve the page. Touch and BOOT acknowledge through accessAction, PWR tap calls Gadget_ButtonPressed directly. A completed timer takes the first button acknowledgement if both are pending. A prior dark lock darkens again once all alerts clear. A dark unlocked screen stays awake. PWR hold retains shutdown.
- Existing Radio.cpp policy retained. Radio_On reports station intent. Existing radio continues with alarm tones after the 12 s grace period. Otherwise startAlarm requests the station with a 60 s ramp. This includes MD-349 playback, which yields through player::yieldToRadio. No automatic SD resume added. Without a playing alarm station, tone requests repeat at intervals over 2 s after grace. Dismissal or 30 min timeout stops alarm-owned radio and restores saved volume. Actual audibility, decoder handoff and timing require hardware.

### Verification

tools/check_native.py passed on MSVC. tools/saver_fixture.py extracts production scheduling, preference fields, edits, alert handling, BOOT/PWR polling and display control for tools/saver_contracts.cpp. Simulated inputs cover A01–A05 and A09/A12 (all four times, toggle, touch and repeated seconds), A06–A08/A10–A11/A19 (locks, saver, buttons, shutdown dispatch and restoration), A13–A15 (recurrence, midnight and display format), A16–A18 (radio and local playback requests, no stream with valid time), A20 (preference reload and rearming). Also checked invalid time and failed persistence. Follow-up host-only assertions cover the exact locked-dark start, unlocked darkness and successful station. Audio, power, GPIO, time and preference backends are simulated. No claim of physical verification.

Passed check_regressions.py (10), check_lab.py, check_agenda.js, check_locations.js, check_compiler_log.ps1 and git diff --check. Native coverage also includes media ownership, timekeeping, startup, settings, rendering, storage, shutdown and tone mixing.

### Local build evidence

Windows PowerShell 5.1, build.ps1 -SkipLibraryInstall -LocalStartupGifs with the same pinned private inputs as 7102160. Protected first with -ProtectedKey 0, development second. One successful build each. Firmware and packaging inputs unchanged from 1d4a10d. Deltas in bytes against 7102160.

| Variant | Sketch B | Application B | OTA free B | Static RAM B | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2235562 (+52) | 2235712 (+48) | 2482880 (−48) | 124992 (0) | 531.01 / 538.26 |
| Development | 2232234 (+68) | 2232384 (+64) | 2486208 (−64) | 124992 (0) | 518.55 / 525.23 |

Compiler RAM remainder 202688 B. Assets unchanged at 78 items, 1275184 B with 5016272 B free. Both payloads after the revision header match 7102160. No partition changes or compiler warnings. Expected private artwork notice and development ordinary NVS warning. Both passed check_artifacts.py with local regeneration, check_crash_privacy.py and check_storage_elf.py. Verified embedded revision, merged/full equality at 16777216 B and storage mode before reusing build/. Only the development output remains there. No new firmware archives.

| SHA-256 | Value |
|---|---|
| Protected firmware.ino.bin | `4724728dbc33d6ecd173d4fe9f21a53d99685ca2eec1ddfaa65a07924f980f83` |
| Protected phosphor-full.bin | `4523bdea090a950957cb8849f03839ce4de0c6c3f1c8e337e03d6760fd5ab31d` |
| Development firmware.ino.bin | `8b0d5773c22e7f7a0738dd0d66cb69093cd1babc68392ce6967bca47a87b82a5` |
| Development phosphor-full.bin | `ca3352a9987a688a1f12533259e3821eb49b64b41ef32797645af11e75a3acdc` |
| Both assets.bin | `3c168b78a6200927fbfd5f40b11de2715cf39b23a6e970bbcad8df28412d6dd9` |

Pending independent diff review, [Wavy02 retest](ROUND13_ACCEPTANCE.md), physical sound, lock and restart checks, endurance and runtime measurements. Golden master remains blocked. Local artwork redistribution remains uncleared. No push, deployment, enrollment or provisioning. Stop before Round 8 pending separate direction.

## 58. Lab Round 8 — MD-349 usability (2026-12-21)

Started clean at a1e223c on christmas-2026. Operator confirmed independent review of the Round 13 alarm correction and authorized Round 8 without flashing. The current handoff supersedes the old stop and reading requirement. Physical alarm acceptance remains pending.

### R8.1–8 source and verification

- The radio task owns the decoder and FAT operations. Previously Md349.cpp offered a single deck cursor plus a catalog menu. LocalPlayer.cpp halted the engine before moving the same catalog used by EOF, repeat and shuffle. Leaving the app already preserved playback. Radio takeover, alarm policy, Settings shortcuts, saver, access and storage owners remain unchanged.
- e440edd separates the three-row library from the transport. MediaCard and LocalPlayer headers and implementations retain the browser page and window for the mounted session across Player, app exit and EOF. Parent ranks the child again to restore its window, including beyond the first page. Root rereads at the top. No history writes. Explicit deck folder changes, index maintenance, shutdown, faults and remount invalidate browser state. No reboot restoration.
- Only a fresh track selection transfers the idle page to the deck, subject to radio intent. Exact paths distinguish repeated leaves. Stale rows are rejected by revision, missing tracks show a warning and missing directories fall back to root. Manual playing transport skips folders within the existing page wrap. Automatic sequencing, repeat and shuffle retain the active source. Index writes require stopped playback. Card failures during browsing return to the worker for decoder stop before unmount. There is still no card-detect pin. Detection depends on probes or I/O errors, so use safe eject before swapping.
- One extra catalog allocated lazily in PSRAM, 22,324 B requested by openBrowser in the development ELF (0x5700 + 52), capped at 32 KiB including 64 records. Reused across navigation, freed with browser invalidation. Only idle metadata and entries copy, excluding FAT handle storage. Allocation failure leaves the player usable and prompts library re-entry. No additional task, font, asset, dependency or persistent store. A fixed three-row snapshot with folder and names costs 1,020 B in that ELF plus temporary copies on existing stacks. Streaming browser steps check elapsed time after each entry and yield after four entries or 1 ms. Individual FAT calls can take longer. No render-time enumeration. Runtime peaks, fragmentation, stack margins and audio timing remain unmeasured.
- tools/check_native.py and tools/media_contracts.cpp exercise production media, player, MD-349 gestures and VFD drawing with simulated FAT, decoder, radio, clock and level data. MD01–15 and MD20 cover folder and player transitions, page restoration, duplicate names, stale taps, long and empty entries, replacement, read faults, volume, repeat and shuffle. Existing pagination, 10,000-track index, corruption and write-failure tests passed. MD16–19 combine actual app exit/re-entry with the separate saver fixture for page, shortcut, lock, display and alarm routing. Alarm A01–A20 passed. Continuous audio still needs a device test.
- Six 640 × 172 PNGs from the actual renderer are local in `.git/round8-previews/md349-*.png`. Set PHOSPHOR_PREVIEWS to an output directory before running python -B tools/check_native.py to regenerate. The run with PHOSPHOR_TEST_GIFS also matched all 77 private startup frames at RGB565 precision. Passed check_lab.py, all 10 check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and whitespace checks.

### Firmware v2.0.3-94-ge440edd

Windows PowerShell 5.1 build.ps1 -SkipLibraryInstall -LocalStartupGifs with the pinned private inputs, protected first with -ProtectedKey 0, development second. One successful build each. Same tools as §57. Deltas from each corresponding §57 configuration in bytes.

| Mode | Sketch | Application | OTA remaining | Static RAM | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2242194 (+6632) | 2242336 (+6624) | 2476256 (−6624) | 126072 (+1080) | 519.85 / 526.79 |
| Development | 2238850 (+6616) | 2238992 (+6608) | 2479600 (−6608) | 126072 (+1080) | 515.41 / 522.37 |

Application growth covers independent navigation, rendering and localization. The fixed listing accounts for 1020 of 1080 additional static bytes. Compiler RAM remainder 201608 B. Assets unchanged at 78 items and 1275184 B with 5016272 B free. Both payloads after the revision header match the starting development pack. No compiler warnings. Expected private artwork and ordinary development NVS warnings only. Both passed check_artifacts.py with local regeneration, crash privacy, check_storage_elf.py, mode and embedded revision checks and 16777216 B merged/full equality. Development output remains in build/. No additional firmware archives.

| SHA-256 | Value |
|---|---|
| Protected firmware.ino.bin | `76421168de3807510afd62e6f89150ebae4a5bc97d7217cd8007bc0f688764b0` |
| Protected phosphor-full.bin | `76fb1e55ff31a0e44a791259484fe16887dd23671c76c5b346eab9782d936416` |
| Both assets.bin | `394263be9d7c6b51dcc45e21b8c141cd6b828bf57b92bfc2eb4b6b9902d237f1` |
| Development firmware.ino.bin | `55997f40c196850b173802d58a72200b1f42ec3dea3376a5344970adc93a65f4` |
| Development phosphor-full.bin | `8851fd115b27aba150d0ab7c653299b81c5a31746bb0137a5d31cfe0368d87a9` |

[Consolidated acceptance](ROUND8_ACCEPTANCE.md) remains pending along with earlier open hardware, alarm, security and release gates. Local artwork redistribution remains uncleared. No flashing, provisioning, release or push. Stop here. Round 9A needs separate operator authorization.

## 59. Round 8 corrective checkpoint (2026-12-21)

Clean start at 1744105 on christmas-2026. Local source 7075616, firmware v2.0.3-96-g7075616.

- R8-F01. LocalPlayer publishes a new empty failed listing on open failure, including when a deck scan overtakes the request. Md349 offers localized Retry and Player. Only explicit opens retry. Success replaces the listing and media generation changes clear failed state. No remount, decoder stop or queue transfer. MediaCard and Diagnostics.h report requested allocation bytes (zero for a rejected initialization) through bounded numeric events. No paths. Local production previews in .git/round8-previews/md349-failure-en.png and md349-failure-tr.png were inspected at 640 × 172.
- R8-F02. Static library, scan, options and marquee holds use 150 ms even during playback. Visible moving text and playing deck meters use 66 ms. Retained elapsed-time scrolling at 25 px/s after 1.4 s with a 1.8 s end hold. Opening Library resets the clock. Each arrow tap changes one three-row window or crosses a page edge. No acceleration or inertia. Gaps and stale revisions cannot select rows. Parent restores the child window. No battery measurements.
- R8-F03. At a1e223c paused skips halted and selected any adjacent entry. Round 8 only fixed playing skips. This left an inconsistent folder target while paused. Both directions now skip directories on the original page. Paused skips still close the old decoder, losing its offset, and cue silently (Ready) across repeated skips. Play starts from the beginning. Stop restores folder picking. Single-track wrap stays on that track.
- Host checks passed. check_native.py including tools/media_contracts.cpp exercises MD01–20 with the separate saver fixture as in §58 and alarm A01–A20. New cases cover failed allocations, retry counts, recovery without stops, queued open during a multi-step scan, cadence, marquee timing, stale taps, boundaries and mixed-page transport after unrelated browsing. The initial four-entry fixture completed too quickly to exercise the scan race. The final 69-folder fixture confirmed the overlap. All 77 private frames matched on the artwork run. check_lab.py, 10 check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and whitespace checks passed.

One Windows PowerShell 5.1 build per configuration with build.ps1 -SkipLibraryInstall -LocalStartupGifs and the pinned inputs, adding -ProtectedKey 0 for protected first. Same toolchain as §58. Deltas from corresponding §58 builds in bytes.

| Mode | Sketch | Application | OTA remaining | Static RAM | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2242958 (+764) | 2243104 (+768) | 2475488 (−768) | 126080 (+8) | 531.04 / 539.14 |
| Development | 2239606 (+756) | 2239760 (+768) | 2478832 (−768) | 126080 (+8) | 548.55 / 556.09 |

Growth covers recovery UI, localization, diagnostics and transport/render logic. Compiler RAM remainder 201600 B. Unchanged catalog request 22324 B on demand in PSRAM by source comparison. No extra dynamic allocation, persistent writes, fonts or dependencies. Assets unchanged at 78 items, 1275184 B with 5016272 B free. Both passed check_artifacts.py with local regeneration, crash privacy, check_storage_elf.py, embedded revision and merged/full equality at 16777216 B. No compiler warnings. Expected private artwork and development NVS warnings only. Development outputs remain in build/. No archives.

| SHA-256 | Value |
|---|---|
| Protected firmware.ino.bin | 860b163a035bcfad0b877a56a3ad1b41094cc1f90a31bfba9723585cdb49b0e6 |
| Protected phosphor-full.bin | 680be104a66784c34822522dd9ae40c82351c685832550c94ba1956c514dbf4d |
| Both assets.bin | 9710bd52683609ae0a6a046445f73869f4a0d8e8248d61a9101e7acbf54d397c |
| Development firmware.ino.bin | dc67ac5df7ec225df4685fa9f0594495c3bf965a1595170054d49203870f20c9 |
| Development phosphor-full.bin | 5c8b82c9880fab5f8b614a58bb1ffbd6cecc53c3da8e4826b1b98990c00dbd08 |

[Consolidated physical acceptance](ROUND8_ACCEPTANCE.md) remains pending including touch comfort, audio continuity and runtime memory. Security and artwork restrictions remain open. No deployment, provisioning, publication or push. Stop before Round 9A pending authorization.

## 60. Round 9A and R8-F04 (2026-12-21)

Clean christmas-2026 start at 33f3579, documentation only since accepted Round 8 source 7075616. The operator authorized this combined checkpoint. Local source 523f3d6 embeds v2.0.3-98-g523f3d6.

- R8-F04. LocalPlayer delegates every new open to MediaCard, retaining the existing readiness and allocation gates. A scan reports BrowserBusy. Other failures report BrowserFailed with zero for rejection or sizeof(Catalog) for failed allocation. Diagnostics.h appends LibraryOpen for the failure memory sample without renumbering existing IDs. Same bounded queue, throttling, explicit retry, listing replacement and playback ownership. No render logging.
- R9.1. Agenda.cpp formerly shrank headings and long titles to 7 pixels. The selected time and inverse title now use 21-pixel VFD glyphs with 14-pixel supporting text. Two visible entries replace three dense lines. The second is a preview and may clip. Dates, counter and conflict warnings stay fixed. English and Turkish device labels include recovery and session states. The existing printable ASCII title format remains unchanged.
- R9.2. Only a selected title wider than 592 pixels scrolls. Hold each end for 2 s and move at 25 px/s by unsigned elapsed time. Cache the next delay at draw time because the scheduler polls relative to the last frame. Request 80 ms while moving, shortening at boundaries. Static display keeps the 1 s clock check and the listener keeps 250 ms.
- R9.3. Open at the first visible item. Move one step by button or vertical swipe, or tap the next preview. Ignore expired selection input until redraw. Local-time conflicts retain every row and replace the preview with a warning. No changes to storage, civil-time conversion, browser protocol or appointment management.
- Host checks passed with check_native.py, media_contracts.cpp and agenda_view.cpp. Actual production rendering with simulated peripherals covered empty, past, several records, both clock formats, expiry, bounds, selection reset, holds and millis rollover. Eight synthetic 640 × 172 PNGs inspected in .git/round9a-previews/agenda-*.png. Set PHOSPHOR_PREVIEWS before running the native suite to regenerate. The simulator uses UTC for the view and separate existing civil-time tests. Media checks counted scan rejection and allocation failure diagnostics including repeated paints. MD-349, saver, A01–A20 alarm lifecycle and all 77 private RGB565 frames passed. check_lab.py, 10 check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and whitespace checks passed.
- Source inventory adds three 32-bit viewer fields and one diagnostic rate slot (32-bit timestamp and bool before padding). No new dynamic allocation, task, persistent write, title copy, font or asset. Same Session and on-demand 22324 B browser catalog. Runtime memory and physical behavior remain unmeasured.

One Windows PowerShell 5.1 build per configuration using build.ps1 -SkipLibraryInstall -LocalStartupGifs with the pinned local inputs, protected first with -ProtectedKey 0. No retries. Same tool versions as §59. Deltas from 7075616 by configuration in bytes.

| Mode | Sketch | Application | OTA remaining | Static RAM | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2244006 (+1048) | 2244160 (+1056) | 2474432 (−1056) | 126096 (+16) | 552.97 / 559.71 |
| Development | 2240654 (+1048) | 2240800 (+1040) | 2477792 (−1040) | 126096 (+16) | 524.71 / 531.49 |

Compiler RAM remainder 201584 B. Assets unchanged at 78 items and 1275184 B with 5016272 B free. Both passed check_artifacts.py with local regeneration, crash privacy, check_storage_elf.py, mode and embedded revision checks and merged/full equality at 16777216 B. No compiler warnings. Expected private artwork and ordinary development NVS notices only. Development outputs remain in build/. No archives created.

| SHA-256 | Value |
|---|---|
| Protected firmware.ino.bin | e724ed94b09d998a183b6540c1c981c47a9f5ae3a08d379028da2becb705eca2 |
| Protected phosphor-full.bin | d9bb9870405e461dd96ffa3bd63a8ddf58fecc21833e68f07b02f6933bddf779 |
| Both assets.bin | 0a1e985abd0e655f7025110416c617a564422d63257f974939b16838ec270833 |
| Development firmware.ino.bin | dc88f61fcf02a555cce3251b09bc82f0e68213abb6bdd7d29ea5bff529adb461 |
| Development phosphor-full.bin | 0b7eae8bbb6600410f7a5bedb5ac530ddafda590f449235e6c98bbf674ed97b3 |

Stop at Round 9A pending independent review and further authorization. [Agenda](ROUND9A_ACCEPTANCE.md), [MD-349](ROUND8_ACCEPTANCE.md) and earlier hardware gates remain pending. Preserve local-only artwork, deferred PIN recovery, protected enrollment and release restrictions. No deployment, provisioning, publication or push.

## 61. Round 9A review corrections and Round 9B pause

Start 8042a54 on christmas-2026. Local source 9a2eac5 is host-tested only. Usage could not be measured. Stopped before the editor under the operator reserve rule given shared UI, storage and regression work and about 18 minutes for the previous two builds.

- F01. MediaCard.cpp now requests LibraryOpen only when catalog allocation fails. LocalPlayer.cpp retains recoverable UI without sampling. Diagnostics.h appends BrowserUnavailable for storage or ownership failures, retaining BrowserBusy for contention and BrowserFailed for allocation bytes. No private payloads or queue changes.
- F02. Agenda.cpp checks Book generation as well as selection at draw and input. Every published edit, insertion, reorder or deletion increments generation. A rapid LAN session can miss the editor draw that used to invalidate the index. Any committed mutation now restarts the hold, even an unrelated edit. Ordinary redraws preserve motion. Expiry clamps to the first visible row or clears display identity when empty. Re-entry and visible editor frames invalidate selection.
- F03. No timing changes. Physical cadence and audio checks pending.
- F04. No conflict found. Agenda is excluded from Settings edge capture and automatic saver activation. Lock, brightness, saver, startup, prompt, alarm and timer handling precede app dispatch. Horizontal page gestures fall through to page navigation. Agenda consumes vertical gestures and preview taps. BOOT and contact isolation unchanged. The saver fixture uses production dispatch through Apps_Gesture with a counting callback. The separate view fixture exercises actual selection and stale input.
- Passed check_native.py including agenda_view.cpp, media_contracts.cpp, saver_fixture.py and saver_contracts.cpp, rollover, simulated row replacement, storage, civil time, playback, allocation, locked storage, A01–A20 and all 77 RGB565 frames with PHOSPHOR_TEST_GIFS. Passed check_lab.py, ten check_regressions.py tests, check_locations.js, check_agenda.js, check_compiler_log.ps1 and diff checks.
- Added one uint32_t and one diagnostic rate slot. No new allocations, tasks, assets or storage changes. Hardware baseline: The Waveshare ESP32-S3 Touch LCD 3.49 has 8 MiB PSRAM. The existing OPI PSRAM configuration is intentional and correct. Existing Session and catalog allocations depend on PSRAM. No configuration change or PSRAM-free validation.
- Zero firmware builds or archives. Last dual-verified firmware remains 523f3d6, v2.0.3-98-g523f3d6 (§60). No measured firmware deltas. Host pack 1275184 B unchanged. Artifact, revision, crash privacy and storage ELF checks await the consolidated builds.

Resume after authorization at [Round 9B](ROUND9B_ACCEPTANCE.md). R9.4–R9.9 unstarted. Share title and date/time entry for create and edit, inspect WifiUi.cpp keyboard and reuse AgendaData.h Store::change, valid and instant. Preserve recovery consent, prevent simultaneous LAN writes and handle full or past-only books. Follow with confirmed deletion and offline persistence verification. Repeat §60 checks and both builds once together. All physical gates remain open. No deployment, provisioning or push.

## 62. Round 9B offline editor

R9.4/5/7/8 host checkpoint. Agenda.cpp adds Manage for all rows, including past dates. New and Edit use 24-hour local steppers and the existing Wi-Fi keyboard grid and canvas via TouchKeys.h and WifiUi. Draft and title input live in the PSRAM session and are wiped on close. No new allocation, format, credential or LAN protocol change. Horizontal exit discards unsaved work. Native production renderer and file-backed tests passed for create, edit, cancellation, invalid title, leap day, failed publication, retry and reopen. Keyboard painting is stubbed on host. Firmware and physical checks pending.

## 63. Round 9B deletion and offline persistence

R9.6/9 host checkpoint following bca5a95. Confirm against the saved record, reject stale generations, retain drafts on failure and require redraw between screens. Native tests passed for title bounds, sorting, confirmation, cancellation, stale input, repeated taps, failed rename and offline reopen after deletion. Geometry regression now checks both keyboard callers and the shared index. Firmware and physical checks pending.

## 64. Combined Round 9B firmware verification

From 046909d including 9a2eac5. Source 5833ce3, v2.0.3-103-g5833ce3. Native tests including A01–A20, MD-349 failures, dispatcher, Agenda and all 77 RGB565 frames passed. Lab, ten regressions, location and browser JS, compiler log and whitespace checks passed. Windows PowerShell build.ps1 -SkipLibraryInstall -LocalStartupGifs with pinned local inputs, protected first with -ProtectedKey 0. Two builds, no retries. Same OPI PSRAM configuration and partitions. Expected local artwork and ordinary development NVS notices. Deltas from §60 in bytes.

| Mode | Sketch | Application | OTA remaining | Compile / total s |
|---|---:|---:|---:|---:|
| Protected | 2260554 (+16548) | 2260704 (+16544) | 2457888 | 524.14 / 530.97 |
| Development | 2257202 (+16548) | 2257344 (+16544) | 2461248 | 516.27 / 522.97 |

Both static RAM 126096 (unchanged), compiler remainder 201584. Assets 78 items, 1275184 (unchanged). Editor estimated 120 B per active Session in PSRAM. Runtime margins unmeasured. Both passed check_artifacts.py with local regeneration, crash privacy, check_storage_elf.py, embedded revision, mode and merged/full equality at 16777216 B. Development output remains in build/. No archive.

SHA-256 for application, full image and shared assets

- Protected 6436cdbde7c626e29a83ed33d49ac9860310010eb538f9b8d0a164e4792902f5 / ac0462649bd232e1ba4cb9a222e130520f6fec983edcf85fd4bd345d29acf350
- Development b9f3d4403757cdcedb4dc5a901fbd1fb5b862a9d6872b1f527365ec9faab0baa / a682edf8f28282d6ea7e53ce414b6d0c69e27bcee614cee24a3810b83cae0ea8
- Assets 38d6ff751b46a361b77c2b6ac89542c43b32e716e4841aae3604c3b1dfa9e4b6

Stop for review. [Physical acceptance](ROUND9B_ACCEPTANCE.md) remains open including real keyboard rendering, reboot, alarm interruption and audio under load. No deployment, enrollment, publication or push.

## 65. Round 9B corrective work in progress

Wavy02 on 5833ce3 confirmed improved library navigation and Agenda presentation but twice left Agenda during left-side entry. Hardware documentation at e3e5d76 retained. Apps_Gesture returned ring swipes to Gadget before checking the swipe lock. Earlier dispatcher tests expected that fallback for all Agenda states and editor tests called the local handler directly. Apps now checks the lock first. Agenda claims it for Form, Keys and Confirm including failed writes. Existing edge exclusion, vertical consumption and ambient-only Auto Page remain. Save and Cancel act on release, which emits only one gesture.

Wi-Fi had equivalent exposure. Leaving Settings via goPage caused the visibility tick to wipe input. Gadget now consumes non-taps for WifiUi keyboard screens including the shared name editor. Existing Settings edge guard, tap actions, credential clearing, timeout, alarm and low battery priorities remain. No threshold, layout, allocation or storage changes.

Native board contact and dispatcher tests passed with simulated Agenda state and production Wi-Fi input with stubbed network submission. Separate file-backed production Agenda tests through Apps_Gesture passed including repeated keys, swipe suppression, failed save and retry, deletion and restored navigation. Lab, ten regressions, browser Agenda and whitespace checks passed. See ROUND9B_ACCEPTANCE.md for pending physical checks.

C02 text ends at User expectation before C03. Folder selection currently descends and playing skips directory entries. Await the intended playback trigger and traversal requirements before changing MD-349 or running the combined protected and development builds. No new firmware measurements or hardware validation.

## 66. Round 9B corrective source checkpoint from bdbe8ef

C02. Open a directory in Library and tap PLAY ALL (Turkish equivalent on the same key). Normal row taps still browse or select a track. Md349, LocalPlayer and MediaCard use the existing radio owner, browser FAT stack, format filters and music::compare (numeric filename, lexical filename, full path tie break). The live subtree walk ignores unrelated siblings and needs no index or SD writes. Browser rows, page and cursor stay in place. Each browseStep yields after four operations or 1 ms during streaming, otherwise sixteen operations or 6 ms, subject to individual FAT latency.

Limits are 8 directory levels from root, 239 path bytes plus terminator, 50000 examined entries and 10000 tracks. An eligible path, depth, track, allocation or scan overflow rejects the candidate. The PSRAM queue uses 20632 bytes of offsets and block pointers on S3 plus 16384 bytes per 64 records, up to 2592920 bytes per queue or 5185840 during replacement before allocator overhead. No new task, persistent index, partition or PSRAM setting. Check actual headroom on Wavy02.

Cancel, empty, missing and limit failures retain the previous queue. First-track metadata and header checks precede decoder handoff. Only a successful decoder open installs the candidate. If the single decoder rejects the open, the prior playing or paused file is reopened from the start when possible. Later decode failures retain normal invalid-track handling. Ejection and removal invalidate both queues.

F02. Extended saver_fixture.py and saver_contracts.cpp with Device Name Save/Cancel and stationary holds on all three keyboards. Production keyboard unchanged. Native tests including media_contracts.cpp passed for the five-track parent and three-track artist, direct and nested tracks, unsupported files, sibling exclusion, queue ownership, exact highlighting, navigation, repeat, shuffle, cancellation, decoder rejection, allocation failure, 10000/10001 tracks and removal. Simulated peripherals only. All 77 RGB565 frames, alarm, Agenda, lab, ten regressions, location, browser, compiler log, connectivity and whitespace checks passed. Dual verification follows. Independent review and Wavy02 acceptance remain pending in ROUND9B_ACCEPTANCE.md.

## 67. Consolidated Round 9B corrective verification

Source c498393 including bdbe8ef, firmware v2.0.3-107-gc498393. Windows PowerShell 5.1 build.ps1 -SkipLibraryInstall -LocalStartupGifs with the pinned private inputs, protected first with -ProtectedKey 0, development second. Exactly two builds, both passed without retries or compiler warnings. Expected local artwork restriction and development ordinary NVS notices. Same hardware, OPI PSRAM and partitions. Byte deltas against §64 (5833ce3).

| Mode | Sketch | Application | OTA remaining | Compile / total s |
|---|---:|---:|---:|---:|
| Protected | 2263118 (+2564) | 2263264 (+2560) | 2455328 | 548.87 / 555.71 |
| Development | 2259866 (+2664) | 2260016 (+2672) | 2458576 | 526.71 / 533.58 |

Both static RAM 126144 (+48), compiler remainder 201536. Assets unchanged at 78 items and 1275184 bytes (20.27% of 6291456). Both passed check_artifacts.py with local regeneration, partition checks, crash privacy, check_storage_elf.py, embedded revision, expected mode and merged/full equality at 16777216 bytes. Development remains in build/. No archive.

SHA-256 for application, full image and shared assets

- Protected 8af2e41caf49eeca052d202c4c34ba6463b3d95a6b45ee1b865d86a1dda856b6 / 37410931300e22a17352b0754a66dae0fd7bccd030e89abfac4f5dd87b447149
- Development 8d6134da1e6f2852a264b952759f8115a948e30592ad58af8322c5c020cd59ef / 4f4f7061db149dac38a3f20f656b68710009423d43ded5e376f72553ecf09f85
- Assets 3570af434451a7583e63826aba7f87614005c9441303e41a6e0bbdbf110dba11

Pending independent diff review and [Wavy02 acceptance](ROUND9B_ACCEPTANCE.md), especially runtime headroom and audio continuity during large tree replacement. No deployment, enrollment, push or release approval.

## 68. Round 9B acceptance and Round 10 Phase A

Operator accepted development v2.0.3-107-gc498393 after independent review. Confirmed version, startup animation retention, automatic Wi-Fi reconnection, settings retention, Agenda persistence, Agenda and Wi-Fi keyboard input and accidental swipe prevention, Wi-Fi Device Name keyboard, alarm configuration retention, SD recognition, recursive PLAY ALL, ordinary touch navigation and long folder marquee all passed. Names scroll fully into view behind PLAY ALL, accepted. Button width is cosmetic backlog. Two of 48 MP3s would not play, cause unknown. Empty folders untested. Large catalogue performance and maximum queue replacement memory deferred until the larger drive is available. Alarm scheduling remains open. R9B-F02 and F04 closed, F03 deferred for performance testing and F05 deferred for diagnostic classification. Detailed unchecked scenarios in [Round 9B](ROUND9B_ACCEPTANCE.md) remain outside this sign-off.

At 588c72a, audited the shared seven-pose cache, radio timing, DiagnosticsPanel, SDK heap semantics and allocation owners. See [Round 10 evidence and physical checklist](ROUND10_ACCEPTANCE.md), including high-priority R10-A01, a source-level pause buffer overrun requiring separate correction. Wavy02 readings of 95% internal and 24% external heap used during background playback warrant byte and DMA measurements. No confirmed percentage defect or leak.

MSVC host tools/radio_preview.py and tools/radio_proposals.h produced five native VFD frames with fixed beat and EQ. Classic PNG unchanged, all differences confined to the slot. Visual approval pending. R10.1–7 audit and proposals only, R10.8 design only, R10.9 freeze frames only, R10.10 investigation only. Phase B, motion testing, builds and hardware checks pending. No firmware or asset changes. Retain §67 artifacts.

## 69. Round 10 approval, implementation and verification

Operator approved all four new designs, Random pool and session policy, naming and diagnostics after 71aeb46. Separately authorized R10-A01. Fixed pause bounds first at 08b91d3, then integrated R10.1–R10.10 at 134da1b. [Acceptance and allocation inventory](ROUND10_ACCEPTANCE.md). Visual approval covers stills. Source, host and both build gates passed. No Wavy02 validation of this revision yet.

- Audio.cpp clears both buffers using tracked byte sizes. Guarded MSVC check_audio_pause.py passed for three source types. No allocation growth or codec changes. Retest on the corrected candidate, including paused recovery.
- RadioFace.cpp preserves original geometry and reuses one packed cache. Radio.cpp advances a listening-session counter on fresh play. SettingsUi.cpp stores a separate ui/dancers byte only on successful Save. Classic defaults safely. Clipping in Gadget and ClockFaces protects long titles on new designs. No new frame buffer, task, timer, per-frame allocation or intentional PSRAM growth.
- DiagnosticsPanel.h clarifies byte-addressable heaps and shows internal DMA free, minimum and largest. Diagnostics.cpp adds a paired numeric record at the existing cadence for both heap totals, external largest and DMA minimum. Percentage arithmetic retained with an invalid-sample guard. No allocation migration. Runtime heap, stack, timing and the earlier 95% reading require hardware measurements.
- tools/radio_preview.py with production geometry matched all five approved PNGs byte for byte. Tested simulated beat, tempo, phase, stop, session retention, marquee, four themes and EN/TR. Supplemental MSVC probes compared all seven Classic masks to 588c72a, varied EQ and beat inputs from silence to high activity, checked 20 sessions, missing and all 256 persisted byte values and paired diagnostic masks. Native suite with pinned inputs passed including 77 RGB565 frames, settings Save/Cancel and write failure, percentage boundaries, keyboard ownership, alarm A01–A20, media and Agenda. Lab, ten regressions, browser JS, locations, compiler log, crash privacy and whitespace passed.

Exactly two Windows PowerShell 5.1 builds of v2.0.3-111-g134da1b using build.ps1 -SkipLibraryInstall -LocalStartupGifs with pinned private inputs, protected first with -ProtectedKey 0. No retries or compiler warnings. Expected local artwork restriction and development ordinary NVS notices. Arduino CLI 1.6.0, ESP32 core 3.3.12, Python 3.14.6, esptool 5.7.0, U8g2 2.36.18, WiFiManager 2.0.17 and SensorLib 0.3.1 unchanged. Same OPI PSRAM and partitions. Byte deltas against §67 source c498393.

| Mode | Sketch | Application | OTA remaining | Slot used | Compile / total s |
|---|---:|---:|---:|---:|---:|
| Protected | 2266366 (+3248) | 2266512 (+3248) | 2452080 | 48.03% | 526.36 / 533.06 |
| Development | 2263034 (+3168) | 2263184 (+3168) | 2455408 | 47.96% | 524.12 / 531.83 |

Both static RAM 126176 (+32), compiler remainder 201504. Assets 78 items, 1275184 B (+0), 20.27%, 5016272 B free. Both passed check_artifacts.py with local regeneration, partition checks, check_storage_elf.py, linked panic checks, expected storage mode, embedded revision and full/merged equality at 16777216 bytes. Development remains in build/. No archive, flash, provisioning, push or release. Round 7 remains separate.

SHA-256 in order of firmware.ino.bin, phosphor-full.bin and shared assets.bin

- Protected 43ab6b370ef279c8c6835ab90cb6f3bfdbe8c5d1fecb74fb6c3c81c868d73446 / d7061c4d645c9d01ae89ff9e3cdd6c7731a4a54f9e29d65bb9e5481f60931d39
- Development e3037354267009ababcb2e541d37a9ce4f5b7ec50e9b279f169f93d374d224d1 / 0aa581d3e5bc3d67675dd9ae3192db2a90bfd2f38b02d7a1f8cc997e2eff726c
- Assets 5056ef8ac6c3870f2fcdac1ab82593b0f383818ccb7a5fbd1d3563a95c84759e

## 70. Round 10 Wavy02 corrective pass from 3d2f747

A/B. Deployed development hash matched. M01–M07 establish tight internal/DMA margins, no proven leak. Map and ELF identify idle snow state. Snowglobe.cpp moves 420 + 170 UI-only particles to lazy, retained PSRAM with checked scene allocation, cleanup and five-second retry spacing. Expected gross BSS reduction 11800 B before bookkeeping. No DMA, stack or allocator policy changes. Radio.cpp now requires decoded PCM progress to renew the existing nine-second watchdog and clear retries. Diagnostics.h adds numeric connect failure, stall and poll gap events. Engine running alone precedes decoding. No attribution to SYNTH yet. Startup fallback only changes RAM. No persistence change.

Host gate passed with pinned GIFs via check_native.py including round10_contracts.cpp failure injection and watchdog wrap, startup_contracts.cpp preference reload, 77 RGB565 frames, alarm, media and Agenda tests. Consolidated builds pending. Retest both snow modes, reconnect and M01–M07 on Wavy02. Round 7 untouched.

C. After 4bcb3b2, DiagnosticsPanel.h checks capacity and same-snapshot minimum and largest against free. Host tests passed for invalid snapshots, reused pause storage and lock failure, paused queue rollback, all theme/language long station and metadata paths, native suite with GIFs, ten regressions, lab and both JS suites. No visual or session policy changes. Consolidated builds next.

D. Exactly one protected and one development Windows PowerShell 5.1 build of v2.0.3-114-g5f069ed, in that order. Same pinned tool versions as §69 checked, build.ps1 -SkipLibraryInstall -LocalStartupGifs with local approved inputs and -ProtectedKey 0 only for protected. No compiler warnings or retries. Expected local-only artwork and development ordinary NVS notices. Both passed check_artifacts.py with local regeneration, partition digest/layout, bootloader, crash privacy and check_storage_elf.py mode checks. OPI retained. No change to firmware after this build. Host-only additions exercise orphaned HeapDetail under overwrite and pixel isolation for metadata. Native and radio reruns passed. Classic PNG hash unchanged.

|Mode|Sketch vs §69|Application vs §69|OTA free|Compile / total seconds|
|---|---:|---:|---:|---:|
|Protected|2266830 (+464)|2266976 (+464)|2451616|543.24 / 550.22|
|Development|2263506 (+472)|2263648 (+464)|2454944|528.21 / 535.02|

Both static RAM 114424 vs 126176 (-11752), compiler remainder 213256. Assets 78 items, 1275184 B unchanged, 5016272 free. No physical savings claimed. Full images 16777216 B each. SHA-256 for application then full image, shared assets last.

- Protected ccea27c44e2b8d2a4105d93e576b19ea10692703bb9c6ba2f0984083ff4956f9 / c5cd0fa2a2ec764ebe1e963fc53c20bf51103667cb3b1d5e76c24c6744491582
- Development d6b9e837cea269dc6a067d7842554627280caffe2d47bfd193e6113540439b5f / 926f4784145e1e7ebe9d29408d0eeb1a1f4cba353ea2c9e38cbc6a6a6e035aa8
- Assets 80f0b4ebc712fa9e9d22550698c271a8e88ff91a8d98483ffb5ff3e786a5bec9

Development remains in build/. Resume with ROUND10_ACCEPTANCE.md physical return and ROUND9B_ACCEPTANCE.md. Verify hashes before any separately authorized deployment. No push, device operation, provisioning, release or Round 7 work.

## 71. Round 10D corrective pass from d4a83a7

Local checkpoints 635be20 (independent physical baseline), 4a5934a (audio and lifecycle), 5cd767c (preferences, Snow and diagnostic regression). Firmware v2.0.3-118-g5cd767c. Subsequent host fixture and documentation updates do not change firmware. See ROUND10_ACCEPTANCE.md for R10C-M01–M11 measured on 5f069ed, limitations and the pending R10D checklist. No claim of physical validation on this revision.

### Ownership and radio recovery

- Audio.cpp and Audio.h. The prior 100-tick polling escape could race callbacks and pending web output. The single feeding owner may hold the recursive connection mutex before taking mutex_audioTask. The decoder takes only the latter for decode/output and never waits on the owner lock. Radio releases the title mutex and command critical section before connection. Decoder-originated stop only drops running. Owner stop waits without a timeout escape, closes even paused files, cleans the socket and decoder and resets pending samples, partial write offset and PCM progress under exclusion. A stuck decoder can delay the owner indefinitely. There is no unsafe forced destruction.
- Atomic running and stream gates are checked again inside the mutex. One output step per acquisition lets Stop proceed even with repeated zero consumption. setDefaults routes connecttohost (including library reconnects) and file replacement through stop. Invalid hosts stop too. A new source must publish readiness before work resumes. Owner Stop during blocking connect remains queued. The decoder task is persistent, with no core reassignment. Existing pause lock and file ownership remain.
- Radio.cpp and RadioFace.cpp. The stopped hook runs before unlocking. No clearing after connect that could discard new PCM. Radio progress indicates decoded samples before delivery. Strict elapsed >9000 ms from blocking return or last progress, three outer retries and renewal on PCM stand. Failed retains listening intent and serial but Radio_On and Radio_Busy drop when idle. Pending, draining, local sound or live stream still block updates. Toggle or selection retries on first action. Random uses the existing pick through failure, reconnect, station and navigation. Stop or local takeover ends intent.
- Preferences. RetryPrefs gates ui, games and tools for five seconds after failed begin. SettingsUi reloads startup flags, saver, dancer draft and selection, access, cycle and holidays on success. Closed handles cannot commit default-derived edits. Caches change on checked writes. GameRunner reloads before score comparison. ToolApps reloads level offsets on failed save without success feedback. The existing two float writes remain nontransactional. Individual underlying read errors after a successful begin can still be indistinguishable from missing keys through Arduino getters. Startup fallback remains transient. The earlier startup incident and SYNTH stutter are unexplained.
- Snowglobe and Diagnostics.h. Shared localized canvas clear, retry message and corner clock use existing VFD primitives. The original five-second retry and all-or-nothing publication remain. The appended event uses a 32-bit timestamp and seen flag in the existing rate limiter. No queue growth, task, stack reservation, new mutex, permanent buffer or new dynamic allocation. Three preference wrappers store timestamps and status in place of open flags. Atomic gates replace existing scalars. No change to DiagnosticsPanel, artwork or partition layout.

### Host verification

Ran from repository root with the approved private GIF directory. All passed after resolving host fixture compilation issues (overloaded decode and missing cycle table). No tests disabled. MSVC runs production stopSong, performAudioTask, playChunk, PCM callback, radio wrapper, dispatch, watchdog, session and dancer selection with simulated network, codec, I2S and task primitives. Callback, first write and partial retry were each held for 150 ms. Host coverage includes independent preference storage, startup asset/dictionary failures, both Snow draws at all three failure positions with simulated display and allocation, real diagnostic pixels across invalid pools and recovery, existing alarm, media, keyboard, storage, civil time, rendering and all 77 local startup frame checks. Device scheduling, physical persistence, allocation margins and audible behavior remain open.

```powershell
$gifs="$HOME\Downloads\PHOSPHOR_CODEX\NEW_STARTUP_ANIMS"
$env:PHOSPHOR_TEST_GIFS=$gifs
python -B tools/check_native.py
python -B tools/check_audio_pause.py
python -B tools/check_regressions.py
python -B tools/check_lab.py
node tools/check_agenda.js
node tools/check_locations.js
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/check_compiler_log.ps1
python -B tools/radio_preview.py build/R10D-preview
git diff --check d4a83a7
```

### Dual build evidence

Windows PowerShell 5.1, Arduino CLI 1.6.0, ESP32 3.3.12, Python 3.14.6, esptool 5.7.0, U8g2 2.36.18, WiFiManager 2.0.17, SensorLib 0.3.1, vendored audio 3.4.4 and QRCode 0.0.1. Same OPI configuration. One build per mode, no retries or compiler warnings. Expected local-only artwork notices and ordinary NVS warning for development. Protected mode needs pre-enrolled HMAC block 0. No device action taken.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -SkipLibraryInstall -LocalStartupGifs $gifs -ProtectedKey 0
python -B tools/check_artifacts.py --local-startup-gifs $gifs
python -B tools/check_storage_elf.py
# Protected copies verified before building development.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -SkipLibraryInstall -LocalStartupGifs $gifs
python -B tools/check_artifacts.py --local-startup-gifs $gifs
python -B tools/check_storage_elf.py
```

Package, regenerated assets, reviewed bootloader, partition table, crash privacy including check_crash_privacy.py and ELF mode checks passed for each. xtensa-esp32s3-elf-nm confirmed both callbacks linked. Get-FileHash verified copies in ignored R10D-5cd767c/protected and development directories. Development remains in build/. Full images 16,777,216 B each, with separate assets.

|Mode|Sketch vs §70|App vs §70|OTA free|Compile / total seconds|
|---|---:|---:|---:|---:|
|Protected|2,269,390 (+2,560)|2,269,536 (+2,560)|2,449,056|553.05 / 559.86|
|Development|2,266,086 (+2,580)|2,266,240 (+2,592)|2,452,352|526.78 / 533.72|

Static RAM 114,440 (+16) and compiler remainder 213,240 (−16) in both. The small increase covers retry and diagnostic bookkeeping within aggregate linker alignment. Retained 11,736 B of the 11,752 B recovery. No runtime heap extrapolation. Assets unchanged at 78 items and 1,275,184 B with 5,016,272 free. SHA-256 application and merged image respectively, then shared pack.

- Protected d62093b430da0978ed828119adf504589ac2360ad02b6ef9694963cbf2b25e4f / daf7ba68044dc76ba5d6970f0fa68ebebdb35ca769bdd8c93a0bcd981dc52a7e
- Development e74081eb3a30bae9f20512dfb159e8a065d3b45de2f5de92d2e4e9fa8c4f74a5 / dabb15e062965d21203ae61c2ab8fe0d0bd66bd8a20b703fdbba02d0c129ca26
- Assets bd99ad97cc9d6fd2e5677d7d157f3b567e768fe5d0e59398f6c84b70a56795db

Independent review and matched Wavy02 checks pending. No push, deployment, provisioning or Round 7 work.

## 72. Lab Round 7A investigation (2026-12-22)

Clean christmas-2026 at 21a214184a2692d4fb112d868f7a2badcc263968 (v2.0.3-119-g21a2141). [Investigation](ROUND7A_INVESTIGATION.md) covers R7.1–10, source matrix and prioritized review register. [Wavy02 record template](ROUND7A_LAB.md) separates existing observations from pending measurements. Updated Phosphor_On-Wavy_Implementation_Plan.md. Current operator handoff supersedes historical plans.

V2 schematic checked against vendor examples, pinned SDK and source. ETA6098 STAT drives LED1. No direct USB or charge telemetry identified. Divider nominally matches. The 4.12 V table result is 97%. USB jumps need paired readings and uptime before any calibration. Normal dark rendering and panel transfers already gated. Accelerometer, retained app callbacks and audio analysis merit measurement. No measured efficiency gain.

Documentation checks only, including diff whitespace, measurement columns and source scope. No firmware, configuration, memory allocation or security changes. No builds, deployment, push or new physical tests. §71 measurements remain historical. Carry all pending acceptance and hardware gates forward. Stop for operator and independent review before diagnostics or implementation.

## 73. Lab Round 7B mandatory checkpoint

From clean acf9b66. Operator confirmed Rev1.1. See [paired checklist](ROUND7A_LAB.md#7b-synchronized-pass-pending-supersedes-earlier-collection-order). R7B-01–04 host verified. Firmware builds grouped at final checkpoint. adc_bsp caches the existing eight-read batch and timing without new reads. DiagnosticsPanel and SettingsUi add two localized pages, reusing visible sampling. Fixed snapshot and 156 B formatting buffer, no new tasks, heap, logging or storage. Existing estimator, calibration, filter and charge heuristic unchanged.

Gadget replaces the question with automatic entry after >30 s on a valid batch below 20%, >=3.2 V and existing heuristic false. Brightness.h combines 10% and Night Dim 15% as ceilings. Dark wins. Board settings, HTTP, BOOT slider and lamp explicit requests above 10 release only the battery cap until three consecutive valid estimates >=22% clear the episode. This release margin avoids ordinary boundary chatter and ignores inferred charge alone for release. Automatic lamp restoration is excluded. No automatic writes. Restart reloads saved brightness, losing override and restarting grace. No calibration or inferred USB decision.

Native production fixtures passed including faults, navigation, caps, lock, wake, alarm, restart model and EN/TR previews retained in R7B-be2882e/build/previews. check_lab, check_regressions (10), check_audio_pause and diff checks passed. Physical validation, runtime margins and all earlier gates remain open.

## 74. Lab Round 7B lifecycle checkpoint

Mandatory checkpoint c9ea610. R7B-05 found global raw and knock diagnostics. R7B-06 deferred to preserve continuous readings. R7B-07 uses Touch349Board display transitions and GameTime.h for all Play clocks. Apps gates game tick and input while dark. Blackjack drops pending and latched knocks on resume. No audio, alarm or hardware changes. Three 32-bit counters plus flag and one Blackjack generation, no allocation. Host coverage exercises Play callback retention, rollover, repeated sleep, tools isolation and clock use. R7B-08 source assessment only. See ROUND7B_RUNTIME.md for findings and pending checks. Dual build evidence below.

### Final verification · 2026-12-22

v2.0.3-122-gbe2882e confirmed in both applications and both full images. Same pinned Windows PowerShell 5.1 tools and dependencies as §71. build.ps1 -SkipLibraryInstall -LocalStartupGifs with the private inputs in ROUND11_ACCEPTANCE, adding -ProtectedKey 0 for protected. First launch stopped before compilation because CLI build-directory cleanup encountered the open result log. Moved output capture and copies outside that directory. One successful compilation per mode. No compiler warnings. Expected local-only artwork warning and ordinary development NVS notice. Protected requires pre-enrolled block 0. No deployment.

|Mode|Sketch vs §71|App vs §71|OTA free|Compile / total seconds|
|---|---:|---:|---:|---:|
|Protected|2,270,906 (+1,516)|2,271,056 (+1,520)|2,447,536|561.59 / 568.62|
|Development|2,267,610 (+1,524)|2,267,760 (+1,520)|2,450,832|518.55 / 525.46|

Both static RAM 114,648 (+208), compiler remainder 213,032. Assets unchanged at 78 items, 1,275,184 B, 5,016,272 free. No soft limits reached. Runtime memory and energy unmeasured. check_artifacts with local GIFs, crash privacy and check_storage_elf passed. Hash-verified copies in ignored R7B-be2882e/build/{protected,development}. Development remains in build/. SHA-256 for app and 16,777,216 B merged firmware, then separate pack.

- Protected f0dbb0e5a8a372f8b1752f4f8132ffe1375b33ceb4f75d18a10362ab89b16ad9 / beb97548b03f062cbb0f83af5f9b15b4738ce4ff9245e03e021fa1689094d62d
- Development ca7d937d0d09c96fe95e951eec0bd800eaa37fe4fbff12fed36a1cc3cbae63aa / f764f758cd9d7fa9424cbe11d7ab8d21a837c130612a6394860719d67b7f4531
- Assets ae8d9457920da4a29586186b9e0081b0d1696484f887ce985c27d8e7a52cbb46

Final check_native passed after correcting the isolated Agenda fixture and aligning synthetic ADC timestamps. Added initialization, stale, invalid and combined-cap renderer assertions. Reviewed EN/TR output. Node Agenda, locations and PowerShell compiler-log checks passed. Only fixture and documentation changes after be2882e. See [runtime checks](ROUND7B_RUNTIME.md) and [paired measurements](ROUND7A_LAB.md). Carry earlier open issues including startup, SYNTH, MP3, runtime margins and protected qualification forward. Stop for independent diff review and operator authorization. No calibration, deployment or push.

## 75. Lab Round 7C · manual light and Power diagnostics

Clean d8c5189 on christmas-2026, previous built source be2882e. Firmware checkpoint e30353b. At acf9b66 Touch349Board::setBrightness cleared dim_pct_ and Gadget::dimTick only imposed Night Dim on entry. Round 7B continuously reconciled the cap without remembering that release. Brightness.h now keeps a separate volatile night override. Any deliberate adjustment in the window releases Night Dim until an observed outside tick (including disabled) or restart. Switching between active windows without leaving stays overridden. Settings.cpp schedules and the 15% ceiling are unchanged. Above 10 also releases an active battery restriction. Neither override anticipates future episodes. Battery grace, distinct samples, invalid interruption, three valid estimates >=22%, charging heuristic and reboot behavior are unchanged.

### Caller audit

Paths relative to firmware/src, with board files under boards/touch349 and gadget files in its gadget directory. Classifications refer to d8c5189 and e30353b respectively.

|Source and purpose|7B|7C intent|Correction|
|---|---|---|---|
|core/Board.h, Touch349Board.h/.cpp setBrightness|Implicit manual|Required Manual, Lamp or Restore|Remove default, persist changed Manual only|
|Touch349Board::initBacklight, Settings.cpp load and nightWindow|Preference read, initial dark, schedule|Automatic|None|
|SettingsUi.cpp BRIGHT|Implicit manual|Manual|Explicit|
|Touch349Board::accessAction/accessTouch, AccessPanel.h, Touch349Ui.cpp|Visual preview, conditional manual release|Preview only until explicit slider release|Same-value release works at night, overlay uses requested level|
|Apps.cpp Apps_Open, ToolApps.cpp lampEnter|Save snapshot only|Explicit app selection including LAN, start at configured level|Lamp releases current limits as eligible, no forced maximum|
|ToolApps.cpp lampGesture|Manual swipes persisted, tap color only|Temporary Lamp swipes, taps unchanged|Separate target, no preference writes|
|ToolApps.cpp lampExit|Nonmanual but wrote old snapshot|Restore current preference|Avoid stale writes after remote change, preserve override flags|
|core/net.cpp /brightness with pct|Implicit manual including malformed conversion|Explicit Manual for decimal 5–100|Reject malformed/out-of-range input with 400 before override|
|core/net.cpp /status and /brightness without pct, SettingsUi.cpp readback|Read only|Configured level|No sync writer found. External clients sending pct are commands|
|Gadget.cpp dimTick, Brightness.h, Touch349Board::setDim|Automatic night and battery updates|Automatic|Honor independent night override|
|Touch349Board::setDisplayOn, powerOff, access, buttons and touch, core/net.cpp /display|Automatic dark or wake|Automatic|None|
|Gadget.cpp alarm and timer, SettingsUi.cpp Wi-Fi notice, lock, unlock and navigation|Wake or no light request|Automatic|None|
|Touch349Board.cpp first frame, render, fadeBacklight, setDuty|Direct driver delivery|Automatic target or transition|Record every step, initial LEDC dark equals zero|
|DiagnosticsPanel.h Power|Cached configured and effective|Read only|Refresh brightness rows on draw, add command and night release|

No other production backlight writer found. Initial dark, off and fades intentionally differ from the steady target. No retained driver percentage existed. Applied is the last issued level, with no confirmation of driver success, PWM, light or current. Power may show a pre-fade command on a wake frame. Blocking fades, dark and Lamp cannot be observed continuously from Settings. The configured value is the in-memory preference, not NVS readback. Two byte-sized board fields and one policy flag before padding. No new dynamic owner, task, polling, ADC read or timer.

### Verification

tools/saver_fixture.py and saver_contracts.cpp exercise extracted production setter, cap logic, dimTick, fades, duty mapping and command tracking, lamp entry/exit, LAN parsing and brightness rows. Mocked Preferences, LEDC, time, schedule provider, display transitions, ADC samples and transport. Settings and LAN dispatch checked at source level. Includes combined and repeated changes, low settings, independent recovery including interrupted and duplicate samples, fresh policy after restart, dark and wake, intermediate command and remote preference during Lamp. check_native passed including A01–A20, display access, game clocks, saver motion, ADC faults, MD-349, storage, settings, Agenda and 77 local startup frame comparisons. check_lab, check_regressions (10), check_audio_pause, Node Agenda and locations, PowerShell compiler-log checks passed. Inspected production Power previews for EN/TR in all four themes under ignored R7C/build/previews. No clipping or overlap observed. No hardware evidence.

See [LABWAVY checks C01–05](ROUND7A_LAB.md) including open R7B-F04 and [deferred motion work](ROUND7B_RUNTIME.md). R7B-06 remains investigation only after Christmas. All earlier physical, privacy, enrollment, rights, startup, SYNTH, MP3 and runtime margin gates remain. Stop for independent review and LABWAVY acceptance. No deployment, provisioning or push.

### Dual build evidence

Windows PowerShell 5.1 build.ps1 -SkipLibraryInstall -LocalStartupGifs with ROUND11_ACCEPTANCE local inputs and -ProtectedKey 0 for protected only. Pinned CLI 1.6.0, core 3.3.12, Python 3.14.6, esptool 5.7.0, SensorLib 0.3.1, U8g2 2.36.18, WiFiManager 2.0.17, audio 3.4.4 and QRCode 0.0.1. One successful compilation per mode. Verified v2.0.3-124-ge30353b in each application and merged image. Documentation only after e30353b.

|Mode|Sketch B vs §74|App B vs §74|OTA use / free B|Compile / total s|
|---|---:|---:|---:|---:|
|Protected|2,271,342 (+436)|2,271,488 (+432)|48.14% / 2,447,104|531.20 / 538.37|
|Development|2,268,082 (+472)|2,268,224 (+464)|48.07% / 2,450,368|522.98 / 529.84|

Both static RAM 114,656 B (+8), 213,024 remaining. Assets unchanged at 78 items and 1,275,184 B (20.27%, 5,016,272 free). Compared to archived 7B only version header bytes changed. No soft threshold crossed. No compiler warnings. Expected local artwork warning and development ordinary NVS notice. Protected requires pre-enrolled block 0. Both passed check_artifacts with local GIFs, check_crash_privacy and check_storage_elf. Project owns dump entries and SDK flash, UART and ELF writers are absent. Link checks do not qualify physical storage or crash behavior.

SHA-256 verified against copies under ignored R7C/build/{protected,development}. Development remains in build/. Application and 16,777,216 B merged image respectively, then separate pack.

- Protected 9b98ff142ab26b88757935a50d942c08de2440200a785cf09d3c07599445de96 / 9c44d7511f17ba9acbfa2f0c413f47b57b9a7496b68f1642a92ddc0fc6eb2b36
- Development 196c6166d2401c80d7102216da30c8b4aa922dce49f3323f619800bd6348ebf2 / e5f9d60e0f83ba1871084664957744bfcf8e05f7dc26fdf2fe8a4b5bf20f0c30
- Assets 510aed8a8b6951bd4688acb862a5f57eee30bf3f3d63afa84459b8e3654306d7

## 76. Lab Round 7D · Lamp controls and brightness isolation

Local baseline dbfb5b7, firmware 7134d85 (v2.0.3-126-g7134d85). Only additional host coverage and documentation follow that firmware commit. Supersedes the Lamp rows and override expectations in §75.

**R7D-01/02.** ToolApps.cpp starts each session at 25%. A single advances to 50%, 100%, then Apps_Close returns to Tools. Horizontal navigation still exits. Vertical swipes no longer adjust the level. The existing warm white through rainbow sequence wraps and the color index survives reopening in RAM. Two releases less than 280 ms apart advance only the color, including at 100%. The board already classifies holds and swipes. Its BOOT double-click tracks a separate physical button. Lamp pairs completed tap gestures locally just inside that 300 ms interval. A single waits 280 ms plus tick latency. Unsigned subtraction handles rollover. A late release resolves an overdue single first and starts a new pair only if still open. No position matching. Touch349Board.cpp suppresses fallback taps for Lamp drags reaching the existing 20 px travel threshold and consumes releases spanning entry or exit.

**R7D-03/04 and F01/F02.** Touch349Board.cpp/.h reserve lamp_pct_ for Lamp and clear it on Restore. Only Manual can set policy overrides and persist a changed level. Automatic cap changes still update dim_pct_ behind Lamp without initiating a fade. Entry, steps and lit exit command the driver directly to keep taps responsive. The existing level panel shows steps. Valid LAN changes update SET and the live manual policy without replacing the Lamp target or showing a misleading LAN overlay. Invalid requests still fail before the setter. Board.h and DiagnosticsPanel.h use the board's actual target for EFF including zero in darkness. CMD remains the last driver command. No extra telemetry or ADC reads. One timestamp and a pending flag, no new heap owner, task, timer, preference or partition.

Exit cancels pending input on final single, horizontal swipe, explicit close, same or different app replacement and page synchronization. Display off (including sleep/lock) and PWR shutdown close Lamp after dark to avoid a bright restore pulse. Apps.cpp rejects opening Lamp while dark. Lock and overlay routing stay in place. Fresh boot initializes the target inactive and pending flag clear. Existing shutdown and latch logic takes precedence. No separate automatic critical-voltage shutdown was identified in the firmware. No new threshold or cutoff was introduced. Physical battery protection is unverified.

**R7D-05 and F03.** tools/saver_fixture.py and saver_contracts.cpp replace the policy-contamination expectations. Production callbacks, tap timing, hold and reversed drag handling, app dispatch, dimming, policy, setter, LAN parsing, diagnostic rows and power paths run with simulated time, samples, preferences, app lookup, LEDC, radio drain, latch and panel. Checks cover color wrap and retention, all levels, rollover, cancellation, replacement, dark rejection, restoration, overlapping limits, recovery, new episodes, schedule edges and legitimate LAN overrides. Restart behavior is supported by source initialization and preference-write checks. Actual reset, touch timing, electrical cutoff and emitted light require hardware. No claim of an end-to-end network or physical test.

Final check_native passed including Lamp lifecycle, A01–A20, display guards, BOOT slider, lock and touch ownership, settings, storage, media, ADC, Agenda, startup and all 77 local frames. check_lab, check_regressions (10), check_audio_pause, Node Agenda and locations and PowerShell check_compiler_log passed. During fixture work corrected mock dim and display synchronization, Turkish test encoding and a stale helper name before the final pass.

### Build and archive evidence

Pinned §75 versions verified. Windows PowerShell 5.1 build.ps1 -SkipLibraryInstall -LocalStartupGifs with ROUND11_ACCEPTANCE inputs, adding -ProtectedKey 0 only for protected. One successful compilation per mode. Full version found in application and merged images. Both passed check_artifacts including crash privacy and local artwork, plus check_storage_elf. Project owns dump entries with SDK flash, UART and ELF writers absent. Protected needs pre-enrolled block 0. No compiler warnings or errors. Expected development ordinary NVS and local artwork notices. Keep both local pending rights clearance.

|Mode|Sketch B vs e30353b|Application B vs e30353b|OTA used / free B|Compile / total s|
|---|---:|---:|---:|---:|
|Protected|2,271,578 (+236)|2,271,728 (+240)|48.14% / 2,446,864|540.55 / 547.65|
|Development|2,268,318 (+236)|2,268,464 (+240)|48.08% / 2,450,128|520.73 / 527.82|

Each uses 114,664 static B (+8), 213,016 remaining. Assets 78 items, 1,275,184 B (+0), 20.27%, 5,016,272 free. Only the version field differs from archived 7C. No measured soft threshold crossed. Runtime margins remain unmeasured.

SHA-256 checked against copies under ignored R7D/build/{protected,development}. Development remains in build/. Application and 16,777,216 B merged image respectively, then separate pack.

- Protected 80f3472d332dfc2e4d11a758688b3f23439aaf70468887e1e1e4d47a386026cd / 448e30ca87e5765627d22cc6c6a737ffd6f4a435eac84fb54d0a02e2adcfcf73
- Development 184d7f55f1dad413f4febe179162359d1d58ea86c13f03d6c0ad53baa60411e7 / c235bbfb4f21481335addc8d7e81324b1b7d9f2d65e8620c3d0796a295443e65
- Assets 57e9069293dae441290ff25b9e95725df9502fb29d2bab60cc1dc9aee5c0f86b

Stop for independent diff review and [LABWAVY D01–05](ROUND7A_LAB.md). All earlier acceptance and release gates remain pending where unresolved. R7B-F04 stays open and R7B-06 remains deferred until after Christmas. No deployment, hardware work, provisioning or push.

## 77. Lab Round 7E · LABWAVY acceptance and battery investigation · 22 December 2026

Clean start bdad0ae (v2.0.3-127-gbdad0ae). Firmware unchanged from 7134d85. Local build/ application contains v2.0.3-126-g7134d85 and matches §76 development. Rechecked SHA-256 for both archived image pairs and packs against §76. The report does not identify the flashed build mode.

**Physical evidence supplied by owner.** Application and assets only, both writes hash-verified by esptool. Boot passed in full. LABWAVY v1.1, ESP32-S3 QFN56 rev v0.2, 8 MB embedded PSRAM, 16 MB quad flash, 40 MHz crystal, USB Serial/JTAG. Lamp opened at 25%, singles advanced levels then closed, doubles cycled colors. Extremely fast doubles occasionally counted as singles. Accepted for Christmas, defer pending recipient feedback. No changes to gestures. See [remaining cases](ROUND7A_LAB.md).

**Endurance report.** Operational throughout three hours on battery. SET/EFF/CMD 47%, saver after 5 min, scene change every 5 min, lock after 15 min, auto-off observed with independent timeout unknown. Mixed idle, dark and manual diagnostic checks. Times approximate, clock photographs separate. Every captured batch had 8/8 valid, intervals 5001–5023 ms.

|Nominal min|Sample|Calculated / filtered mV|EST / clock %|
|---|---|---|---|
|5|257|3857 / 3856|63 / 63|
|15|382|3852 / 3848|61 / 61|
|30|572|3846 / 3841|60 / 60|
|60|943|3829 / 3825|56 / 56|
|120|1704|3783 / 3786|45 / 46|
|180|2454|3736 / 3743|31 / 31|

T+5 to T+180 fell 113 mV and 32 displayed points. No capacity, total runtime or power-saving inference. No final Power capture before reconnect. Reset field 11 left uninterpreted.

**R7E-01.** Bolt initially absent, appeared on USB and persisted about two minutes after unplugging. Power stayed UNKNOWN on both sources. Bank output 5.7–6.2 W includes system load. [Waveshare revision guide](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49/Resources-And-Documents) maps Rev1.1 to V2. Retrieved the [V2 sheet](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.49-V2/blob/d614cfca6c43daed5696f2c2b423ce04bf9266a1/hardware/schematic/ESP32-S3-Touch-LCD-3.49-Schematic-V2.pdf) and matched its Git blob to the [7A wiring review](ROUND7A_INVESTIGATION.md). Relying on that sheet trace, ETA6098 STAT drives LED1. Neither STAT nor VBUS has a documented MCU or expander sense input. GPIO4 measures divided VBAT. USB data cannot establish charger presence. No electrical verification. DiagnosticsPanel.h:78 deliberately prints UNKNOWN. A separately labeled voltage inference could reuse state.charging, but even a flat trend can retain true. Leave the hardware row and layout intact.

adc_bsp.cpp:71–79,111–128 seeds a reference on first good batch. At the first valid batch after at least 120000 ms, compare filtered voltage and replace the reference. Rise >=20 mV sets true, fall >=20 mV clears, otherwise hold. Each valid batch >=4.18 V filtered forces true after comparison. No further debounce, cable event or expiry. A fall below 4.18 V alone cannot clear it. Window phase and smoothing explain possible persistence beyond one window, with no guaranteed maximum. Exact observed crossing unknown.

**R7E-02.** adc_bsp.cpp:109,135–136 and Touch349Board.cpp:700–703 use the same rounded curve result. firmware.ino:40–50,190–206 copies to state before rendering. Gadget.cpp:385–393,438 and ClockFaces.cpp:181,213 use that state. DiagnosticsPanel.h:60–75,90–94,201–219 formats the main-loop snapshot on page entry and on the first draw >=1000 ms after refresh. No extra conversion. Normal visible clock frame <=500 ms, Settings <=1000 ms (Gadget.cpp:1306–1332). Allow up to about 2 s for cached text after an update if refresh just misses a frame, plus loop latency. Add nominal 5 s to reach a new batch from a physical change. No hard bound during stalls or invalid reads. Failed batches retain the last estimate, with INVALID and good age in diagnostics. STALE applies when a valid batch is over 10 s old.

Separate captures can straddle updates (#112 94 vs 95, #151 91 vs 93). Initial #72 3836 mV 59% vs separately reported 89% remains unexplained. One ordinary frame delay does not establish that gap. No demonstrated same-sample disagreement.

**R7E-03.** adc_bsp.cpp:46–65,81–109 averages positive readings from eight attempts, seeds directly then moves 10% toward each valid mean. #151 was 3878 calculated vs 4057 filtered. After brief reconnect and removal #2482 was 3748 vs 3777 mV, 42%, up 34 filtered mV and 11 points over #2454. The curve rises from 30% at 3740 to 40% at 3770 mV. Elevated history decays by 0.9 per good update at fixed input. Neither transition measures stored charge. Intervening samples unknown. The bolt reads the filter without feeding back. Brightness.h:18–30 uses the inference to inhibit new low episodes after warmup (>30 s, valid, >=3.2 V and <20%). Three successive valid estimates >=22% clear an active episode independently. Changing lag or inference could alter protection timing.

Host arithmetic check only, synthetic 5 s steps starting at 3743 mV. 24 inputs at 4100 gave 4072 filtered and bolt on. Switching to 3748 gave 4039 on the first step, then 3774 and bolt off at step 24. Separately, 3777 converges to 3750 after 24 inputs at 3748. No reconstruction of actual cable timing.

**R7E-04.** Apparent 1211 ms at #2454 remains uncertain. SettingsUi.cpp:828–831 clears before drawing. DiagnosticsPanel.h:45,60–75,182–186,211–219 replaces the full bounded string, right aligns with width fallback and spaces rows 26 px apart. FILTER plus space and ten unsigned digits fits 26 bytes including terminator. No concurrent ADC writer or partial text replacement identified. No confirmed artifact or cause. Revisit only on repeat evidence.

**R7E-05.** Documentation only. No firmware correction justified, no new suite or builds, zero resource delta. §76 retains host and dual-build evidence. No new release blocker or further endurance run required. Carry forward all unresolved review, physical, runtime margin, credential protection, provisioning and artwork gates. R7B-F04 restricted USB recovery remains open and R7B-06 deferred until after Christmas. Retain all other prior deferrals. No release authorization implied.
