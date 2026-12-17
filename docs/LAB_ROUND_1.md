# Phosphor lab round 1 • 17 December 2026

**Wavy02 only.** This report covers host and firmware checks. The dispatched Wavy01 remains on the Christmas baseline. No physical test, firmware transfer, provisioning or push was performed during this work.

## Source and observations

The clean starting checkout was `christmas-2026` at `7bd7dd6`, even with the local tracking ref for CallexSC/phosphor. The only differences from `4d42d7e` were documentation. Fetching melihkoray/phosphor moved upstream/main from `4524626` to `fe58310`. No merge. Both local Christmas archive manifests passed before the build. The developer reported Wavy02 was running the Christmas development candidate. Its installed bytes were not independently read back.

On 17 December the developer reported the following on Wavy02 with a Samsung INR18650-35E marked 3500 mAh.

- A roughly three-second battery-only PWR hold worked. The Wavy01 startup failure and unexplained double beep remain historical observations. Neither was reproduced here.
- The display appeared to plateau at 95% even with the MacBook USB-C charger. The clock workload went from 94% to 91% in 15 minutes. A subsequent start showed 90% after several hours off. Exact duration and the result of the planned 30-minute trial are unknown. None of these establishes actual cell charge, current, capacity, termination voltage or latch state.
- With Berlin selected, 11:53 versus 15:01 and later 15:28 versus 18:35 give offsets of −188 and −187 minutes. Device elapsed time was 215 minutes versus 214 on the reference, spanning apparent shutdown. Continued RTC operation is plausible. Two minute-resolution observations do not establish drift, initialization or synchronization. A normal timezone difference alone does not explain the minutes. The developer withdrew H5. Clock formatting is unchanged.

## Findings and changes

### H1, U1 and U2

GPIO16 is active low. Startup sets the EXIO6 latch level before output direction and waits for release of a held startup button. Hold PWR about three seconds for battery startup. No startup timing workaround was added. Short PWR blanks the panel with normal wake and background work. There is no separate CPU sleep or full application termination in this path. A long PWR hold requests audio stop, disables the amplifier, closes the app, blanks the display and requests latch release. USB can keep the application and network alive. Power loss depends on the circuit and button release. Never infer a clean filesystem shutdown from a black display.

