# Phosphor ESP32 — Christmas Gift Project
## Development handoff — December 12, 2026

## 1. Project objective

We are developing a customized version of the open-source Phosphor firmware for the Waveshare ESP32-S3-Touch-LCD-3.49 V2, Case A.

Three devices are intended as Christmas gifts for Robin, Jax and Mo. All three will run the same firmware with individual runtime configuration.

Our priorities are:

1. Reliable offline operation and comprehensive on-device Wi-Fi management.
2. Integrated local MP3 player using the microSD card.
3. Appointment management and display.

Hardware delivery is expected December 14–15, 2026.

Christmas Eve is the delivery deadline. Robin's device takes priority because it must be shipped from Germany to Belgium.

Appointment management must not delay shipping. It can be delivered through a later firmware update.

We are deliberately developing, compiling and reviewing firmware before the hardware arrives to minimize the time required between delivery and shipping.

## 2. Current project status

As of the evening of December 11, 2026:

- Repository and personal GitHub fork established.
- Windows development environment installed and operational.
- Native PowerShell build script implemented and tested.
- Baseline firmware compiled successfully.
- Repository architecture previously audited.
- A1 offline-startup refactor implemented, compiled, committed and pushed.
- A2 bounded system and network diagnostics implemented, compiled, committed and pushed.
- Development notes updated with both milestones, measured resource utilization, approved requirements and outstanding validation tasks.
- Final A2 documentation commit pushed.

**A1 and A2 are complete at the source-development and compilation level. Physical hardware validation remains outstanding.**

Do not repeat the initial feasibility assessment or environment setup.

## 3. Repository and documentation

Upstream repository:
https://github.com/melihkoray/phosphor

Upstream baseline: v2.0.3

Original upstream commit:
`4524626a31975dd51b442edacfd0264057f1cf63`

License: GPL-3.0.

Development branch: `christmas-2026`

The user will supply the latest repository checkout.

Before implementation:

- Inspect the actual repository, branch, HEAD and working-tree status.
- Read `docs/DEVNOTES_Phosphor.md` in its entirety.
- Treat the current repository as the source of truth.
- Do not assume previous commit hashes represent current HEAD.
- Check whether apparent tracked-file differences are merely Windows/Linux line-ending differences.

The development notes are the authoritative record of our implementation decisions, measured results and outstanding requirements.

Important files:

- `build.ps1`
- `build.sh`
- `docs/DEVNOTES_Phosphor.md`
- `firmware/firmware.ino`
- `firmware/partitions.csv`
- `firmware/src/core/`
- `firmware/src/boards/touch349/`
- `firmware/src/boards/touch349/gadget/`
- `libraries/`
- `assets/`
- `tools/`

Preserve the original upstream Bash build script.

## 4. Hardware and development environment

### Hardware

- ESP32-S3 dual-core processor.
- 16 MiB flash.
- 8 MiB PSRAM.
- 640 × 172 capacitive touchscreen.
- Integrated Wi-Fi and Bluetooth.
- microSD slot.
- ES8311 audio codec.
- Integrated mono speaker.
- RTC.
- Samsung INR18650-35E 3500 mAh unprotected flat-top battery.

Waveshare confirmed that the ordered devices are V2.

Preserve existing automatic hardware revision detection.

Manufacturer resources:

- https://www.waveshare.com/esp32-s3-touch-lcd-3.49.htm
- https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49
- https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49/Resources-And-Documents

### Development environment

Development takes place on Windows using native PowerShell.

- Windows PowerShell 5.1.26100.9711
- Git 2.55.0.windows.3
- Python 3.14.6
- Arduino CLI 1.6.0
- Arduino ESP32 core 3.3.12
- esptool 5.7.0
- U8g2 2.36.18
- WiFiManager 2.0.17
- SensorLib 0.3.1
- Vendored ESP32-audioI2S 3.4.4
- QRCode 0.0.1

Do not assume Bash, WSL or Linux is available on the user's workstation.

Normal development build:

```powershell
.\build.ps1 -SkipLibraryInstall
```

