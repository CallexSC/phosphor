# Wavy02 Lab Round 2 | 17 December 2026

## T1 decision before implementation

Initial christmas-2026 HEAD a3f71b8 had staged section 36. External commit 8474fea captured just those notes during inspection. All 66 Christmas and Round 1 manifest entries verified. Round 1 source a044769 remains the comparison image. No device evidence this round.

Touch349 at 0x51 uses the PCF85063. SensorLib 0.3.1 initImpl toggles register 3 bit 7 and restores it. Avoid this probe. Direct I2C already supports checked contiguous calendar transfers. Christmas setDateTime writes local fields including normal weekday but leaves RAM alone. Round 1 writes local fields and a biased offset 128..232. Neither establishes provenance. Never infer UTC from either, including a plausible offset. After upgrade require manual correction or successful network time.

UTC v2 uses a distinct RAM code 0x5A, a one-time rlcd NVS format witness and a weekday counter advanced by three modulo seven relative to Sunday zero. The counter advances at UTC midnight. Both old writers replace this redundancy on complete calendar writes. No hardware weekday alarms are used. Check mode, OS, BCD, range and weekday on every import. Invalidate RAM and verify before calendar writes, verify the entire calendar before publishing the marker last, then read back again. Refuse missing evidence. These checks cannot detect every plausible bit error, interrupted legacy write, stale clock, lost tick or malicious rewrite. No per-sync flash journal.

Loop owns system time and I2C. Queue validated SNTP input before system mutation. Bootstrap once from verified UTC, never compile time. Correct immediately in either direction. Keep elapsed timers monotonic. A skipped alarm minute is missed, a repeated minute uses the existing fired-day guard. No historical replay. Timezone selection only changes civil conversion.

## Rollback

Before any downgrade invalidate the v2 witness by clearing the rlcd rtcV2 key using approved maintenance access, or use the on-device forget-retention action. Verify invalidation and stop if it fails. Use the Round 1 recovery procedure and matching archive. Keep alarms disabled, synchronize and check local time before relying on old firmware. Christmas can display UTC as local and can leave stale metadata. After any unplanned rollback or interrupted older write treat the clock as unknown, force a fresh correction and compare with UTC before use. Do not mix settings from incompatible storage modes.

## T1 running clock

