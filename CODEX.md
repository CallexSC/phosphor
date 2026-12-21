# Phosphor — Codex execution contract

**Approved project direction:** 2026-12-13  
**Target:** Waveshare ESP32-S3-Touch-LCD-3.49 V2, Case A  
**Branch:** `christmas-2026`

## HARDWARE BASELINE

Confirmed hardware baseline
- ESP32-S3, revision 0.2
- 16 MiB flash
- 8 MiB PSRAM
- OPI PSRAM configuration
- 640 × 172 touchscreen
- ES8311 audio codec
- Mono speaker, microSD and RTC

## 1. Mission and source of truth

Implement the approved custom Phosphor firmware for three Christmas gifts using one firmware image with independent runtime configuration. Prioritize secure, reliable offline operation and Wi-Fi management, then the MD-349 local audio player, then appointments if time permits. The device requiring international shipment takes priority; appointments must not delay shipping. Preserve all existing working Phosphor functionality, GPL-3.0 attribution and license obligations.

Read these documents in full at session start, before each milestone, after interruption/context compaction (before further edits), and before declaring a milestone complete:

1. Root `AGENTS.md` and `CODEX.md`.
2. `docs/DEVNOTES_Phosphor.md` — living implementation record and actual measurements.
3. `docs/HANDOFF_PROMPT_A3.md` — detailed approved functional requirements (original supplied filename may be `HANDOFF_PROPMPT_A3.md`).

Use the actual checkout and installed pinned SDK/library source to establish implementation facts. This contract supersedes the older handoff's patch/ZIP delivery, user-only compilation and commit workflow, and adds the newer security, storage and player requirements below. Otherwise retain all approved functional requirements and physical validation checklists. Newer explicit user decisions override older project documents. Do not treat a historical implementation description as proof of current source behavior. If required documentation is missing, locate it in the repository or supplied workspace; do not invent its contents. Escalate unresolved material conflicts. Never independently weaken or edit this contract or AGENTS.md.

## 2. Current checkpoint and environment

A1 offline startup and A2 bounded diagnostics are implemented, compiled, documented and pushed by the user. Physical validation remains pending. Begin A3 without repeating the initial feasibility audit or redundant baseline compilation. Confirm the actual branch, HEAD, status, remotes and relevant diffs first; the last build identifier `v2.0.3-4-g1daca11` is a pre-commit identifier, not the current HEAD. Check apparent line-ending-only changes before editing. Expected checkout on Windows is under the user's repos directory; use the actual supplied workspace.

Use native Windows PowerShell 5.1, Arduino CLI 1.6.0, ESP32 Arduino core 3.3.12, Python 3.14.6, esptool 5.7.0, U8g2 2.36.18, WiFiManager 2.0.17, SensorLib 0.3.1, vendored ESP32-audioI2S 3.4.4 and existing QRCode library. Verify installed versions without upgrading them. Preserve upstream `build.sh`, existing `build.ps1`, flags, board revision detection and partition layout. Normal build:

```powershell
.\build.ps1 -SkipLibraryInstall
```

If needed use process-scoped PowerShell execution-policy bypass only; do not change persistent policy. Use `python -m esptool` where applicable, but do not deploy firmware. Do not assume Bash, WSL or Linux is installed.

Preserve FQBN `esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc`, the actual custom partition CSV, `BOARD_TOUCH349`, `AUDIO_NO_FLAC`, `AUDIO_NO_OPUS`, `AUDIO_NO_VORBIS`, and existing version derivation. Expected build outputs: `build/firmware.ino.bin`, `build/phosphor-full.bin`, `build/assets.bin`. Assets are separate at `0x910000`. Verify actual generated sizes and successful packaging.

## 3. Authority and repository safeguards

Authorized: inspect project, SDK and dependencies; consult primary technical documentation; edit relevant project files; run bounded host-side tests and static checks; compile at milestone boundaries; update DEVNOTES; stage explicit reviewed paths and create isolated local milestone commits.

