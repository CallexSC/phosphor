# Phosphor — On-Wavy Implementation Plan

**Date:** 21 December 2026

**Baseline:** v2.0.3-71-g9dd16f7; Round 5 development firmware physically accepted (28/28 checks). Protected hardware qualification remains outstanding. Hardware baseline: The Waveshare ESP32-S3 Touch LCD 3.49 has 8 MiB PSRAM. The existing OPI PSRAM configuration is intentional and correct.

Confirmed hardware baseline
- ESP32-S3, revision 0.2
- 16 MiB flash
- 8 MiB PSRAM
- OPI PSRAM configuration
- 640 × 172 touchscreen
- ES8311 audio codec
- Mono speaker, microSD and RTC

## Execution order

| Order | Round | Focus |
|---:|---|---|
| 1 | 6 | Navigation and everyday usability |
| 2 | 11 | Hackers startup personalization |
| 3 | 12 | Diagnostics and physical acceptance corrections |
| 4 | 13 | Display, access control and alarm correction |
| 5 | 8 | MD-349 usability |
| 6 | 9A | Agenda readability and navigation |
| 8 | 10 | Radio personalization, CAT and memory diagnostics |
| 8 | 10 | Radio personalization and CAT |
| 9 | 7 | Battery and power management |
| 10 | Consolidated physical acceptance | All pending checks and retests |
| 11 | Golden master qualification | Separate approval required |
Round 9B passed independent review and limited physical acceptance. Round 10 visual approval, implementation and build checks are complete. Physical verification remains open. Round 7A investigation is recorded below. Round 7B status follows in the battery section.
The operator authorized Round 9A without an intermediate flash. Carry physical checks forward unless a genuine hardware dependency, significant regression or unresolved feasibility issue requires earlier testing. Round 9A review passed with findings. Stop after Round 9B for independent review.
R9.4–R9.9 implemented in bca5a95 and 5833ce3. Corrected development c498393 accepted with limitations. See [operator results and deferred checks](ROUND9B_ACCEPTANCE.md) and DEVNOTES §§62–68. R9B-F02/F04 closed, F03/F05 deferred. Alarm scheduling remains open.
Round numbers are retained for traceability. Completion of all rounds before Christmas is not mandatory.

## Lab Round 6 — Navigation and everyday usability

| ID | Task |
|---|---|
| R6.1 | Change About screen GitHub destination to https://github.com/CallexSC/phosphor |
| R6.2 | Audit distribution links; preserve Melih's upstream attribution and license notices |
| R6.3 | Bottom-edge upward swipe to open Settings |
| R6.4 | Top-edge downward swipe to return to the previous page when Settings was shortcut-opened |
| R6.5 | Context-aware gesture restrictions |
| R6.6 | Audit BOOT button assignments and recovery functions |
| R6.7 | Manual screensaver activation and touch lock, conditional on safe button availability |
| R6.8 | Remove the middle KIDD DIGITAL AUDIO SYSTEM startup screen; retain scan and deck presentations |

### Acceptance requirements

- Preserve ordinary Settings navigation when entered normally.
- Shortcut-opened Settings restores the exact previous page and relevant state, without restarting playback or unnecessarily reinitializing applications.
- Disable shortcut during running games, automatic or manually locked screensaver mode, startup, Settings itself and modal/password entry. Regular navigation to a screensaver presentation does not count as screensaver mode.
- Gesture ownership must prevent accidental volume changes; preserve both players' existing volume controls. Abandon the shortcut if reliable coexistence cannot be achieved.
- Downward dismissal starts at the top edge and respects unsaved edits.
- Audit BOOT short/long presses and recovery functions before assigning a lock action. Preserve PWR shutdown and recovery functionality.
- Manual lock reuses configured screensaver selection and rotation, preserves gyro interaction, audio and alarms, prevents accidental navigation, and supports deliberate swipe-to-unlock. Restore the previous page on unlock. No separate media lock screen or PIN in this round.

## Lab Round 11 — Startup personalization

