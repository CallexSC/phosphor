# Phosphor Service Terminal · Christmas RC

Use the locked Windows environment below. From the repository root set PYTHONPATH to the absolute companion/src path. Use fresh absolute output paths outside Git. Each invocation generates a new ephemeral signing key and a matched set. Keep the public pins with the maintainer. Never mix sets.

```powershell
python -B companion/christmas.py C:\PST-GM
python -B companion/check_christmas.py C:\PST-GM
$pins = Get-Content C:\PST-GM.pins
python -B companion/package_windows.py C:\PST-RC commissioned C:\PST-GM @pins
```

Stop on any error. The commissioned Christmas build includes its package. It authorizes compatible open devices through the signed runtime policy and pins the security epoch locally on first use. No identification exchange. The fixed-unit workflow below applies to older v1 records. Use the illustrated manual in the extracted ZIP.

## Windows package

From a dedicated CPython 3.14.6 x64 virtual environment matching windows.lock, run `python -B companion/package_windows.py C:\PST-build-01` with a fresh writable destination outside the checkout. The default builder checks versions, freezes a console directory without serial support, renders local manual screenshots, tests the executable and creates a ZIP plus an internal file inventory. For reproducible dependency inputs use pip with --require-hashes --no-deps --no-build-isolation and windows-hashed.lock in the prepared isolated environment. The archive hashes pin the downloaded inputs. They do not authenticate their publisher or cover the installed Python runtime.

### Maintainer editions

These are source workflows for future separately authorized validation. The default remains practice. Never infer authority from a COM number, an untrusted package or the recipient's backup. Use an independently verified hardware inventory. No enrollment, security change or changed partition map is supported.

* The builder accepts an output directory followed by `identify CHIP_SHA256`. The latter is the digest used by transport._identity, computed from the independently recorded six-byte chip identity. This edition connects only after READ consent, uses a temporary loader and checks the public controls, partition map and selector. No installation mode. Confirm startup and storage separately. The report alone does not grant trust.
* Prepare unit.json as described below, including independently checked chip, current security epoch and all allowed installed and resulting combinations. Review the exact release manifest and component hashes against the build record. Include the two full plans, the guided app0 plus assets plan and both individual compatible plans. Use `python -m pst.commission DIRECTORY ENCRYPTED_PEM SIGNER UNIT_SHA256` and `python -m pst.release DIRECTORY ENCRYPTED_PEM MANIFEST_SHA256` with companion/src on PYTHONPATH. Keep the signing key outside both source and release directories.
* The builder accepts an output directory followed by `commissioned DIRECTORY PUBLIC_KEY_HEX SIGNER UNIT_SHA256 MANIFEST_SHA256`. Supply the 32-byte public key in hex, not its fingerprint. Only reviewed names enter the staged release. The compiled edition embeds the public pins and uses the bundled package by default. Keep the resulting unit-specific ZIP private. Self-test checks staged files offline. Actual USB and clean-machine qualification remain separate.
* Internal ZIP checksums detect damage. Publisher authentication, runtime licenses including native DLLs, corresponding source obligations and artwork clearance still require owner review before distribution.

Extract the ZIP fully. Launch PST.exe or run `PST.exe --self-test` for a temporary practice session. Open manual/index.html for illustrated help. The compiled practice worker cannot access esptool or pyserial. The source includes the guarded adapter for future qualification. This build is for local evaluation pending rights and hardware review.

FT-02B supersedes the earlier recovery details below. The private planned image is removed on verified or safely aborted closure. A durable final record makes closure restartable. Only a locally anchored signed prefix authorizes recovery. Preserve a matching single uncommitted tail for diagnosis, reject gaps or conflicts, and block new writes when an unresolved portable chain has no local anchor. No automatic reboot during reconciliation. If no write intent was committed, compare all bytes with A before abandoning preparation. A failed storage-health screen or missing positive health evidence makes a snapshot archive-only. The screen detects uniform storage, not every filesystem error.

Use recover() to review restoration or recover(original_signed_package_directory) to finish an interrupted full reset. The latter reauthenticates the same package and exact clean target, takes a fresh B and requires separate loss consent. Never restore an archive-only A. A previously active stub requires manually re-entering ROM with BOOT held through RESET. Both whole-operation and packet retries are set to one for the private worker. Unqualified lock bits remain blocked pending hardware evidence.

Maintainer commissioning is offline. Prepare unit.json from independent evidence as described below, review its exact SHA-256 separately and invoke python -m pst.commission with the record folder, encrypted Ed25519 PEM key path, signer ID and approved record digest. The password prompt stays local. Deliver only unit.json and unit.sig. Pin the public key and approved digest independently in the trusted distribution. Never distribute the private key. No unit or key is provisioned by this checkout.

Run `python companion/main.py` with the isolated environment. This checkout starts only the practice terminal. The worker simulates COM8, signs synthetic inputs and persists a simulated board in the practice profile. No customer key, commissioned unit, signed gift package or hardware acceptance is included. Keep the two [schemas](../docs/pst) alongside the source.

## Simulation

Use CPython 3.14.6 with [the direct dependencies](requirements.txt) already available in a dedicated environment. From the repository root in PowerShell, the following runs only synthetic device tests. No USB connection, firmware tree, package download or device backup is needed.