Forbidden without separate explicit user approval: push to any remote (pushes are exclusively user-operated); pull/merge/rebase or rewrite history; destructive reset/clean; overwrite or discard user changes; change branches unexpectedly; modify global configuration or install/upgrade tools/dependencies; alter partition layout; flash hardware or deploy OTA; burn eFuses, enable secure boot or full flash encryption, or perform irreversible provisioning. Never bypass these rules through scripts, aliases, hooks, external services or delegated processes. Do not broaden network or filesystem permissions to work around restrictions.

Inspect initial changes; leave unrelated files, staged changes and untracked data intact. If they conflict with the milestone or cannot be safely excluded from its commit, stop and request resolution. Avoid repository-wide formatting or line-ending normalization. Stage only reviewed milestone paths; inspect staged diff before commit. No secrets, private recipient data, generated binaries, logs or temporary files in commits. Keep personal information out of public source and documentation. Do not automatically publish or upload repository content, crash data or logs. Local commits do not imply remote publication.

## 4. Autonomous milestone procedure

Proceed through the approved sequence without requesting approval for routine implementation choices. For each milestone:

1. Reread mandatory documents and inspect actual HEAD, status and relevant source/library implementation. Identify dependencies, acceptance criteria and failure paths. Do not redo unrelated completed audits.
2. Choose a minimal integrated architecture; briefly record consequential decisions and expected resource costs. If a small later-stage prerequisite is necessary for correctness, implement it now and document why; do not duplicate it later.
3. Implement the whole milestone, including UI/recovery behavior where required, bounded resources, error handling and diagnostics. No placeholders, mocked production functionality or silently disabled features.
4. Review the complete diff, ownership/lifecycle, concurrency, secret handling, persistence, regressions and resource consumption. Run available lightweight host tests/static checks and `git diff --check`. Do not modify tests merely to conceal defects.
5. Run exactly one normal development build after the stage implementation and source review. No speculative mid-stage builds, no redundant baseline builds, no parallel firmware builds, and no forced clean builds unless justified. On failure, inspect logs, fix root causes, and perform targeted rebuilds until successful or genuinely blocked. Do not interrupt a normally progressing compiler solely because it is quiet; prior builds took about ten minutes. Do not rerun an already successful build merely for a changed documentation file or commit hash.
6. Record actual sketch size, binary size, OTA headroom, static RAM, asset size, build durations, warnings, and deltas from preceding milestone. Verify generated outputs. Record source-estimated dynamic allocations separately from measured values.
7. Investigate soft-budget breaches, hard-limit failures, or security regressions before proceeding. Update DEVNOTES with implementation, files, decisions, test results, remaining risks, physical validation checklist and next stage.
8. Recheck diff and staged paths, commit locally with a meaningful milestone commit message. Confirm actual commit and clean milestone state without discarding unrelated changes. Record local commit status in the session summary; do not invent or self-reference a commit hash in its own committed documentation. Never push.
9. Continue to the next approved stage if source/compile gates pass and no genuine blocker remains. Do not stop simply because hardware tests are pending. Keep optional appointment work subordinate to the shipping build.

If interrupted, preserve current changes and document incomplete work and the next action whenever possible. On resumption verify HEAD/status and reconcile actual work against DEVNOTES before editing. Do not repeat completed stages. Avoid excessive narration, repeated full repository audits or unnecessary tool output; prioritize correctness over token savings.

## 5. Resource budget and embedded design

Target hardware: 16 MiB flash, 8 MiB PSRAM, 640 × 172 touch display, ESP32-S3, microSD, RTC, ES8311 codec and mono speaker. All application code and required assets must fit internal flash; microSD is optional media storage, not a prerequisite for core firmware operation. Preserve two 4.5 MiB OTA slots, existing assets and writable filesystem. Spare memory is intentional headroom for future screensavers, games, pets and clock faces.