The old linear active-low conversion placed low levels in the driver's dark range. [Melih Koray's e6e1ffe](https://github.com/melihkoray/phosphor/commit/e6e1ffe) supplies the curve in `Backlight.h`. Duty 256 is off, 150 is the dim end and 0 is full light. The 1.7 exponent, existing fades, stored percentages, themes, overlays, dim overrides and wake restoration share one output path. Electrical cutoff and perceptual steps need a sweep.

Touch could re-close the latch, even while PWR remained down. `WakeGuard.h` and Touch349Board adapt [436cf95](https://github.com/melihkoray/phosphor/commit/436cf95) and [fe58310](https://github.com/melihkoray/phosphor/commit/fe58310). The guard extends two seconds from the observed release, rejects held touches and blocks indirect display requests until intentional wake. A new PWR tap can wake immediately on USB. BOOT recovery is available after the guard. On an expander read error, skip the write instead of using an all-high fallback that could reassert EXIO6. Actual latch release, bus errors and rail decay require measurement.

### H2 • open

The software daily alarm compares local calendar fields in Gadget_Tick. No hardware RTC alarm handler, Move feature, universal touch chime or dedicated startup or shutdown jingle was found. The generic Audio_Beep paths are the core key volume step and HTTP test. Touch349 handles gestures internally and the generic speaker backend is unavailable. Actual sounds use the single Radio engine. Its latest request replaces the pending envelope. Games can sequence notes on later ticks. Timer and Study can run while other pages are visible. Hourglass checks completion during drawing. A dark screen alone does not imply audio stopped.

| Source IDs in Radio.h | Requests |
|---|---|
| 1, 2 | Timer end pair repeated while ringing, start single |
| 3 | Alarm fallback triples after radio grace |
| 4–7 | Volume, alarm and timer touch feedback |
| 8–12 | Blackjack and Fener notes, explicit Fener pair at 10, tick and setting |
| 13–17 | Runner hit, arrow, milestone, jump and duck |
| 18–20 | Hourglass end pair, start and reset |
| 21–24 | Study controls, focus end triple and break end pair |
| 25–30, 31 | Tool gestures, coin, breathing cues and ship horn |

AUD records use the existing monotonic millisecond prefix. Request includes count, accept and mix include generation, reject has off=1 for shutdown or 0 for unavailable, cancel reports an interrupted envelope. Write reports bytes accepted for the first stand-alone buffer. Mix is evidence of synthesis, including over playback. Neither event proves acoustic output. Rate limiting is per event type, so rapid notes can be missing. Check suppression, overwrite and sink counters. No audio, filenames, user input or private data are retained. The shutdown gate cancels queued tones and rejects new ones. The existing owner processes stream stop and local close asynchronously. In-flight DMA, a blocked connect and physical mute timing remain hardware checks.

### H3 • calibration open

[Waveshare V2 ADC example](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.49-V2/blob/main/Arduino/examples/01_ADC_Test/adc_bsp.cpp) matches ADC1 channel 3, 12 bits, 12 dB attenuation, curve fitting and ×3 conversion. Upstream and fork adc_bsp.cpp matched before the changes. Calibration now names the same channel. Previously a failed read could expose an uninitialized raw result and conversion status went unchecked. Failed samples now return an invalid raw sentinel and never enter the average. No good samples retain the previous estimate, initially unknown. Getters no longer trigger extra sampling.

Every five seconds BAT reports mean raw code and calculated cell mV from up to eight successes, filtered mV and rounded percentage, inferred charge and sample count. A zero count flags stale data. The existing 0.1 exponential filter has a roughly 50-second time constant. A two-minute rise or fall of at least 20 mV changes the charging estimate, with a high-voltage override at 4.18 V. It can remain latched during a plateau. The curve clamps at 3.30 and 4.15 V and interpolates between points. About 4.10 V maps to 95%. Load sag and voltage elevation can bias this estimate. No charger settings, chemistry curve, forced 100% or saver thresholds changed.

### H4 • source corrections, original offset unexplained

Previously a weak calendar check could replace RTC time with the compiler's local timestamp plus 25 seconds, even wrapping midnight without advancing the date. SensorLib 0.3.1 masked the oscillator-stop bit and did not report the calendar transfer result to the caller. A plausible wrong time could persist. Selecting Berlin stored a city and coordinates. Only a subsequent weather response supplied a fixed offset. The local RTC could remain stale until network time and the next copy. There is no evidence that any one of these caused the observed −188 minutes.

- The build seed is removed. After existing SensorLib setup, checked [PCF85063 calendar transactions](https://cache.nxp.com/docs/en/data-sheet/PCF85063A.pdf) reject read failures, oscillator stop, stopped counters, unsupported hour mode, malformed BCD and invalid dates. Offline reads are spaced about a minute apart with monotonic interpolation. The clock face marks RTC ONLY or TIME UNSET. Invalid readings cannot trigger the daily alarm. Other renderers receive a safe calendar placeholder when no clock is usable.
- The manager starts SNTP on service start and reconnect. An in-range system time following a callback is the synchronization gate. Loop context writes and reads back the RTC on correction, zone change and periodic refresh, retrying failures after a minute. TimeSync indicates successful readback. RtcFail is separate from network time validity. Once synchronized, system UTC continues offline. Agenda retains its own Central European civil-time policy and this-boot SNTP gate.
- The RTC still holds local calendar fields. Register 3 now stores the offset used at write time in quarter hours biased by 176. For tagged values 128–232 subtract the saved offset once before local conversion. Other bytes mean unverified legacy local time, shown as-is until sync. This byte is metadata, not authentication. Legacy or third-party RAM contents in that range and rollback followed by older firmware rewriting only calendar fields can leave ambiguous metadata. Check against UTC and resynchronize after switching firmware.
- Berlin preset coordinates within 0.1° per axis select CET/CEST with the current last-Sunday rules independently of weather. Other cities retain the previous zone until weather provides a current offset. Their fixed offsets still need refreshed weather for DST. Stale revision responses are ignored. Timezone selection supplies no absolute instant. Check actual ESP libc transitions, RTC retention, weather outages, preference failures and readback on Wavy02.

### M1 • first-open behavior

Boot mounts media on the existing Radio task. The old player opening path browsed root without validating the cache, so the first menu could report zero indexed tracks. A boot publication could also obscure a queued open. Entry and remount now check both generations cooperatively, publish LOADING LIBRARY during work, and load the first page of the newest valid cache automatically. A valid zero count is empty. Missing cache opens folders. Invalid caches expose an index warning and folder recovery. No card and driver errors retain separate paths subject to hardware detection limits. Navigation, cancel to root, safe eject, generation checks and the existing 150 ms idle redraw remain. No automatic rebuild or autoplay. The exact on-device sequence still needs reproduction.

## Verification and resource review

The Windows host passed `python tools/check_regressions.py` (7), `python tools/check_native.py`, `python tools/check_lab.py` (installed python-dateutil), `node tools/check_agenda.js`, Windows PowerShell `tools/check_compiler_log.ps1` and Git whitespace checks. Native MSVC fixtures exercise production functions with fake peripherals, including both profile modes, invalid ADC reads and calibration, 95% mapping, PWM monotonicity, shutdown wraparound, mixer cancellation and pair spacing, invalid calendar/offset handling, FAT faults, queued open and 10,000-track automatic refresh. The host POSIX parser checked Berlin winter, summer and both 2026 transitions. These checks do not run the ESP scheduler or ESP libc.

A separate source review covered delayed wake, held touch, deliberate BOOT recovery, queued audio, app exit, driver ownership, clock trust, critical sections, cache cancellation and privacy. Review restored BOOT wake after hold-up and corrected Runner labels. No new task, filesystem owner, decoder, persistent logger or partition change. Numeric events use the existing 48-slot ring and its 8 KiB assertion. Twelve more event kinds cost about 60 bytes of rate metadata. Added state consists of fixed clock, latch and audio fields, one catalog flag within the existing 32 KiB PSRAM ceiling and one retained timezone String. Existing SDK timezone operations may allocate transiently. No track-sized array or new audio buffer. Actual heap, DMA, PSRAM and task peaks remain unmeasured.

Build tools verified locally include Windows PowerShell 5.1 workflow, Arduino CLI 1.6.0, ESP32 core 3.3.12, Python 3.14.6, esptool 5.7.0, SensorLib 0.3.1, U8g2 2.36.18, WiFiManager 2.0.17, vendored audio 3.4.4 and QRCode 0.0.1. Both configurations include Agenda. Development NVS is unencrypted. Protected key block 0 requires prior matching enrollment. Link checks do not demonstrate crash confidentiality on hardware. No approval for credential-bearing release, OTA or irreversible operations.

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

The protected ELF reports 22,344 bytes for Catalog, 312 for View and 2,544 for the diagnostic ring including metadata. The catalog and view sizes match Christmas. Each local archive includes build options, an ELF, map, compiler log, source ZIP, provenance and SHA256SUMS. Use the complete matching archive. Later mixer tests and documentation do not change the compiled source.

## Physical validation

Follow the [ordered Wavy02 procedure](PHYSICAL_TEST_PLAN.md). Record power source and instrumentation with every result. Priority measurements are voltage and current at the cell, switched rail and latch decay, PWM and visible brightness, RTC readback and elapsed time against UTC, audible output with tone IDs, first-index latency and worst-case internal heap, DMA, PSRAM and stack margins.

## Rollback

1. Stop before any write. Verify Wavy02 identity, V2, flash size, partition table, selected slot, enrollment state, recovery access, stable supply and explicit developer approval. Preserve permitted non-secret settings and the removable card. Avoid raw flash exports. See [credential recovery](CREDENTIAL_RECOVERY.md). The last 64 KiB is secure_nvs on this layout. Never treat it as a legacy dump partition.
2. On the matching unenrolled Day 3 development layout use the local `.git/development-4d42d7e` archive. Verify every SHA256SUMS entry and compare the application, merged image and assets to DEVNOTES §32. Do not mix builds or rely on the current build directory. Never use development firmware on enrolled hardware. The corresponding protected archive is for separately verified matching enrollment only.
3. Prefer an operator-controlled recovery preserving both data stores and boot selection. Verify the actual boot target before using an app image. Assets belong at 0x910000. A padded 16 MiB merged image at 0x0 overwrites settings, stores, both slots and assets. Only with separate data-loss authorization on an expendable unenrolled unit may the developer repeat the documented §33 USB recovery with the matched assets afterward. No OTA, erase, downgrade across layouts or provisioning is implied.
4. Verify written images and reset. Confirm `v2.0.3-30-g4d42d7e`, revision, storage mode, offline start, display, touch, clock, card and audio. Recheck timezone and resynchronize after rollback or re-upgrade. Stop on mismatch. Recorded hashes establish archive integrity, not recovery on the device.