The [NXP PCF85063A data sheet, tables 23–24](https://cache.nxp.com/docs/en/data-sheet/PCF85063A.pdf) permits redefining the weekday. Register 8 therefore equals Unix days modulo seven. The complete import requires the witness 0x55544332 in rlcd/rtcV2, matching weekday and RAM, a running 24-hour calendar, clear OS and valid 2024–2099 UTC. A failed boot read leaves time unset. No calendar conversion or speculative repair on boot. If the device is stuck in STOP or 12-hour mode, a successful manual system correction can still leave retention unavailable. Investigate hardware before relying on it.

The pinned SDK allows overriding its weak sntp_sync_time. The callback validates seconds and microseconds and hands off only the latest sample with a monotonic timestamp under a short lock. Net_Loop compensates queue delay and calls settimeofday. Network loss leaves the clock running. No packet authentication or protection against a plausible wrong time source. An accepted later network correction supersedes manual input. An unset main clock blocks the daily alarm. Decorative displays may use placeholder dates. The daily alarm only remembers its most recent fired day, so multi-day backward steps can revisit older dates.

Settings → SET TIME starts with local fields or an editable 2026 seed. Tap above/below a field to adjust it. Hours cycle through 24 positions, labeled AM/PM in 12-hour mode. REVIEW then APPLY, or FIRST / SECOND for an overlap. Seconds start at zero. Gaps and invalid dates cannot be submitted. MANUAL, RTC and NTP identify successful sources. RTC UNSAVED means the running instant is usable but retention failed. Retry after one minute or on correction. Witness writes occur on state changes. A total bus failure combined with NVS failure or sudden power loss before invalidation can leave a previously committed time. Treat an interrupted change as uncertain and check independently.

For planned rollback, disconnect from the network and tap the bottom FORGET RTC row twice. Require FORGOTTEN before switching. This clears the witness, suppresses new corrections until restart and leaves the calendar untouched. Do not boot online into Round 2 between invalidation and downgrade. Read [Agenda compatibility](AGENDA.md) and [Round 1 recovery](LAB_ROUND_1.md#rollback) first.

## T2 and W1 settings

Device identity remains rlcd/name. Clock rules reuse rlcd/tz. Settings → TIME ZONE cycles through supported cities. Tap the name to save. Equivalent cities share a POSIX rule and the active display shows the rule prefix. POSIX signs are reversed relative to east-positive UTC offsets. For example CET-1CEST represents standard UTC+1. A previously saved Berlin rule still works. Fixed offsets, including legacy numeric names converted to LOC syntax in memory, stay fixed and must be reviewed. No zone is inferred from coordinates. If no rule was saved, the existing Istanbul default remains. A save error requires rechecking after restart, especially if storage succeeded but applying TZ failed.

Cities.h extends the former 67 coordinate/name pairs to 76. Houston and Dublin were already present. Diest 3293 uses the [Kaggevinne postcode area](https://postcodebijadres.be/3293). All presets are optional. No personal defaults. Berlin and Brussels use the same last Sundays of March and October at 01:00 UTC. Western and Eastern European rules shift those boundaries to their own wall hours. US rules use second March and first November Sundays. Sydney and Melbourne use October to April, Auckland September to April. India and Iran illustrate half hours. Fixed entries do not track seasonal changes. Santiago, Kyiv, Cairo and Vancouver remain weather-only pending rule review. These are recurring modern rules, not historical data. 2024–2099 is the computational window. Recheck laws before use and update the table and tests through normal firmware maintenance. Reselect any amended persisted rule after a firmware change.

Settings → CITY previews presets. Tap a preview to save. With no preview, tapping the current city requests an approximate IP lookup over HTTP. Tap the returned estimate within 15 seconds to accept. This reveals the public IP to ip-api.com. Treat the response as untrusted. Weather uses the existing HTTP Open-Meteo forecast with provider-local day boundaries. Coordinates are disclosed to the provider and can be seen or changed in transit. Neither response supplies clock data. Version checks discard obsolete results and prevent showing an old forecast under a new location.

On a trusted local network open /settings. Enter a label up to 48 bytes and latitude/longitude within ±90/±180, then Save. A LAN without Internet suffices. Values persist to four decimals in the existing settings.txt using verified staging and rename. No geocoding account or network is needed for saved settings. The optional [Open-Meteo search](https://open-meteo.com/en/docs/geocoding-api) runs in the browser over HTTPS with a 64-character query, six choices, regional context, a 16 KiB byte cap, eight-second abort and generation checks. Select a result explicitly. A label can be edited before saving. Keep only one editor open. Existing /api/settings remains reachable without authentication on the LAN, and whole-form saves can overwrite another client's changes. No new remote endpoint. Do not use sensitive coordinates or credentials. Public HTTP, limited glyph support and Arduino WebServer buffering remain limitations.

## T3 and resources

See [Agenda](AGENDA.md). Version 1 remains local civil time. Existing CET appointments need the Central European device zone for their previous absolute meaning. Resolve candidates on both sides of each date and verify round trips. Reject nonunique entries on edit. Preserve and flag conflicts on zone change. Clock corrections recompute the visible range. The private session, explicit recovery consent and snapshot restrictions remain in place. Both storage modes leave Agenda plaintext.

Each item uses 17 date and 39 title bytes. Sixteen items plus 16 metadata bytes make 912 bytes per book, 1,824 committed and 2,736 with temporary staging. The second generation adds 912 bytes. File allocation, metadata, garbage collection, free space and runtime peaks need hardware. No additional generation or NVS copy. The session owns three books plus request and response buffers of 3,073 and 5,120 bytes in PSRAM. No extra task, framebuffer or persistent location cache. RTC witness payload is four bytes plus NVS overhead. The existing zone string is variable length and the weather file retains its schema. Worker snapshots and time samples are fixed size. Decoded forecast and IP bodies are capped at 8,192 and 1,024 bytes plus String capacity, parsing copies and HTTP buffers. Connect/read limits are 5/8 and 4/6 seconds respectively. The body sink checks elapsed time at writes and completion. DNS and a trickling peer can extend wall duration beyond the configured socket timeouts. The weather worker and optional lookup each retain the original 6,144-byte task stack budget. Measure actual memory, Wi-Fi, display and audio contention separately.

## Validation evidence and readiness

Clock decision dd71021 preceded implementation 6eec9a8. Manual entry 26b8428, independent rules af77010, weather 5e77c8c, Agenda 3d36436 and final review 714a0d4 are isolated local commits. Review traced boot, RTC RAM ownership and both older writers, network callback and loop, manual editing, alarm guard, stale responses, generation reads and private access. Corrections included explicit preset confirmation, live persistence status, bounded weather number parsing, invalid forecast month rejection before indexing, and avoiding raw settings errors in serial output. The IP worker now finishes HTTP cleanup before publishing an atomic completion. No new driver owner or service.

Verified Windows PowerShell, Arduino CLI 1.6.0, ESP32 core 3.3.12, Python 3.14.6, esptool 5.7.0, U8g2 2.36.18, WiFiManager 2.0.17, SensorLib 0.3.1, QRCode 0.0.1 and vendored audio 3.4.4. The sandbox denied a temporary native fixture write. The same harness passed using the normal native Windows temporary directory.

- Seven Python regression contracts, check_native.py with MSVC, check_lab.py, check_agenda.js, check_locations.js, check_compiler_log.ps1 and Git whitespace checks passed. Native fixtures cover both profile modes, calendar and control faults, all RAM codes, each failed RTC transaction, rollback weekday mismatch, witness failure, offline boot, manual and network corrections, bad samples, retries by correction, zone conflicts, leap dates, storage and media recovery. Browser checks cover stale replies, explicit choice, response bounds, malformed JSON, rotation and clearing.
- A separate host comparison against installed tzdata 2026.5 found zero civil-time differences in 38,774 comparisons for 19 presets including every requested location. For 2026–2030 compare daily UTC midnight and every hour on days where the reference offset changes, using dateutil POSIX rules and zoneinfo. This models shutdown spanning transitions. It does not execute ESP libc, oscillator, I2C bus, touchscreen or the network stack.
- Protected ELF debug sizes in bytes were 56 per Item, 912 per Book, 2,744 per Store, 11,020 per Agenda Session, 1,216 for the read-only city table excluding strings and 16 for WeatherConfig. Runtime allocation overhead and filesystem free space remain unknown.

The candidate is suitable for developer review for a controlled Wavy02 trial under the [ordered validation plan](PHYSICAL_TEST_PLAN.md). No Round 1 or 2 physical validation, automatic release, enrollment, OTA, flashing or push. Existing restrictions on credential tests, crash confidentiality, development plaintext storage and release remain. Resolve RTC drift and observed Round 1 power, sound, battery and indexing hypotheses with measurements. Review this candidate before starting another behavioral round.

## Builds and archives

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

Both passed check_crash_privacy.py, check_storage_elf.py and check_artifacts.py. Each ELF contains a strong sntp_sync_time. Bootloader, boot_app0, partition CSV and partition binary match Round 1. The 76 asset payloads match after the 28-byte header. Assets remain separate at 0x910000. All 17 entries in each new SHA256SUMS verified, including ELF, map, compiler log, configuration, binaries and git archive of 714a0d4. Source snapshots have identical SHA-256. All 66 previous manifest entries reverified. Active build is development.

| Local archive | SHA-256 of SHA256SUMS |
|---|---|
| `.git/round2-development-714a0d4` | `7055036648d2746854b763b13d23e7e112444f8cd0a2cedbd123425ba42171a5` |
| `.git/round2-protected-714a0d4` | `30a6bb6b372b65ae8391aeb1b983b4fbd25a672af40c3c0d643b46e2de911848` |

The final local branch christmas-2026 retains those seven source and design commits plus a documentation-only handoff following 714a0d4. No changes to the deployment boundary. The build identifier refers to source, independent of the later report commit.