| Resource | A2 baseline | Soft review threshold | Hard nominal capacity |
|---|---:|---:|---:|
| Actual application binary / OTA slot | 2,207,040 B | 80% (3,774,873 B, rounded down) | 4,718,592 B |
| Compiler static RAM | 122,672 B | 65% (212,992 B) | 327,680 B compiler-reported limit |
| Assets | 932,532 B | 80% (5,033,164 B, rounded down) | 6,291,456 B |
| NVS | Not measured | 80% nominal (16,384 B) | 20,480 B |
| Writable filesystem | Not measured | 80% nominal (734,003 B, rounded down) | 917,504 B |

A2 compiler sketch: 2,206,898 B; compiler-reported remaining static RAM: 205,008 B; asset pack: 76 items; application remaining: 2,511,552 B; compilation 589.27 s; total build 591.47 s. NVS/filesystem thresholds are conservative review guardrails, not usable payload capacities; account for metadata, fragmentation, transactional copies, garbage collection and other consumers. Runtime internal heap, PSRAM, DMA memory and stack use remain unmeasured. Never treat compiler RAM remainder as runtime heap, or free asset space as executable space.

Below soft limits still minimize footprint. At a soft threshold investigate, optimize and document; escalate if material headroom cannot be preserved. Hard capacity breach fails the stage. Insufficient measured runtime headroom blocks release regardless of build success. Do not remove functionality or security or repartition merely to meet targets.

Use bounded data structures, queues, inputs, scans, filesystem browsing and persistent stores. Minimize allocation churn and long-lived internal RAM use. Use PSRAM where appropriate, respecting capability, DMA, timing and SDK constraints. Reuse large buffers and existing tasks, avoid competing resource owners, size stacks deliberately and avoid aggressive polling, unnecessary wakeups or blocking UI/audio. Maintain an allocation inventory including task stacks, buffers, transient peaks, ownership and cleanup. Add sanitized diagnostics for current/minimum/largest internal heap, PSRAM, current/largest DMA heap, per-task stack high-water marks and allocation failures. Derive runtime safety margins from actual measured workloads and allocation needs after hardware arrives; do not invent measurements or claim thresholds guarantee safety.

## 6. Security and privacy — hard requirements

Security is an acceptance criterion, not optional cleanup. No plaintext credentials or other secrets in logs, dumps, repository, build artifacts, telemetry, crash reports, diagnostic endpoints or persistent unintended storage. Includes development firmware and test credentials. Preserve A2 typed numeric diagnostics, fixed formats, bounded nonpersistent queue (48 records, 8 KiB ceiling including metadata), rate limiting, loss accounting and nonblocking producers. Audit inherited/third-party debug output, USB Improv framing/backpressure, host capture and compiler log bounds; do not log raw protocol payloads or private appointments. Minimize SSID/BSSID/IP disclosure. Do not add persistent logging without approval. Use disposable test data only.

### Crash handling

The existing 64 KiB core-dump partition at `0xFF0000` does not prove dumps are active or protected. Inspect actual pinned precompiled ESP-IDF configuration, panic paths, flash/UART dumps and available controls. Disable memory-bearing dumps in development and release unless confidentiality can genuinely be guaranteed. Prefer disabling full dumps; retain sanitized reset reasons and A2 diagnostics. Investigate safe cleanup of previously captured dumps without altering layout, and document a bounded safe procedure for hardware validation. No automatic dump uploads or raw memory capture. Minimize plaintext lifetime/copies and use supported non-elidable clearing of owned temporary secret buffers, including failure/cancel paths; do not claim this clears all SDK copies. Never rely on NVS encryption to protect a separate dump partition. No unapproved SDK replacement, flash encryption or irreversible operations. If the pinned SDK cannot meet the dump policy, document the exact blocker, do not claim protection, and escalate before any credential-bearing hardware tests or release. Continue independent safe source work where possible.

### Credential persistence

