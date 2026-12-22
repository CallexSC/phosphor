# FT-01 · installation evidence and safety specification

## What the repository establishes

[Round 4](../ROUND4_ACCEPTANCE.md) documents both component installation and selective writes. [Round 10](../ROUND10_ACCEPTANCE.md) records matching backups. [Round 11](../ROUND11_ACCEPTANCE.md) records independent readback. [Round 7E](../DEVNOTES_Phosphor.md) records owner-reported app and assets hash verification, successful boot and LABWAVY Rev1.1, ESP32-S3 QFN56 v0.2, 40 MHz crystal, USB Serial/JTAG, 16 MiB quad flash and 8 MiB embedded PSRAM. These observations apply to that unit. The 80 MHz flash setting is separate from crystal frequency.

[Waveshare](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.49) identifies Rev1.1 as V2. [Touch349Board.cpp](../../firmware/src/boards/touch349/Touch349Board.cpp) supports V1 and V2 with different BL/INT and reset/TE wiring, using panel pulses on GPIO21. A ROM ID cannot reproduce that test. Qualify only V2 Case A, S3 rev 0.2, OPI PSRAM 8 MiB and 16 MiB flash initially. Require trusted unit inventory tied to chip identity plus owner confirmation of revision and case. A photo, USB ID or flash size alone cannot prove this. V1, Case B, clones and unknown revisions await separate validation.

### Current map

[Custom CSV](../../firmware/partitions.csv), local build/partitions.csv, build/flash_args and [build.ps1](../../build.ps1) govern. Ignore generic FQBN slot labels. Hex byte boundaries are half-open. The first two entries are reserved windows, not payload lengths.

|Region|Start|End exclusive|Length|Write rule|
|---|---:|---:|---:|---|
|S3 bootloader|000000|008000|8000|Full component set only|
|Table|008000|009000|1000|Full, identical approved map only|
|nvs|009000|00E000|5000|Keep settings, enrollment verifier and ordinary profiles|
|otadata|00E000|010000|2000|Full reseeds with boot_app0.bin, partial preserves both sectors|
|app0 / ota_0|010000|490000|480000|Full target or confirmed selected partial|
|app1 / ota_1|490000|910000|480000|Selected partial only|
|assets / data 40|910000|F10000|600000|Separate pack|
|ffat / data fat|F10000|FF0000|E0000|Preserve LittleFS, including private user data|
|secure_nvs|FF0000|1000000|10000|Preserve protected profile store|

[Settings.cpp](../../firmware/src/boards/touch349/gadget/Settings.cpp) mounts LittleFS by label. The old 3 MiB slot map with filesystem at 610000 and the older dump use at FF0000 are incompatible. Reject migration. Never format. App boot behavior may change stored data even when the host preserves sectors.

Local build matches R7D development. Measured bootloader 19,968 B, partition binary 3,072 B, selector 8,192 B, app 2,268,464 B, assets 1,275,184 B. Both firmware.ino.merged.bin and phosphor-full.bin are 16,777,216 B with the same digest. The merged firmware has padding across data regions and omits the separate pack. **Reject it as a write input.** R7D/build/{development,protected} each contain firmware.ino.bin, phosphor-full.bin, assets.bin and logs. They lack the separate full-install boot components. Require independently authenticated matching components from the build owner. Never mix archive and working files based on names.

SHA-256 evidence for R7D, also recorded in firmware §76

|File|Digest|
|---|---|
|Development app|184d7f55f1dad413f4febe179162359d1d58ea86c13f03d6c0ad53baa60411e7|
|Development merged|c235bbfb4f21481335addc8d7e81324b1b7d9f2d65e8620c3d0796a295443e65|
|Protected app|80f3472d332dfc2e4d11a758688b3f23439aaf70468887e1e1e4d47a386026cd|
|Protected merged|448e30ca87e5765627d22cc6c6a737ffd6f4a435eac84fb54d0a02e2adcfcf73|
|Both packs|57e9069293dae441290ff25b9e95725df9502fb29d2bab60cc1dc9aee5c0f86b|