```powershell
python -B -c "import sys,unittest; sys.path[:0]=['companion/src','companion/tests']; result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.discover('companion/tests')); sys.exit(not result.wasSuccessful())"
```

The fake stores 16 MiB in RAM. Tests use disposable directories, generated signing keys and synthetic ESP images, partition metadata, app slots, settings and asset packs. Adapter tests replace the serial snapshot, ROM constructor, attach and write functions before invoking connect. The Windows-only storage test uses local DPAPI and checks ACLs on private temporary folders. It never uses the serial adapter.

## Worker integration contract

Only the trusted worker constructs Inventory, Vault and Service. Do not expose a Python object, general argument map, untrusted public key, raw address or transport through the future terminal interface. The temporary keys and fixture inventory are test-only. A production caller must supply independently verified commissioning and live evidence as described below.

1. Select one candidate using three settled port snapshots and candidate(), or a manually reviewed current port. Isolate other boards. A change in USB mode may require repeating the selection. Never use a COM label as authority. Before opening a link, get consent and require the device already be in the permitted ROM loader. Do not automatically reset a possibly interrupted unit.
2. Load separately signed unit.json plus raw unit.sig through inventory.commissioned with pinned publisher, signer ID and approved record digest. Obtain fresh board confirmation, known boot history and positive storage-health evidence from a trusted source. None of these are inferred from a package. Unknown health must disable keep. A missing boot history may be passed as None only for inspection or journaled recovery. The chip fingerprint is SHA-256 over the ASCII prefix pst-s3-v1: followed by the six base MAC bytes. The epoch digest covers canonical JSON of the open-v1 label, five public S3 control words and flash ID. Treat both fingerprints as private. No actual commissioning record is checked in.
3. Use separate private existing backup and state directories on local fixed storage. Initialize Vault with a stable application-owned state directory independent of user preferences. Protect the current-user key with DPAPI. Export only the receipt public fingerprint for safekeeping. Optional imported trusted fingerprints must be compared independently, never copied from an unverified archive. Backups and planned.bin contain sensitive contents, including possible plaintext credentials. ACL checks do not encrypt those files. Use a private encrypted, non-synced volume. Never send these files with support logs.
4. Use one exclusive Service context for one transport session. On a pending local incident, offer only investigation and recover. Maintain one stable state location across restarts. A conflicting, lost or stale journal needs maintainer review. No automatic replay. Use the same transaction methods for guided and manual requests.
5. backup() returns a private snapshot ID. prepare(folder) requests partial keep. prepare(folder, "full") requests full keep. prepare(folder, "full", "reset") requests clean. An optional roles tuple must match one signed plan exactly. restore(id) validates a trusted prior snapshot and backs up the current unit. recover() validates A and saves a fresh archive-only B for the incident. All write paths return Review before any erase. Only signed development packages are eligible.
6. Display Review.action, version, suffix, backup status, source and all half-open erase ranges. A clean install removes personal settings and the previous fallback slot. A restore replaces current data. Warn explicitly if the backup is archive-only. Keep review tokens off the command line and out of logs. Cancel, dismiss, disconnect or resize invalidates consent via invalidate(). Submit a fresh Consent with the matching action, token, typed suffix, explicit confirmation and separate data-loss acknowledgment for reset, restore or recovery. A failed consent is consumed.
7. Invoke commit once. It rereads inputs and all current flash before writing. Progress callbacks receive phase, UTC timestamp and measured counts where available. They must be nonblocking and must not re-enter the service. Set the cancellation predicate to stop during reading or at the next safe write boundary. A cancelled transfer needs a fresh loader session. Close on exceptions. Only display fixed Blocked reasons or generic sanitized OS errors. Never display raw exception payloads, serial frames or paths.
8. An already matching plan does not write or reboot. Readback success is reported as verified-boot-pending or verified-reset-unconfirmed. Verify boot, release, assets and retained settings separately. Do not report a successful boot from the write result. A failed write or readback preserves the incident. Maintain power and avoid starting incomplete firmware.

### Trusted inputs

- Commissioning JSON has exactly version (1), signer, hardware (the schema hardware object), chip, epoch, psram (8388608), unenrolled (true) and releases. Each release has name and lowercase SHA-256 fields boot (entire 32 KiB boot window), app (parsed exact image) and assets (exact pack). Include every reviewed source and result combination, including retained boot or assets. An unreviewed alternate boot image prevents ordinary keep and eligible restore. Do not derive authority by signing whatever happens to be connected.
- Use firmware.json and detached 64-byte Ed25519 firmware.sig over the exact bytes. Allowed component names appear in [package.py](src/pst/package.py). A second app placement uses firmware.ino.app1.bin with its own signed metadata. Supply a separate assets.bin. Reject merged or padded images as installation components. Sign only reviewed first-boot, bootloader and storage behavior.
- v1 plans and receipt details are defined in the [installation contract](../docs/pst/installation.md). The source checkout loads the schemas from docs/pst. Revalidate every receipt, component, sector and current device even after successful JSON validation. The schema alone cannot certify an image or recoverability.
- [Simulation fixtures](src/pst/simulation.py) illustrate structures and the two-step review flow. The worker emits structured operation events. Raw native output stays suppressed. No physical deployment is authorized by this document.