Investigate device-specific hardware-backed NVS encryption using ESP32-S3 HMAC/eFuse key derivation and actual Arduino core/ESP-IDF capabilities, alongside A3/A4. Verify supported APIs, SDK configuration, available eFuse purposes, NVS initialization/capacity, key provisioning, migration, deletion, power loss, reset, USB/OTA recovery and plaintext duplicate prevention. Unique device keys; no shared/hardcoded keys or ordinary-flash key stored next to ciphertext as a substitute. Prevent independent plaintext persistence by Wi-Fi driver, WiFiManager and Improv; investigate RAM-only driver configuration and legacy cleanup. Temporary standard NVS with disposable test credentials is permitted only as documented development backend, never silently represented as protected. Hardware-backed NVS alone does not defend against malicious replacement firmware. Full flash encryption/secure boot are separate unapproved decisions. Never burn eFuses automatically. If encryption cannot be validated, obtain explicit user release decision; no silent downgrade. The no-plaintext-dump policy remains mandatory.

Validate untrusted input and bound all parsing/storage; review local HTTP interface access scope, authentication, credential transport and appointment privacy. Prevent upstream OTA from silently replacing the customized firmware. Do not weaken recovery or existing networking to satisfy a narrow security check.

## 7. Roadmap and stage acceptance criteria

Full detailed requirements remain in the handoff and DEVNOTES. The following is the implementation order and latest approved additions.

### A1 / A2 — completed, preserve

Offline startup, existing USB Improv and network services, bounded diagnostics. Do not repeat. Resolve inherited open automatic captive portal in A3. Preserve diagnostic integration, including safe task-handle lifecycle and secret exclusion.

### A3 — secure on-demand portal (mandatory shipping gate)

Factory-fresh/missing/unavailable credentials and connection loss: normal offline startup and bounded background recovery, never automatic AP. Explicit Wi-Fi settings activation/recovery and cancellation using existing UI. Generate strong random per-session password with suitable SDK entropy; show details and QR locally only. Never fall back to open AP. Enforce five-minute meaningful inactivity timeout and a finite documented absolute lifetime; incidental requests cannot keep it alive forever. Bound synchronous library operations so they cannot defeat cleanup. Stop AP, captive DNS and portal HTTP on timeout, success, cancel, Wi-Fi disable or restart; restore normal HTTP ownership and services. Review access scope and endpoints; AP password is not HTTPS or app authentication. Preserve USB Improv, BOOT/Settings recovery, mDNS, NTP, weather/update and reconnect behavior. Serialize Wi-Fi operations and avoid scan races; introduce necessary A4 ownership prerequisites if required. Sanitize activation, failure, shutdown reason/duration and memory snapshots. No disabling the portal without a working explicit alternative. Investigate core-dump security immediately as part of this stage.

Suggested commit: `feat(network): secure captive portal and require explicit activation`.

### A4 — centralized network manager and saved profiles

One owner of driver operations, scans, retries, portal and connection state; touchscreen, portal and Improv are clients. Up to 16 persistent profiles: add/edit/delete, priority, per-profile auto-connect, explicit selection, disconnect, enable/disable, erase-all, reboot/OTA persistence. Asynchronous scans, priority-ordered eligible candidates, bounded retry/backoff, failure fallback, stable connection retention, hysteresis, offline usability, limited battery/audio impact. Explicit disconnect/disable must not be immediately undone by automatic recovery; document state semantics. Stage candidate credentials, validate successful connection (do not require public internet for a valid local network), commit only on success, discard failed candidate and preserve profiles/restore previous connection where possible. Define recoverable writes, migration and power-loss behavior. Isolate profile storage interface, verify NVS capacity including other users, prevent duplicate plaintext storage. Integrate encryption investigation and sanitized profile/scan diagnostics. Preserve protocol and service compatibility.

### A5 — touchscreen Wi-Fi management