| ID | Task |
|---|---|
| R11.1 | Inspect https://github.com/mainframed/Hackers-Plymouth assets and licensing |
| R11.2 | Identify suitable startup presentations |
| R11.3 | Assess adaptation to 640 × 172 without distortion |
| R11.4 | Produce visual previews for approval |
| R11.5 | Assess animation, asset storage and runtime costs |
| R11.6 | Implement approved presentations |
| R11.7 | Update startup selection and preview |
| R11.8 | Verify startup interruption and timing behaviour |

**Decision:** Retain CLASSIC (default), PHOSPHOR SYSTEM, KIDD MD-349 and the existing NONE opt-out. Add CRASH OVERRIDE and CEREAL KILLER using the approved 640 × 172 4-bit GIFs. Preserve stored values, cancellation, preview and first-render timing.

**Corrective checkpoint:** Visual approval complete. Keep dd2f542 as the RLE reference. R11-F01–F05 at 193208b passed host and both build checks. The adaptive LZW pack uses 1,275,184 bytes (20.27%), recovering 2,666,754 bytes. Both movies share a metadata-driven player and use one transient 20 KiB dictionary in the confirmed 8 MiB PSRAM configuration. Full validation precedes selection and playback. Unchanged movie frames skip redundant transfers. Wavy02 passed primary visual and playback checks on both corrected movies. Extended memory recovery remains open. Keep artwork local pending redistribution clearance. See DEVNOTES §51 and ROUND11_ACCEPTANCE.md.

## Lab Round 12 — Diagnostics and physical acceptance corrections

Wavy02 confirmed the Round 6 Settings shortcuts, including during radio and MD-349 playback. Volume gestures coexist with some familiarization. The URL was small, BOOT taps sometimes appeared lost and longer presses could show an off-style Turkish brightness scale in English. The wrong KIDD stages survived. R12 supersedes R6.8 and the earlier KIDD retention decision. Retire that startup only. A future original retro cyberpunk pirate replacement remains separate backlog.

- R12.1–7 cover System → Diagnostics, CPU, internal heap, PSRAM, storage, system and session decoder counters.
- R12.8–12 cover BOOT debounce, localized themed brightness, GitHub legibility and compatibility mapping to Classic.
- R12.13 requires regression, dual-build and artifact verification plus [Wavy02 acceptance](ROUND12_ACCEPTANCE.md). Record results in DEVNOTES §52. Preserve the local artwork restriction.

Round 12 corrections retire BOOT reset and cache storage statistics. Independent Round 13 covers display and access control. See DEVNOTES for progress. The updated execution order above supersedes the intermediate hardware gate.

Round 12 corrections reached host checkpoint 54abe22. See DEVNOTES §§53–55.

## Lab Round 13 — Display and Access Control

Source 6d940e1 with input correction 7102160 passed host tests, production rendering and both local firmware builds. Includes BOOT gestures, backlight-off locking, themed swipe, optional BOOT double-click, brightness, auto-lock and Personal settings. Wavy02 passed the tested display controls. The repeated alarm failure blocks golden master approval. See [corrective acceptance](ROUND13_ACCEPTANCE.md) and DEVNOTES §57.

PIN protection and recovery remain unavailable pending resolution of §54. No recovery code, enrollment or Secure Boot work. Preserve the separate hardware and release gates. See the alarm correction below.

## Lab Round 8 — MD-349 usability

| ID | Task |
|---|---|
| R8.1 | Audit existing library navigation |
| R8.2 | Produce production-renderer previews of improved navigation |
| R8.3 | Clearly distinguish library and playback views |
| R8.4 | Improve folder and parent-folder navigation |
| R8.5 | Remember library folder and scroll position |
| R8.6 | Highlight currently playing track |
| R8.7 | Preserve playback while browsing |
| R8.8 | Verify shuffle, repeat, SD removal and background playback |

R8.1–R8.8 passed source, host and dual-build verification at e440edd. Session-only navigation preserves the playback source. See DEVNOTES §58 for production-renderer previews, costs and simulated coverage. [Physical acceptance](ROUND8_ACCEPTANCE.md) remains open.

Keep new codecs and broader format compatibility outside this round. Preserve volume controls and existing playback functionality.