### Lab procedure crosswalk

The owner supplied LABWAVY_Partial_Flash_Procedure.txt as evidence. No steps executed. Steps 1–5 used PowerShell port snapshots, manual selection and a timestamped private WavyBackups folder. COM5 and the Round 13 path were examples. Steps 6–9 used flash-id, two independent 921600 baud no-reset reads from zero of 0x1000000 bytes (flash-full.bin and flash-verify.bin), then Get-FileHash SHA256. Steps 10–12 calculated package hashes and compared exactly the candidate pack length at 0x910000. Steps 13–15 wrote app0 with DIO/80m/16MB, then assets separately at 460800 baud with no-reset, then run. Compare before deciding whether the second write is necessary. A printed hash needs a trusted comparison. The script documents neither automatic stop on mismatch nor independent slot, security or post-write validation. PST must enforce those gates. A no-reset after setting alone does not prevent a subsequent reconnect from resetting the board.

No demonstrated general full-restore qualification found. The following workflows are proposals.

## Device and security evidence

1. Explain that entering download mode can reset the running unit. Obtain consent, stable power, close monitors and disconnect other candidates. Use [pyserial list_ports](https://pyserial.readthedocs.io/en/latest/tools.html) for settled connected, unplugged and returned snapshots. Diff device instances with VID/PID, serial when reliable, topology and interface. Group composite interfaces. Neither serial absence nor boot-mode PID changes justify guessing. Show evidence, allow manual candidate selection, require fresh verification. Multiple changes or another ESP require isolation and repeat. If missing, try a known data cable and direct port, inspect Device Manager and the board-specific driver. Offer documented BOOT held through RESET then release BOOT only after confirming board instructions. Never auto-install drivers or probe every port.
2. Lock a single session. Start with ROM-only [security information](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/advanced-commands.html) using get-security-info without a stub. Record supported fields and provenance. On permitted open devices use chip family/revision, read-mac and flash-id, match inventory and recheck identity after every reconnect and immediately before write. Store a digest of a canonical chip identifier privately. It is linkable and cannot authenticate a hostile device. Missing, busy, conflicting or changing evidence stops the operation.
3. Where permitted, read only named public eFuse fields via a reviewed read-only adapter. Inspect SECURE_BOOT_EN, trusted key digest slots and revocations, SPI_BOOT_CRYPT_CNT and protections, SECURE_VERSION, DIS_DOWNLOAD_MODE, ENABLE_SECURITY_DOWNLOAD, download encryption restrictions, USB Serial/JTAG and USB OTG download disables, HMAC purpose and lock flags. No raw eFuse dumps, secret blocks, burn commands or force flags. Compare to the pinned S3 field map. ROM summary alone may omit fields. Failure to connect cannot distinguish driver, cable and fuse state. Mark absent evidence unknown. [Secure download](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/serial-protocol.html) can permit limited writes while preventing ordinary reads and stub use. UART and native USB availability differ. Do not switch interfaces to evade restrictions.
4. Inspect the authenticated package and the installed table, boot and both OTA records. Validate table checksum, entries including flags, expected layout and bootloader hash. Follow the [IDF boot selection and rollback rules](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html) for the exact installed bootloader, including CRC, sequence, validity and pending verification. Reject inconsistent, erased or ambiguous selection without independent qualified evidence. Confirm selected image and boot history. No inactive-slot shortcut. Check image target, revision range, secure version floor, lengths, checksums and any required signatures against authorized non-revoked keys. A binary header or signature block cannot prove absence of first-boot fuse writes, erasure, migration, key changes or later arbitrary behavior. Require reviewed source/build provenance and explicit signed declarations for bootloader and app.
5. The inspected build/sdkconfig enables app rollback, with anti-rollback, Secure Boot, whole-flash encryption and default NVS encryption off. It cannot describe live fuses. [ProfileStore](../../firmware/src/core/ProfileStore.cpp) development uses ordinary phos-net and refuses HMAC_UP or enrollment markers. ProtectedKey 0 in R7D requires externally enrolled block 0. [ProtectedStore](../../firmware/src/core/ProtectedStore.h) checks purpose, locks, seal in nvs, absent legacy profiles, schema and device-derived keys for secure_nvs. The partition flag is clear despite application-level encryption. PST cannot prove seal validity by reading purpose or ciphertext. Require trusted enrollment and matching successful runtime evidence. Never export keys, synthesize enrollment, downgrade, or assume Wi-Fi protection covers Agenda or the rest of flash.

### Compatibility policy

All eligible rows still require a matching backup, stable session, explicit final confirmation and qualified recovery path. More restrictive rows win. Unknown means blocked for writing. Read-only archive is possible only when identity, consent, privacy and allowed full read access are established.

|Current → intended|Decision|Reason and recovery limit|
|---|---|---|
|Known development → same-policy development|Eligible after qualification|No first-boot transition. Verify boot, slot and pack|
|Development → protected|Block|Enrollment and clean storage prerequisite. No automatic migration|
|Protected profiles → same protected policy|Hold until separately qualified, then extra acknowledgment|Same unit, seal, HMAC slot, locks, schema and open backup/recovery required. Lost seal can disable profiles|
|Protected → development|Block|Enrollment guards and plaintext exposure risk|
|Secure Boot or whole-flash encryption → any|Block in v1|Signature chain, key revocation, per-address encryption and recovery require dedicated qualification|
|Known same-unit backup, unchanged epoch|Eligible only for authenticated qualified development restore with extra acknowledgment|Current settings will be replaced. No eFuse rollback|
|Another unit, unknown origin or altered backup|Block|Personal data, identity and keys may differ|
|Before an enrollment, key or version transition|Block across transition|Older signatures, profile state or version may no longer work|
|After transition|Archive only unless current policy independently qualifies|Recapture alone cannot establish compatible recovery|
|Unknown third-party binary or unsigned manifest|Block both modes|Allow offline inspection only. Future developer trust enrollment needs independent review|
|Wrong map, capacity, revision, signer, secure version or dependencies|Block|No override or automatic conversion|
|Unknown state, restricted reads, disabled download, failed backup or verification|Block|Preserve evidence and seek maintainer-supported service|
|Declared or inferred security change on boot|Block in v1 and show specific warning|A future approved path would also require separate informed acknowledgment|

[Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html) may permanently limit bootable signers. [Flash encryption](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/security/flash-encryption.html) can transform bytes on first boot and restrict later downloads. Raising the anti-rollback floor can invalidate older images. Show detected before/after fields, relevant prior backups at risk, device and address dependencies, future access and irreversible effects before any confirmation. Unknown transitions fail closed. No blanket statement that all backups fail. Acknowledgment dismisses a block. For devices without allowed backups, refer to separately qualified manufacturer or maintainer service. No PST exception, OTA fallback or authorized provisioning.

## Manifest trust and planning

[Package draft](firmware.schema.json) and [backup draft](backup.schema.json) use byte integers and lowercase SHA-256. Validate bounded UTF-8 before parsing (proposed 128 KiB, depth 12), reject BOM, duplicate keys, floats, trailing content, unknown versions and properties. Require UTC format validation. Use plain local directories, regular basename files only, no archives, alternate streams, Windows reserved names, case aliases, hardlinks, redirections or reparse traversal. Stage private immutable copies, bind the plan to file handles and hashes, recheck after confirmation. No package commands or scripts.

Verify a detached signature over exact manifest bytes with an offline pinned publisher key and established library, proposed Ed25519. Bind signer ID, product scope, version and revocations to an owner-reviewed trust list. Update keys through reviewed signed releases. Offline revocation knowledge can age. SHA-256 verifies content only relative to the manifest. ESP image signing, package signatures and Windows code signing are independent. Require a separate authenticated local backup receipt binding exact manifest, observation record and payload hash, proposed OS-protected local signing key with trusted public fingerprint stored separately. Missing trust after PC loss means archive-only until a separately approved recovery trust process exists. No silent key replacement.

Require complete known map, matching component hashes, exact role sets, unique filenames and roles, legal plan and supported PST version. App0 and app1 are alternative placements and must be individually authorized. A plan must match its declared prerequisites and post-boot state. Reject unknown, contradictory or undeclared changes. For backups require both digests equal, coverage exactly [0,16777216), private observation record matching digest, same chip, security epoch (key identity, enrollment, locks, version floor and download policy), known layout and validated contents. Null map or unknown firmware permits archival only. Never trust an eligibility field alone.

For each payload compute end with checked arithmetic. Require positive size, allowed start, end within role and flash, no duplicate, overlap or forbidden gap fill. Expand to 4096-byte erase sectors per [esptool basic commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html). Reject any sector intersection with another role or preserved data. Show erased tails, require approved padding and exact post-image, disable implicit header changes, mass erase and merged padding. Compare all unselected bytes against the backup before reboot.

## Transaction and recovery

1. **Backup Device.** State privacy risk. Prefer a private non-synced encrypted local volume with user-only ACLs. Verify free space for both 16 MiB reads plus staging, logs, verification and margin. Create exclusive timestamp plus random directory. In stable download mode perform two independent full reads without intervening application boot. Check process results, exact lengths, SHA-256 equality, flush and reopen saved data, verify metadata and receipt then atomically publish. Mark partials incomplete, never overwrite. Minimize redundant private copies. No secure deletion guarantee. No microSD, eFuse or key coverage.
2. **Guided or manual flash.** Guided selects an eligible signed plan. Manual chooses candidate port, signed package and permitted subset only. Validate identity, package and security before backup, derive installed state from verified reads, compare boot and pack bytes and rerun all gates. For partial, replace confirmed selected app in place and include assets only if needed and authorized. Asset-only needs explicit compatible app evidence. Preserve selector and other slot. Full replaces bootloader, table, selector, app0 and assets only, selecting app0 on qualified map. Preserve app1 and stores. Show exact ranges, affected settings, risk, backup receipt and device suffix. Require explicit selection and typed suffix with an accessible equivalent. Default Cancel. Invalidate confirmation on any change.
3. **Restore Backup.** Validate original receipt and historical firmware provenance including first boot policy. Require a new verified snapshot of the current unit before overwrite. Reject even emergency restore when this fails. Compare all sectors against the authenticated original. Display every replacement including settings, both slots, selector and private stores. Require explicit full-state replacement consent. Only qualified same-map development recovery, with every affected sector approved. Never pass an arbitrary dump to a firmware workflow.
4. **Commit and verify.** Persist a private write-intent journal before the first possible erase. Keep the device in loader mode between approved components. Require backend success and tool verification plus independent full readback against expected bytes and SHA-256 before controlled restart. For encrypted flash, raw ciphertext cannot establish plaintext equality. Future support requires authorized device-side verification and signed boot evidence plus a qualified backup route. Distinguish write verified from boot confirmed. Check About version, assets, selected slot, retained settings and connectivity after boot. Missing evidence remains pending.
5. **Cancellation.** Cancel safely during planning and between reads. Before erase, close cleanly and invalidate stale sessions. After intent, defer stop to the next safe component boundary. No kill, unplug prompt, blind retry, automatic reset or resume. Freeze the journal on disconnect, crash, mismatch or restart. Show “Device may be incomplete. Maintain stable power. Keep your backup. Do not boot or repeat the write.” Offer log export and guided re-identification. Require fresh gates for any recovery. A broken boot chain, unreadable state or inability to back up means maintainer escalation. Preserve the last known good copy separately.