Dedicated Wi-Fi settings and saved-network screens: connection state, RSSI, up to 16 profiles with status and all A4 operations, add network, disconnect, enable/disable and explicit secure portal. Async discovery, SSID selection, compact landscape keyboard with upper/lowercase, numbers, punctuation, password visibility toggle, progress and actionable errors; hidden SSID entry if practical. Reuse U8g2/theme/touch lifecycle; no LVGL or second UI framework. No external device required for normal setup; retain portal and Improv recovery. Validate actual usability later.

### B1 — microSD integration and lifecycle

Verify exact V2 SDMMC pins and presence-detection capability against manufacturer resources/examples and actual board source. Use one lightweight shared storage owner. Attempt detection/mount at device startup without blocking normal UI; missing media is normal. On player initialization, use valid known card status or attempt detection/mount when unavailable or stale. Support card insertion after boot and explicit remount. If hardware card-detect exists, use efficient handling; otherwise use bounded mount/probe/error-based detection and user retry, not aggressive polling. During playback/browsing, removal or I/O failure must stop reads safely, coordinate audio shutdown, invalidate file handles/listings and release resources without races or crashing. Do not format cards automatically or perform unnecessary writes. Bound directory browsing and path handling; no unbounded whole-card index. Distinguish no card, mount/card error and no playable tracks as reliably as hardware permits; do not pretend hardware can distinguish cases it cannot. Test all cases physically later.

### B2 — MD-349 local playback

Reuse the single existing vendored ESP32-audioI2S engine, codec/I2S, buffers, audio task and visualization. Verify actual local-file API signatures and supported codecs/containers. Mandatory MP3; include AAC (.aac), AAC in M4A (.m4a) and WAV (.wav) only when supported by the already compiled engine with negligible additional resource cost. M4A is a container, WAV may contain unsupported encodings; do not advertise every variant. Keep FLAC, Opus and Vorbis disabled; no new decoders, codec flag changes, software EQ or hi-fi processing. Reject unsupported/DRM/corrupt files gracefully. Browse/select/play, pause/resume, previous/next, volume, track title or filename, progress/duration; entirely offline. Coordinate shared speaker/I2S ownership and application transitions with internet radio; pause, EOF, removal and invalid local files must not trigger radio reconnect logic. Reuse existing ID3/EOF facilities if useful. Optional folder navigation, repeat/shuffle, background playback and resume only if reliable and resource-cheap; do not delay core functionality.

### B3 — MD-349 retro interface and recovery UX

Name: **MD-349**. Branding: `PHOSPHOR` / `MD-349` / `DIGITAL AUDIO SYSTEM`; no format-specific fixed subtitle, Sony marks or claims of stereo/hi-fi capability. Retro VFD/Hi-Fi aesthetic using existing themes, touch and spectrum rendering (amber, turquoise or phosphor-green according to theme). Mono output; no fabricated stereo measurements. Show actual format/bitrate/sample rate if already exposed with negligible cost. Prioritize readability and reliable controls.

When media absent display tappable `NO CARD` (with retry hint if useful). When removed during browsing or playback, safely stop/invalidate and show appropriate missing/error state. Tapping `NO CARD` opens `Restart MP3 player?` with `Yes` and `No`. Yes safely reinitializes only MD-349 and its relevant SD resources, retries detection/mount and refreshes the browser; no device reboot, Wi-Fi interruption or unrelated app restart. No dismisses without changes. Provide distinct `CARD ERROR` and `NO TRACKS` states and a sensible retry path. No surprise auto-play on remount. Implement foundational lifecycle in B1/B2 as needed; finish UI in B3. Preserve future app/asset headroom.

### C1 — appointments: persistence and browser CRUD

