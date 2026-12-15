# Phosphor Day 3 integration report

15 December 2026 · christmas-2026 · Waveshare ESP32-S3-Touch-LCD-3.49 V2 Case A

**Pre-hardware development candidate. No release approval.** No device connected, flashed, provisioned or tested. No push. First physical validation still uses the archived section 24 firmware, after arrival confirmation and separate permission on a clean test unit.

## Checkpoints

Started clean at aad1770708537c07f3e1c1063b413a2c379a2bcc, matching the local origin/christmas-2026 reference. No fetch. Relative to 0cabf280169bef7571933cecc6c28af83f434ade only DEVNOTES changed. The previous binary, asset and merged hashes matched section 24. Baseline archive in `.git/section24-0cabf28` includes the source ZIP, provenance, SHA256SUMS, build options, sdkconfig, partitions, map, ELF and binaries. This is checkout-local, outside build and outside committed files. f20ac43 remains the preferred pre-Agenda fallback and 9b61cb9 the earlier independent Wi-Fi/music checkpoint, both old layout. No new PHOSPHOR_NO_AGENDA compilation.

| Milestone | Outcome | Local commit |
|---|---|---|
| E1/E2 | Named encrypted NVS and separate protected profile configuration. Enrollment and hardware verification outstanding | 266db373b496a7c253ac0acdf92e54abf7aeafb7 |
| S1 | Radio-owned eject/remount and shared UI | 06bb8a8950b5a5e69e4aaf701b62e27ee0cdc24a |
| S2 | Nested folders, 64-entry pages and recoverable two-slot SD index | e69ac196d8c9920659226be14b15e95c683b9cce |
| E3 | Deferred. Credible hardware enrollment, key-loss and recovery evidence still missing | Existing plaintext LittleFS Agenda |
| S3 | Qualified sequential EOF, repeat one/scope and shuffle in folders or library | 454c15ab05c81e431594e90d66b6f9f65ef24944 |
| Review | Storage fault, downgrade and lifecycle corrections | aa5d251586b77bb748dd408b91d459592d3e7f94 |
| X | Deferred as requested | No extension runtime |

## Operating boundaries

Only the former dump region changes, to 64 KiB data/NVS secure_nvs at 0xFF0000. Arduino shared NVS, OTA slots, assets and LittleFS are unchanged. Automatic SDK NVS encryption stays off. Windows default is ordinary **plaintext** development. `-ProtectedKey 0` is a compile-test choice, with no assigned device. Protected firmware requires pre-enrolled hardware HMAC_UP, locks, enrollment verifier and encrypted schema. It does not import old profiles or create enrollment. A separately reviewed on-device enrollment tool is still required. Device-specific direct HMAC domains, lock checks, initialization evidence, page budgets, old-image hazards and the approval sequence are in [credential recovery](CREDENTIAL_RECOVERY.md). No Secure Boot, full flash encryption, automatic migration, key burning, OTA authentication or sanitization claim. Flash extraction and arbitrary firmware replacement are different threats. Encrypted profiles leave HTTP transport and Agenda privacy unresolved.

Do not OTA across layouts, install stale fallback slots after enrollment, use dump cleanup on secure_nvs, or apply a padded merged image expecting to preserve data. Windows -Target deployment is blocked pending layout review. External flashing and older firmware bypass the new safeguards. Assets remain separate at 0x910000.

[Media operation and format](MEDIA_LIBRARY.md) covers controls, path checks, traversal, limits, ownership and recovery. No complete card scan on startup. Playback stops during index mutation. Folder pages use numeric prefix ordering. All-track order follows FAT traversal. Update streams a complete inventory, compares path, size, format and time via CRC, and skips publication on an unchanged inventory. Rebuild republishes. File names substitute for tags. No artwork, metadata extraction, playlists or new codecs. No driver-independent guarantee for undetectable swaps, corrupted FAT chains or torn media. Keep originals elsewhere.

## Review and tests

Separate session-diff review against aad1770 covered credential and key paths, boot and recovery, map symbols, SD ownership and locking, parser bounds, untrusted files, publication failure, display geometry, audio handoff and resources. Findings and corrections include

