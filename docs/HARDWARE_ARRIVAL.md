# First device handoff — 14 December 2026

## 15 December layout warning

Start with the **section 24 archive** in `.git/section24-0cabf28` on clean, unenrolled hardware after confirmation and permission. Verify SHA256SUMS and the three section 24 hashes. The checkout's current build directory and artifact checker now target the new layout. Use the archived source and its checker with the old outputs in an isolated directory for the baseline. Do not mix the two tables, bootloaders, app slots, merged images or assets.

On the new table the last 64 KiB is **secure_nvs**, never a dump cleanup target. Even an ordinary Day 3 development build uses the new table. No app-only OTA can change the table. Stop before USB/table changes for review of existing data, both boot slots, bootloader compatibility, power and recovery. No `-Target` on this branch pending deployment review. Never use a padded full image for preserving data. Follow [credential recovery](CREDENTIAL_RECOVERY.md) before enrollment. No mechanism stops an external programmer from overwriting the store or restoring old plaintext firmware. See the [integration report](Phosphor_Codex_Day3_Final_Integration_Report.md) for mode, hashes and unresolved gates.

**No hardware confirmed, flashed or tested. No release approval.** Read the repository instructions, DEVNOTES and [physical plan](PHYSICAL_TEST_PLAN.md). Use the existing christmas-2026 checkout. Confirm arrival and obtain explicit permission for the chosen operation before touching hardware. No pushing.

## Before connecting

1. Run `git status -sb`, `git log -6 --oneline`, `python tools/check_regressions.py`, `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/check_compiler_log.ps1` and `python tools/check_artifacts.py` from the root. The last check runs the mandatory crash checker. Compare all three hashes with the candidate entry in DEVNOTES. Keep existing verified artifacts if unchanged. A rebuilt version can change the hashes. Record the actual ID.
2. Test the post-review custom build first (DEVNOTES section 24). For the Wi-Fi/music-only fallback prefer `f20ac43`, including D2 and D3. The earlier independent D1 checkpoint is `9b61cb9`. Both lack the section 24 fixes. If needed, use a separate local Git worktree at the desired commit, build with `.\build.ps1 -SkipLibraryInstall` under Windows PowerShell 5.1 and reverify the map, sizes and packaging. Never boot pre-C1 firmware over private data. Its mount recovery can format the filesystem. Use sanitized hardware. Do not reset the shared checkout. Upstream is only for fault isolation.
3. Identify Waveshare ESP32-S3-Touch-LCD-3.49 V2 Case A, 16 MiB flash, 8 MiB PSRAM. Verify the USB data cable, isolated test host and expected COM port. Check bootloader recovery access and existing data disposition first. Stop for unexpected layout, security state, unknown prior data or revision. Never start with erase-all. Boot can migrate legacy credentials, initialize LittleFS or clear incompatible default NVS. A device with unknown credentials is unsuitable for the first test.
4. Before a credential-bearing boot, complete the dump and serial gates in the plan. No raw capture. Keep recovery, old dump inspection/erase and controlled panic tests separately authorized. Check ordinary reset and absence of unexpected serial data. If panic privacy cannot be verified, stop before AP, Improv provisioning or adding profiles. Continue offline checks only.

## Deployment reference for a separately authorized operator

The commands below are historical section 24 references. Use only a verified isolated baseline build directory after approval. They do not authorize deployment of the active checkout. For Day 3, both modes can have the same git-derived version. Identify the mode by build options, ELF checks and the application hash before any deployment decision.

Use a fresh disposable unit first. With confirmed permission for bootloader, table, OTA selection, app and assets, use the verified individual build outputs with the existing USB upload recipe. The following is a reference, never a preflight command. Replace COM_PORT only after identification. Verify the selected files match the candidate. Keep the board offline during the first boot. Do not start serial capture.

```powershell
arduino-cli upload --fqbn esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc --port COM_PORT --input-dir build firmware
python -m esptool --chip esp32s3 --port COM_PORT write-flash 0x910000 build/assets.bin
```

Check bootloader 0x0, table 0x8000, boot_app0 0xE000 and app0 0x10000. Assets are separate. A 16 MiB padded phosphor-full.bin at 0x0 can destroy NVS, both slots, assets, filesystem and dump evidence. Exclude that path for preserving updates. Do not combine both install methods. Never send the full image to app OTA. This build has no embedded OTA token. Authenticated network updates remain blocked pending an approved credential mechanism. Do not add a real token to secrets.h. With approved compatible OTA later, change only the application first, check active slot, profile and settings retention, then update matching assets only if needed. Verify recovery with disposable content.

## Run order and recording

The development host also has Visual Studio C++ and Windows SDK headers for `python tools/check_native.py`. This compiles isolated production paths against simulated calls and uses no hardware. Run `node tools/check_agenda.js` for the simulated editor. The deliberate exit 17 emitted by the compiler log test is a passing scenario when the script confirms it. These checks complement the physical plan.

See [Agenda](AGENDA.md) before first use. Check first-boot blank filesystem initialization, all seven Tools tiles, offline clock warning, SNTP transition, display privacy and browser editing with disposable data only. Do not enter real private appointments or use an untrusted LAN. If an appointment defect blocks shipping, preserve the pre-C1 fallback on a separate sanitized unit.

Follow the detailed matrix in PHYSICAL_TEST_PLAN.md. First verify V2 auto-detection, panel, controls, offline start, clock, charging and battery. Complete privacy gates before disposable Wi-Fi, AP and USB trials. Then test media, mixed workloads, retention and recovery. No milestone-by-milestone flashing. Use a short numeric record per run with anonymous unit number, candidate ID, revision, scenario, duration, result, reset reason, heap free/min/largest, PSRAM free/min, DMA free/largest, stack minima in bytes by task ID, allocation and queue losses. Record idle, peak, cleanup and repeated soak results. Do not save raw frames, dumps, network names or user data.

Block release until physical and privacy gates pass, measured margins are adequate and the user resolves [credential protection](CREDENTIAL_RECOVERY.md). Hardware keys, provisioning, security changes and destructive tests require separate authorization.