If PowerShell blocks the unsigned script:

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
```

Use `python -m esptool` rather than assuming Python's Scripts directory is on PATH.

The workstation requires approximately ten minutes for recent feature builds. Avoid unnecessary compilation cycles and forced clean builds.

## 5. Measured resource utilization

All figures below are from successful Windows compilations.

| Resource | Original baseline | A1 | A2 |
|---|---:|---:|---:|
| Compiler sketch size | 2,200,646 B | 2,203,486 B | 2,206,898 B |
| Application binary | 2,200,800 B | 2,203,632 B | 2,207,040 B |
| Static RAM | 120,152 B | 120,176 B | 122,672 B |
| Application utilization | 46.64% | 46.70% | 46.77% |
| Asset pack | 932,532 B | 932,532 B | 932,532 B |
| Compilation duration | 31.26 s | 625.21 s | 589.27 s |
| Total build duration | 33.44 s | 628.47 s | 591.47 s |

A2 overhead relative to A1:

- Sketch size: +3,412 bytes.
- Application binary: +3,408 bytes.
- Static RAM: +2,496 bytes.
- Asset size: unchanged.

Cumulative application binary overhead: 6,240 bytes.

Current remaining capacity:

- Application flash: 2,511,552 bytes per OTA slot.
- Compiler-reported remaining static RAM: 205,008 bytes.
- Asset partition: 5,358,924 bytes.

The latest successful build reported:

`v2.0.3-4-g1daca11`

This identifies the pre-commit Git baseline, not the subsequently pushed A2 commit.

Runtime heap, PSRAM, DMA availability and task stack consumption remain unmeasured.

Do not confuse compiler-reported remaining RAM with actual runtime heap.

### Partition layout

| Partition | Offset | Capacity |
|---|---|---|
| NVS | `0x9000` | 20 KiB |
| OTA metadata | `0xE000` | 8 KiB |
| Application 0 | `0x10000` | 4.5 MiB |
| Application 1 | `0x490000` | 4.5 MiB |
| Assets | `0x910000` | 6 MiB |
| Writable filesystem | `0xF10000` | 896 KiB |
| Core dump | `0xFF0000` | 64 KiB |

Preserve the partition layout and OTA capability unless measured evidence establishes a genuine need for changes.

## 6. Completed milestone A1 — Offline startup

Commit description:

`refactor(network): decouple Wi-Fi provisioning from device startup`

The original firmware blocked normal startup until Wi-Fi provisioning completed.

WiFiManager 2.0.17 performs synchronous connection attempts even when its configuration portal is configured for non-blocking operation.

A1 therefore introduced a temporary FreeRTOS provisioning task:

- Task name: `wifi_setup`
- Core: 0
- Priority: 1
- Stack: 8192 bytes

The UI, watchdog, touch processing, offline applications and audio initialization can proceed independently of provisioning.

Existing USB Improv, captive portal, reconnect handling and network-dependent services were retained.

### Outstanding A1 limitations

- The inherited captive portal is an unsecured access point.
- Factory-fresh devices can broadcast that access point indefinitely.
- Configured devices with unavailable networks retain the existing 180-second portal timeout.
- USB Improv processing can be delayed during synchronous WiFiManager operations.
- Failed portal credentials do not have a guaranteed transactional rollback.
- Library-internal asynchronous scans may overlap USB Improv scans.
- Provisioning-task allocation failure disables the captive portal but retains offline operation and USB provisioning.

**The automatic unsecured captive portal is explicitly unacceptable in the shipping firmware. Resolving it is the immediate next task.**

## 7. Completed milestone A2 — Bounded diagnostics

Commit description:

`feat(diagnostics): add bounded system and network logging`

Introduced:

- `firmware/src/core/Diagnostics.h`
- `firmware/src/core/Diagnostics.cpp`

### Implemented logging policy

- Numeric-only typed diagnostic events with fixed format strings.
- Dedicated low-priority serial drain task.
- Logger task stack: 3072 bytes.
- Maximum 48 pending records.
- Compile-time enforced 8192-byte buffer ceiling including buffer metadata.
- Overwrite oldest records when full.
- Count overwritten, suppressed and dropped records.
- Maximum ten ordinary output records per second, plus periodic loss reporting.
- Repeated event types rate-limited to once per second.
- Periodic resource snapshots every 30 seconds.
- Additional snapshots at significant lifecycle events.
- Compile-time verbosity through `PHOSPHOR_DIAG_LEVEL`.
- Default diagnostic level: 4, debug.
- No persistent firmware logging.
- No flash or microSD logging.

The pending-output queue is not a permanent event history.

The logger task stack and RTOS overhead are additional to the buffer budget.

### Instrumented diagnostics

- Firmware version.
- Hardware revision.
- Reset reason.
- Monotonic uptime.
- Current and minimum internal heap.
- Largest free internal memory block.
- Current and minimum free PSRAM.
- Free DMA-capable memory.
- Largest DMA-capable memory block.
- Task stack high-water marks.
- Task allocation failures.
- Wi-Fi association and disconnection events.
- Disconnect reason codes.
- IP acquisition and loss events.
- Provisioning and portal duration.
- Reconnection attempts.
- RSSI.
- Improv scan and connection outcomes.
- Network service initialization.
- Audio initialization and radio state transitions.

Stack task IDs:

1. Main loop.
2. Wi-Fi setup.
3. Audio initialization.
4. Audio output.
5. Radio.
6. Logger.

Phase IDs are defined in `Diagnostics.h`.

### Outstanding A2 validation

- Actual runtime memory consumption.
- Stack high-water measurements and unit verification.
- Slow, disconnected or blocked USB serial receivers.
- Concurrent diagnostic output and binary Improv protocol traffic.
- Long diagnostic record delivery.
- Queue overflow and loss accounting.
- Extended operation under concurrent audio, rendering and networking.
- Broader audit of inherited and third-party diagnostic output.
- Host-side serial capture limits.
- Hard size cap for project-managed compiler logs.

WiFiManager internal scan timing and saved-profile count diagnostics remain deferred until the relevant networking milestones.

The new typed event interface does not accept credentials, and existing Improv SSID logging was removed. However, this does not establish that every inherited or third-party logging path is secret-free.

## 8. Immediate next task — A3 secure captive portal

**Begin implementation of A3. This is a mandatory shipping requirement.**

Suggested commit:

`feat(network): secure captive portal and require explicit activation`

### Approved behavior

| Situation | Required behavior |
|---|---|
| Factory-fresh boot | Normal offline operation; no access point |
| No saved credentials | Normal offline operation |
| Saved network unavailable | Background retries; no access point |
| Connection lost | Background recovery; no automatic portal |
| User requests portal | Start temporary password-protected AP |
| Portal inactive for five minutes | Shut down portal |
| Absolute session lifetime reached | Shut down portal |
| Configuration successful | Shut down portal |
| User cancels | Shut down portal |
| Wi-Fi disabled | Shut down portal |
| Device restarts | Portal disabled |

Five minutes is the approved initial inactivity-timeout target. Select and document a finite absolute session lifetime during implementation.

### Security requirements

- Never automatically broadcast an access point.
- Never fall back to an unsecured portal.
- Generate a strong random per-session access point password.
- Display portal access details and QR code locally on the device.
- Never print portal credentials through diagnostic output.
- Require explicit user activation.
- Ensure arbitrary background requests cannot keep the portal alive indefinitely.
- Shut down AP, captive DNS and portal HTTP services completely.
- Restore normal HTTP service ownership and networking behavior afterward.
- Review configuration endpoints and their exposure.
- Recognize that AP password protection is not equivalent to HTTPS or application-level authentication.

### Implementation guidance

Inspect:

- `firmware/src/core/net.cpp`
- `firmware/src/core/net.h`
- `firmware/src/core/Improv.cpp`
- `firmware/src/core/Improv.h`
- `firmware/src/core/Diagnostics.cpp`
- `firmware/src/core/Diagnostics.h`
- `firmware/firmware.ino`
- Existing Wi-Fi settings UI.
- WiFiManager 2.0.17 implementation.

Trace actual lifecycle and ownership of:

- Startup connection attempts.
- Portal creation and shutdown.
- Wi-Fi driver operations.
- USB Improv.
- BOOT and Settings recovery actions.
- HTTP and captive DNS.
- mDNS.
- NTP.
- Weather and update services.
- Reconnection logic.
- Temporary provisioning-task resources.

Do not simply disable the portal without implementing a working explicit activation and recovery mechanism.

Reuse existing Settings UI infrastructure for activation and cancellation. The comprehensive new Wi-Fi interface and touchscreen keyboard belong to A5.

Integrate sanitized A2 diagnostics for portal activation, shutdown reason, duration, failures and relevant resource snapshots.

Investigate the actual library behavior before making assumptions.

If a small shared architectural prerequisite from A4 is required to implement A3 safely, implement and document it. Do not artificially preserve milestone boundaries at the expense of correctness.

## 9. Approved A4 — Centralized networking and saved profiles

The user has approved comprehensive multi-network support.

### Profile management

Support up to 16 persistent Wi-Fi profiles.

Required functionality:

- Add profiles.
- Edit profiles.
- Delete profiles.
- Set profile priority.
- Per-profile automatic connection.
- Explicit connection selection.
- Disconnect.
- Wi-Fi enable/disable.
- Erase all profiles.
- Persistence across ordinary reboot and OTA updates.

Sixteen profiles are a deliberate product limit, not a hardware limitation.

Example use: home network, phone hotspot, family member's network and travel networks.

### Automatic connection management

- Load saved profiles.
- Scan asynchronously.
- Match available networks against saved profiles.
- Attempt eligible networks in priority order.
- Continue to another eligible profile on failure.
- Remain usable offline when no known network is available.
- Retry with bounded backoff.
- Preserve a functioning connection.
- Do not reconnect or roam solely because a higher-priority or stronger network appears.
- Recover from dropped or persistently unstable connections.
- Use hysteresis to avoid rapid switching.
- Avoid unnecessary battery consumption and audio interruptions.

### Transactional credential management

When adding or editing a network:

1. Stage candidate credentials temporarily.
2. Attempt connection.
3. Validate success.
4. Commit successful credentials to persistent storage.
5. On failure, discard the candidate.
6. Preserve all previously saved profiles.
7. Restore the previous connection where possible.

Define recoverable persistence and power-loss behavior.

### Centralized ownership

One network manager should own Wi-Fi driver operations, scanning, connection attempts, portal lifecycle, retries and connection state.

The touchscreen, captive portal and USB Improv become clients of that shared coordination layer.

Do not introduce multiple competing owners of the Wi-Fi driver.

Isolate credential persistence behind a small profile-store interface.

Verify capacity and write behavior of the existing 20 KiB NVS partition, including other components that use it.

## 10. Credential encryption

The user explicitly prefers hardware-backed NVS encryption.

Candidate approach: ESP32-S3 HMAC-based NVS key derivation using a protected, device-specific eFuse key.

Reference:

https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/nvs_encryption.html

Investigate:

- Compatibility with Arduino ESP32 core 3.3.12.
- Actual precompiled ESP-IDF configuration.
- Available encryption APIs.
- Available eFuse key blocks and purposes.
- Key generation and provisioning.
- Existing NVS initialization.
- Storage capacity.
- Credential migration.
- Factory reset.
- USB recovery.
- OTA compatibility.

Important requirements:

- Unique encryption keys for each device.
- No hardcoded or shared firmware keys.
- No keys stored alongside ciphertext in ordinary flash as a substitute for hardware-backed protection.
- Prevent independent plaintext credential persistence by the ESP32 Wi-Fi driver, WiFiManager and Improv.
- Verify actual storage behavior and migration cleanup.
- No automatic eFuse programming.
- No irreversible hardware provisioning without separate explicit user approval.

Hardware-backed NVS encryption does not by itself protect against malicious replacement firmware. Full flash encryption and secure boot are separate decisions and have not been approved.

Standard NVS may be used temporarily with test credentials during development.

If hardware-backed encryption cannot be validated before shipping, document the limitation and obtain an explicit release decision. Do not silently downgrade protection or claim credentials are encrypted when they are not.

Encryption investigation may proceed alongside A3 and A4.

## 11. Approved A5 — Touchscreen Wi-Fi management

Implement a dedicated Wi-Fi settings screen and a dedicated saved-network management screen.

### Wi-Fi settings

- Current connection and status.
- Signal strength.
- Saved networks.
- Add network.
- Disconnect.
- Wi-Fi enable/disable.
- Explicit secure portal activation.

### Saved networks

- Up to 16 profiles.
- Connection and availability status.
- Edit.
- Delete.
- Priority.
- Automatic connection controls.

### Network setup

- Asynchronous network scanning.
- SSID selection.
- Compact touchscreen password keyboard.
- Lowercase and uppercase characters.
- Numbers and punctuation.
- Password visibility toggle.
- Connection progress.
- Clear error feedback.
- Manual hidden SSID entry if practical.

Reuse the native U8g2 rendering, themes, touch handling and existing application lifecycle.

Do not introduce LVGL or another UI framework.

Normal setup must not require another device.

Retain the secure captive portal and USB Improv as alternative provisioning and recovery methods.

## 12. B — Local MP3 player

High priority after Wi-Fi integration.

The existing firmware already includes an audio engine, MP3/AAC decoding and audio visualizations.

Reuse these components.

### B1 — microSD integration

- Verify exact V2 SDMMC pin assignments against manufacturer documentation and example code.
- Mount the microSD card.
- Handle missing and removed cards gracefully.
- Avoid unbounded filesystem indexing.

### B2 — Local playback

Reuse the existing vendored ESP32-audioI2S engine.

Relevant capabilities previously identified:

- `connecttoFS()`
- `pauseResume()`
- `isRunning()`
- `getAudioFileDuration()`
- `getAudioCurrentTime()`
- ID3 events.
- End-of-file events.

Verify exact signatures in the current repository.

Required functionality:

- Browse MP3 files.
- Select and play.
- Pause/resume.
- Previous/next.
- Volume.
- Track title or filename.
- Progress and duration.
- Fully offline operation.
- Graceful failure handling.

Do not introduce a second decoder or duplicate audio buffers.

Coordinate speaker ownership, I2S and playback-task lifecycle with the existing internet radio implementation.

Radio reconnection logic must not treat paused music or end-of-file as failed internet streams.

### B3 — Player interface

Preferred design: retro Hi-Fi receiver or VFD-inspired interface.

Reuse existing theme infrastructure and audio-driven spectrum visualization.

Optional features if resources and schedule permit:

- ID3 artist/album.
- Folder navigation.
- Shuffle/repeat.
- Background playback.
- Playback queue.
- Resume playback position.

Prioritize reliable playback over visual embellishments.

The speaker is mono.

## 13. C — Appointment management

Medium priority.

Must not delay Christmas shipping.

Reuse existing LittleFS, browser configuration, RTC and NTP infrastructure.

Required functionality:

- Add, edit and delete appointments.
- Bounded persistent appointment storage.
- Validated input and recoverable writes.
- Chronological sorting.
- Title, date and time display.
- Persistence across restarts.
- Offline operation after configuration.

Browser-based appointment creation is acceptable. Touchscreen entry is optional.

Investigate timezone and daylight saving time handling. Future appointments must not silently shift by an hour at DST transitions.

Review local-network privacy and authentication before exposing appointment data.

Do not depend on microSD presence, cloud services or subscriptions.

Defer recurrence, external calendar synchronization and advanced reminders.

## 14. Logging and security rules

These requirements apply throughout all subsequent development.

**Never log credentials or encryption secrets, at any severity.**

This includes:

- Wi-Fi passwords.
- PSKs.
- Portal passphrases.
- Encryption keys.
- Credential payloads.
- Authentication tokens.
- Private appointment data.

Do not dump credential-bearing buffers.

Review inherited logs and third-party debugging paths before shipping.

Avoid unnecessary SSID, BSSID and IP disclosure. Prefer profile indices and sanitized event codes.

No unbounded log accumulation.

No persistent firmware logging by default.

Any future persistent logging requires explicit approval, a hard total size limit, bounded rotation and oldest-first deletion.

Do not compromise UI responsiveness or audio operation because a logging sink is slow or unavailable.

Preserve the A2 bounded logging architecture.

## 15. Physical validation after hardware delivery

Do not require an initial separate flashing cycle with unmodified upstream firmware.

Test the prepared customized firmware first. Keep upstream firmware available as a diagnostic fallback.

Validate:

- Hardware revision detection.
- Display and backlight.
- Touchscreen.
- RTC and NTP.
- Battery monitoring and charging.
- Audio output.
- USB flashing.
- OTA updates.
- Configuration preservation across OTA.
- Factory-fresh offline startup.
- Unavailable saved networks.
- Secure portal activation and shutdown.
- Portal password protection.
- Timeout, cancellation and successful configuration.
- Incorrect credentials and rollback.
- Profile persistence and deletion.
- Connection recovery and retry behavior.
- Stable connection retention.
- USB Improv.
- microSD insertion/removal.
- Invalid audio files.
- Extended playback.
- Application transitions.
- Concurrent networking, rendering and audio.

Collect actual runtime diagnostics:

- Free and minimum internal heap.
- Largest internal free block.
- Free and minimum PSRAM.
- Free DMA-capable memory.
- Largest DMA-capable block.
- Provisioning/network task stack high-water marks.
- Audio task stack high-water marks.
- Logger task stack high-water marks.
- Task allocation failures.
- Uptime and reset reasons.

Measure before, during and after provisioning, scans, connection attempts, playback and task cleanup.

Validate log overflow, rate limiting, dropped-record accounting, USB backpressure and concurrent Improv frames.

Use test credentials to audit diagnostic output and persistent storage.

Do not invent runtime measurements.

## 16. Current roadmap

| Milestone | Scope | Status |
|---|---|---|
| A1 | Offline startup | Compiled, documented and pushed |
| A2 | Bounded system/network diagnostics | Compiled, documented and pushed |
| A3 | Secure on-demand captive portal | Immediate next task |
| A4 | Central network manager and persistent profiles | Approved |
| A5 | Touchscreen Wi-Fi management | Approved |
| B1 | microSD integration | Planned |
| B2 | Local MP3 playback | Planned |
| B3 | Retro Hi-Fi player interface | Planned |
| C1 | Appointment persistence/browser management | Planned |
| C2 | Appointment display | Planned |

Physical validation remains pending for all milestones.

Milestones are isolated, meaningful Git commits, not mandatory separate firmware flashing cycles.

## 17. Development principles

- Preserve existing Phosphor functionality.
- Reuse the existing architecture.
- Keep changes modular, reversible and independently testable.
- Avoid unnecessary dependencies.
- Avoid blocking rendering and touchscreen interaction.
- Preserve the OTA partition layout.
- Handle failures gracefully.
- Support offline operation wherever practical.
- Use one shared firmware build for all three devices.
- Respect GPL-3.0 and applicable dependency licenses.
- Keep personal recipient information out of public repository documentation.
- Prevent upstream OTA releases from silently replacing customized firmware.
- Distinguish source findings, compilation results, estimates and physical validation.
- Investigate technical uncertainties using actual source files and primary documentation before asking the user to resolve them.
- Update the development notes as decisions and measurements are established.

## 18. Working method and definition of completion

This is important.

The user wants practical development progress and complete, usable deliverables, not repeated planning or partially finished implementation reports.

A development milestone follows this workflow:

1. Inspect the current repository and relevant development notes.
2. Identify the actual implementation requirements and dependencies.
3. Explain material architectural decisions and potential regressions.
4. Implement the necessary changes.
5. Review the complete implementation.
6. Verify patch applicability against the correct source baseline.
7. Run whitespace and integrity checks.
8. Deliver a usable Git patch and preferably a ZIP containing complete modified files with their directory structure preserved.
9. Include updated development notes.
10. Provide exact PowerShell application and build commands.
11. The user compiles locally and supplies the output.
12. Compare measured resource utilization against the preceding milestone.
13. Resolve compilation failures if any.
14. Provide exact Git staging and commit commands.
15. Update development notes with actual compilation results and outstanding physical validation.
16. The user commits and pushes.

A milestone is complete at the pre-hardware development level when it is implemented, reviewed, successfully compiled, documented, committed and pushed.

Physical validation is a separate subsequent gate.

Do not stop after implementing changes without delivering the patch or modified files. Do not describe an undelivered working copy as meaningful milestone completion.

If another component must be addressed to finish a milestone correctly, address it and document the reason rather than leaving the user with an incomplete deliverable.

Do not claim compilation or hardware validation that has not occurred.

The user will handle local compilation and Git pushes.

## 19. Begin the next session

Read the supplied repository and current `docs/DEVNOTES_Phosphor.md`.

Verify the actual current branch and HEAD.

Then proceed directly with:

**A3 — Secure, explicitly activated, password-protected captive portal with bounded lifetime and complete cleanup.**

Integrate the existing A2 diagnostic infrastructure and preserve offline startup, USB Improv and existing network-dependent services.

There is no need to repeat the initial project audit.

We have a successfully compiled, documented and pushed A2 checkpoint. Continue development from there.