Secondary; must not delay shipment. Reuse existing HTTP/settings, RTC/NTP and writable filesystem infrastructure; verify actual filesystem implementation. Bounded persistent store, add/edit/delete, validated inputs, chronological sorting, recoverable writes, reboot persistence, local-network authentication/privacy review. Offline after configuration; no cloud, subscriptions or SD dependency. Browser entry acceptable. Investigate timezone/DST so future appointments do not silently shift an hour. No private records in diagnostics. Defer recurrence, external calendar sync and advanced reminders.

### C2 — appointment display

Show upcoming titles, dates and times, chronological and usable offline, using existing UI/theme/lifecycle. Handle unset RTC/time validity and errors clearly. Touchscreen entry optional. Preserve privacy, resource limits and all earlier functionality. Do not delay shipping for C1/C2; keep a stable Wi-Fi/MD-349 checkpoint usable without them. Never publish or deploy an unvalidated release.

## 8. Hardware availability and physical validation

Hardware is expected Tuesday **2026-12-15** or Wednesday **2026-12-16**. Dates are estimates, not confirmation. Physical tests are unavailable until the user explicitly confirms devices have arrived and authorizes deployment. Before then continue approved source development, source review, host tests, compilation and local commits; do not fabricate runtime data, emulate results as physical evidence or wait for delivery unnecessarily. If hardware is essential to a particular decision, record the blocker and continue independent safe work.

Prepare a consolidated physical test procedure from the handoff and DEVNOTES, minimizing flashing cycles. Test the prepared custom firmware first; keep upstream as a diagnostic fallback only. Do not flash each milestone separately just because each requires a build. On explicit authorization validate revision detection, display/backlight/touch, RTC/NTP, battery/charging, USB flashing, OTA and config retention, offline fresh boot, unavailable profiles, portal security/timeouts/cleanup, wrong-password rollback, persistence/reset/deletion, connection retention/recovery, Improv, network services, SD insertion/removal/retry, supported/invalid files, long playback, app transitions, appointment privacy/time behavior where implemented, and all prior physical test items.

Stress concurrent local playback, visualization, touch, scans, reconnects, diagnostics and RTC/appointments. Repeatedly transition apps, activate/cancel portal, remove/reinsert media and disconnect/reconnect networks. Measure free/minimum/largest internal heap, free/minimum PSRAM, DMA free/largest, task stack high-water (verify units), allocation failures, uptime/reset causes and recovery after cleanup. Check fragmentation/leaks, slow/disconnected serial receivers, queue loss/rate accounting, Improv frame integrity, UI/audio responsiveness and battery effects. Use test credentials; verify persistent storage and crash-output protection before credential-bearing tests. No unsafe deliberate crash or destructive provisioning without authorization. Derive and document runtime acceptance margins based on actual worst-case workloads.

## 9. Documentation, escalation and completion

DEVNOTES must remain a useful handoff. Record implementation and modified files, rationale, acceptance checks, build command and results, size deltas, dynamic allocation inventory/estimates, security findings, known limitations, pending physical tests and next stage. Mark local commits versus user-confirmed remote pushes accurately. Use sanitized evidence; no invented metrics or test results. Preserve historical A1/A2 measurements and outstanding tests until resolved. If needed update documentation during a stage to make resumption safe.

Escalate conflicting user changes, unresolvable material architecture conflicts, security requirements that cannot be met, required dependencies/toolchain/partition changes, irreversible operations, resource headroom problems, repeated unresolved build failures, or hardware-dependent decisions that cannot safely be made from source. Investigate actual source and primary documentation first. Do not request approval for routine implementation choices. Clearly state blocker, evidence, options and independent work that can continue. Never silently reduce scope or protections.

A stage is source/compile complete only when fully implemented, reviewed, statically checked, successfully built, within applicable resource/security gates, documented and locally committed. Physical tests are separately pending until performed. A local commit is not a push; a successful build is not hardware validation or release readiness. Release requires actual physical validation, functional correctness under concurrency, security including no plaintext dumps, adequate runtime headroom, recovery behavior and explicit user release decision for any allowed encryption limitation. No agent-initiated shipment, push or deployment.