Corrective source 7075616 adds localized Library retry without remount, limits fast library refresh to moving text and keeps paused skips on tracks in the original page. R8-F01–F03 have host coverage. See DEVNOTES §59 for verification and the consolidated MD-349 checklist for remaining hardware checks. The operator accepted this checkpoint at source level.

R8-F04 in 523f3d6 routes rejected opens through MediaCard. BrowserBusy identifies a scan and BrowserFailed records other rejection or allocation size. LibraryOpen identifies the memory sample. Host checks cover event counts, no render retries and playback isolation. Carry [hardware verification](ROUND8_ACCEPTANCE.md) forward.

## Lab Round 9 — Agenda usability

| ID | Task |
|---|---|
| R9.1 | Improve minimum readable font size |
| R9.2 | Scroll long appointment titles |
| R9.3 | Improve appointment selection and navigation |
| R9.4 | On-device appointment creation |
| R9.5 | On-device appointment editing |
| R9.6 | On-device appointment deletion with confirmation |
| R9.7 | Reuse existing keyboard infrastructure where appropriate |
| R9.8 | Introduce intuitive date and time entry |
| R9.9 | Verify offline operation and persistence |

**Milestone 9A:** Readability and navigation (R9.1–R9.3).  
**Milestone 9B:** On-device appointment management (R9.4–R9.9).

R9.1–R9.3 implemented at 523f3d6. Larger selected title and time, stationary reading holds, clipped scrolling, adjacent appointment preview and single-step navigation passed host verification and both firmware builds. See DEVNOTES §60 and [Round 9A acceptance](ROUND9A_ACCEPTANCE.md). Review corrections at 9a2eac5 passed host checks and the combined Round 9B firmware builds. Physical acceptance remains open. See DEVNOTES §61 and [Round 9B acceptance](ROUND9B_ACCEPTANCE.md).

R9.4–R9.9 implemented in bca5a95 and 5833ce3. Offline editing, confirmed deletion and persistence passed host and dual firmware checks. See DEVNOTES §§62–64. Await independent review and physical acceptance before qualification.

Keep Agenda fully usable offline. Browser authentication improvements belong to the separate local web interface workstream.

## Lab Round 10 — Radio personalization and memory diagnostics

[Audit and physical checklist](ROUND10_ACCEPTANCE.md). Phase A approved at 71aeb46. Isolated R10-A01 correction at 08b91d3 followed by Phase B at 134da1b. R10.1–R10.10 passed host and consolidated protected and development builds. See DEVNOTES §69. Physical playback, pause recovery, rendering and runtime heap measurements remain pending.

| ID | Task |
|---|---|
| R10.1 | Audit and separate existing dancer geometry |
| R10.2 | Preserve original dancer appearance |
| R10.3 | Male/male presentation |
| R10.4 | Female/female presentation |
| R10.5 | Random presentation |
| R10.6 | SLAY presentation |
| R10.7 | CAT presentation |
| R10.8 | Dancer selection under personalization settings |
| R10.9 | Production-renderer previews and audio-reactivity verification |
| R10.10 | Audit internal and external heap reporting and measure runtime headroom |

Classic retains all seven original pose masks. CAT and SLAY are independent choices. Random holds one of three couples per listening session.

## Lab Round 7 — Battery and power management

**7D correction at 7134d85.** Lamp starts at 25%. Single taps select 50%, 100%, then close. Double taps cycle colors. Lamp temporarily bypasses ordinary limits while the live policy tracks night and battery changes. Only manual requests can release active limits, including valid LAN changes during Lamp. Power distinguishes configured level, effective target and last command. See [LABWAVY checks](ROUND7A_LAB.md) and DEVNOTES §76. Independent review and physical acceptance remain mandatory.

### R7B-06 · Post-Christmas motion investigation