- The SDK provider generation path references an eFuse write. Direct hardware HMAC avoids registration. Verified storage symbols and absence of linked generation functions. A lost enrollment verifier could have allowed a new development image to reopen ordinary storage. Added a purpose check and shut Wi-Fi off on startup storage faults.
- A collection CRC over records including their own CRC can hide changes. Excluded the four checksum bytes per record and verified timestamp-only replacement. A stale-file fixture originally modified a different page and now targets the selected row.
- Decoder last-frame stalls also signal EOF. Require decoded samples and a drained buffer or recognized ID3 tail with no reported decode/read error. Defer advancement across owner turns for stop, close, radio takeover and eject. Treat ambiguous endings conservatively. Physical file compatibility and actual callback ordering are pending.
- A slow driver must never imply safe removal. Add a delayed warning and keep the barrier active. Uncertain close or unmount requires restart. Synthetic MD-349 taps are now blocked because they can trigger writes. Recheck user feedback and timing on hardware.

Host commands at repository root

```powershell
python tools/check_regressions.py
python tools/check_native.py
node tools/check_agenda.js
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/check_compiler_log.ps1
python tools/check_crash_privacy.py
python tools/check_storage_elf.py
python tools/check_artifacts.py
git diff --check
```

MSVC compiles production logic with simulated peripherals in both storage modes. Media tests use in-memory synthetic FAT calls. They cover >128 tracks and the 10,000-record cap, traversal and pagination, stale files, malformed paths/headers, active/paused eject, missing card, delayed/failed teardown, radio ownership, cancellation, full/read-only media, interrupted staging, generation recovery, corrupt data, sequence and playback modes. These do not simulate actual IDF flash encryption, eFuse state, FatFs internals, FreeRTOS races, analog audio or physical power failure. No private data used.

## Build evidence

All listed checks passed on the final sources. Python ran seven regression groups. Git reported Windows line-ending conversion advisories. Compiler warnings found in the retained logs numbered zero. The intentional development-mode PowerShell warning identifies plaintext storage. Compiler log retention remains capped at 4 MiB across the active and saved paths. No compiler logs were copied into the archives.

Native Windows PowerShell 5.1, Arduino CLI 1.6.0, ESP32 3.3.12 / IDF 5.5.5, Python 3.14.6, esptool 5.7.0, U8g2 2.36.18, WiFiManager 2.0.17, SensorLib 0.3.1, vendored Audio 3.4.4 and QRCode 0.0.1. No dependency or global changes. Used the original ESP32-S3 16M OPI PSRAM CDC build flags and decoder exclusions. No change to build.sh. Windows sandbox restrictions required native execution for Python, MSVC, Xtensa, build and Git operations.

Both final builds use aa5d251586b77bb748dd408b91d459592d3e7f94, ID v2.0.3-28-gaa5d251, Agenda enabled, no secrets.h. The subsequent handoff commit changes documentation and adds a bootloader hash check only. Resolve its exact ID with `git log -1 --format=%H --diff-filter=A -- docs/Phosphor_Codex_Day3_Final_Integration_Report.md`. Earlier security and pre-correction builds and hashes are in DEVNOTES sections 26 and 29. Only the initial partition change used -Clean.

| Windows command | Compile seconds | Total seconds | Archive |
|---|---:|---:|---|
| `.\build.ps1 -SkipLibraryInstall` | 560.42 | 562.85 | .git/development-aa5d251 |
| `.\build.ps1 -SkipLibraryInstall -ProtectedKey 0` | 557.46 | 559.77 | .git/protected-aa5d251 and active build |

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

See each archive's SHA256SUMS for ELF, map, bootstrap, configuration and source hashes. The archives do not travel with Git. Keep verified copies before replacing the checkout.

## Next actions and release blockers

1. Confirm hardware and obtain separate approval. Use [hardware arrival](HARDWARE_ARRIVAL.md) with the archived section 24 baseline first. Review dump privacy and serial output before any disposable credential trial.
2. Follow the [physical test plan](PHYSICAL_TEST_PLAN.md). Check display, touch, V2, power, RTC, network recovery, Improv, portal, profile reset, media, radio, browser privacy, soak and measured resource margins. No real data.
3. Separately approve partition installation, device selection, provisioning and preserving recovery before hardware-backed tests. Resolve OTA/admin authentication, real encrypted persistence, private Agenda handling and release authorization. No automatic release or deployment.