Open and deferred. Nominal 1,000 Hz output and 500 reads/s target do not establish hardware cadence. Multiple knock consumers, continuous LAN readings and retained Coin work constrain any reduction. Measure baseline acquisition, processing and power first. Investigate full service for motion apps and scenes, reduced work on ordinary pages, dark suspension or minimal sampling and on-demand full LAN sessions. Validate Coin, knock transitions and wake before comparing power and runtime. See the [experiment plan](ROUND7B_RUNTIME.md#post-christmas-motion-investigation). No rates or implementation approved.

**Current 7B direction supersedes the historical targets below.** R7B-01–04 implemented, host checked. Both firmware configurations passed at be2882e. See DEVNOTES §73 and ROUND7A_LAB.md. Estimation changes, Battery Saver and five-minute cap deferred. R7B-05 and 08 investigated. R7B-06 deferred to preserve continuous motion diagnostics. R7B-07 implemented for all Play apps. See [runtime review and acceptance](ROUND7B_RUNTIME.md) and DEVNOTES §74. Independent review and hardware acceptance pending.

**22 December 2026 · Review gate.** [7A investigation and findings](ROUND7A_INVESTIGATION.md) and [Wavy02 sheet](ROUND7A_LAB.md). R7.1 recorded. R7.2 and R7.4 need synchronized measurements. R7.5 found LED-only STAT and no direct VBUS sense on V2. R7.3 is proposed only. R7.6 awaits calibration evidence. R7.7–9 remain original targets pending policy review, particularly USB bypass. R7.10 feasibility reviewed, retain 240 MHz. No implementation, build or physical acceptance in 7A.

| ID | Task |
|---|---|
| R7.1 | Incorporate Wavy02 voltage measurements into lab records |
| R7.2 | Audit ADC conversion and voltage measurement accuracy |
| R7.3 | Add detailed battery diagnostics |
| R7.4 | Investigate percentage jumps when connecting USB |
| R7.5 | Investigate charging and fully charged state detection |
| R7.6 | Improve battery percentage estimation where supported by evidence |
| R7.7 | Add Battery Saver ON/OFF under Display settings |
| R7.8 | Cap brightness at 5% after five continuous minutes in screensaver mode |
| R7.9 | Restore appropriate brightness upon screensaver dismissal |
| R7.10 | Investigate safe CPU frequency reduction (optional implementation) |

### Wavy02 measurement baseline

Battery: Samsung INR18650-35E, nominal 3500 mAh.

| State | Measured voltage | Displayed charge |
|---|---:|---:|
| Running on battery for at least two hours at displayed 0% | 3.28 V | 0% |
| Immediately after manual shutdown | 3.30 V | — |
| After 20 minutes of rest | 3.32 V | — |
| USB connected near depletion | Not measured | 5–6% |
| After charging, powered off | 4.13 V | — |
| After charging, running on battery | 4.12 V | 90% |
| Connected to PC after charging | Not measured | 99% immediately |

Voltage recovery after shutdown and rest: +40 mV. Green status LED remains lit when shut down while connected to USB, interpreted by the operator as charging; exact LED semantics and charge termination remain unverified.

### Acceptance requirements

- Compare raw ADC, calculated and filtered voltage, estimated percentage and detectable USB/charging state against physical measurements.
- Do not infer full charge or safe discharge thresholds from these measurements alone; no speculative calibration or charging-limit changes.
- Battery Saver applies on battery power after five continuous minutes of screensaver mode; rotation does not reset the timer. Bypass on USB power.
- Never increase brightness to 5% if already lower. Respect Night Dim and restore the appropriate brightness on dismissal.
- Preserve gyro interaction, animation, audio, alarms and Wi-Fi. CPU scaling is conditional on measured benefit and regression testing; brightness-only implementation is an acceptable checkpoint.
- Verify 5% brightness and power-saving behaviour on physical hardware.

## Codex execution policy

- One round per assignment, starting from the last verified baseline.
- Audit relevant code before modifying it; use independently testable milestones.
- Prioritize mandatory requirements; defer optional work when necessary.
- Commit verified milestones locally and maintain clean, resumable checkpoints.
- Group full firmware builds at meaningful checkpoints; avoid redundant builds, exploration and reports without sacrificing verification.
- Preserve existing accepted functionality; verify development and protected build artifacts as applicable without provisioning protected hardware.
- Keep host verification distinct from physical acceptance and release approval.
- Update DEVNOTES, backlog, milestone status, unresolved issues and handoff information.
- Reserve capacity for independent diff review and corrections.
- Do not assume Codex can inspect its remaining usage allowance. Control scope externally and stop at safe checkpoints rather than beginning work that cannot be completed.
- No automatic pushes, releases or irreversible provisioning.

## Separate workstreams and deferred scope

| Workstream | Disposition |
|---|---|
| Phosphor utility app for Robin | Reserve dedicated capacity; do not consume all available usage on firmware |
| Unified local web interface | Separate implementation plan; mirror on-device settings organization, include Agenda and account management |
| HTTPS and local authentication | Feasibility first: certificate trust, TLS resources, user-defined credentials, salted password verifier, bounded sessions and physical recovery; no cloud dependency |
| Protected NVS enrollment | Deferred until public release preparation; preserve existing groundwork |
| Secure Boot and full flash encryption | Deferred until public release preparation; preserve owner-controlled USB reflashing |
| Irreversible eFuse provisioning | Requires separate explicit approval |
| Upstream move reminder | Deferred review; no confirmed regression |
| MD-349 hardware follow-up | Measure large-folder scan latency under decode, PSRAM recovery and rapid card changes during [consolidated acceptance](ROUND8_ACCEPTANCE.md). Revisit scheduling only if measurements warrant it. |
| Additional codecs and M4A compatibility | Separate media compatibility work |
| R10-A01 | Corrected and guard-tested at 08b91d3. Physical pause and recovery checks pending on 134da1b |
| MD-349 follow-up | Cosmetic PLAY ALL width, two unexplained MP3 failures, empty-folder coverage and deferred failure classification |
| Release qualification | Separate physical testing, regression and release approval |

## Usage and Christmas planning

Operate within the usual five-hour Codex usage windows where possible. Reserve capacity for reviews, corrections, hardware validation and Robin's utility app. Reassess after each round rather than promising completion of every round before Christmas.

**Banked reset:** Full reset (weekly + five-hour), expires 26 December 2026 at 07:12 GMT+1. Retain as an emergency reserve for release-blocking issues, utility app capacity or necessary verification. Do not use automatically.

## Open feasibility questions

BOOT ownership and recovery semantics; gesture coexistence with player volume; Hackers asset rights and visual suitability; battery ADC accuracy and charge termination; safe CPU scaling; TLS memory consumption and certificate trust. These are investigation gates, not confirmed implementation results.

### Round 13 alarm correction (2026-12-21)

- [x] Reproduce the missed 23:40 alarm after a successful 23:35 touch dismissal on the original scheduler.
- [x] Trace the date-only guard to pre-Round 13 firmware. In 1d4a10d, remember the last scheduled local minute across acknowledgement, edits, toggles and restart.
- [x] Run A01–A20 with simulated time, inputs, storage and audio. Exercise lit, dark, locked and saver states and all acknowledgement paths.
- [x] Independent alarm correction diff review passed per operator.
- [ ] Repeat [alarm acceptance on Wavy02](ROUND13_ACCEPTANCE.md). Verify real sound, wake, recurrence and restoration. Turkish localization and extended endurance testing remain pending.

Round 8 authorization supersedes the previous stop. Physical alarm acceptance remains open.

## Round 10 corrective return from Wavy02

- [x] Record [physical results, memory ownership and retest procedure](ROUND10_ACCEPTANCE.md) and [MD-349 observations](ROUND9B_ACCEPTANCE.md).
- [x] Host validate PSRAM snow state, radio PCM watchdog, heap consistency, paired diagnostics under pressure, pause and queue recovery, startup reload and radio text bounds. See DEVNOTES §70.
- [ ] Repeat M01–M07 plus explicit Stop, both snow scenes, SYNTH versus control including MD-349 transitions, Random lifecycle, startup preference and decoder observations. Investigate failed ui namespace opens separately. Physical margin, stutter cause, intermittent startup and two rejected MP3s remain open. No Round 7 work or deployment authorized here.

## Round 10D corrective checkpoint

R10C measurements and the pending matched R10D-M01–M11 checklist are in ROUND10_ACCEPTANCE.md. Decoder teardown, exhausted radio recovery, preference initialization and Snow failure presentation are covered by host integration tests alongside invalid diagnostic rendering. See DEVNOTES §71 for build evidence and remaining limits. Independent review and Wavy02 acceptance remain open. Round 7 requires separate authorization.
