# FT-01 · decision and qualification plan

## FT-06B · corrective acceptance

PST 0.2.0-dev.2 practice ZIP built from the files committed in ce42f3e. Size 23,454,080 bytes. SHA-256 `715f0ac52d2ce8124795fa9d88361a163d20f9894ec47893ac8113083ddffce5`. Local evaluation only.

* C02, H02 and H03. The simulator resumed a trusted restore after interruption with archive-only A. The service rejected missing loss consent and a changed failed range. The private incident locator recovered a customized folder after preferences corruption. This locator applies to new incidents on the same Windows profile. Existing incidents without that locator may require maintainer assistance.
* H01 and H04. One immutable practice package served both full plans and all three partial selections. A backup with an unrecognized app displayed archive-only status and could not be restored.
* C01 and H05. Historical development archive and deployment records support a candidate source release. The older section 24 recovery copy has a coredump partition where current firmware expects secure storage. Do not substitute it. Historical security summaries lack the exact control words and flash ID required to reconstruct the live epoch. Identification uses a separately pinned chip digest, USB-C and physical ROM entry, then checks the selector and public controls. The reported selector alone is insufficient to confirm successful startup. No real unit record, firmware package or executable for physical use was created. Production and identification paths were tested with fakes and signed synthetic files only.
* M01–M05 and L01–L03. Advanced package digest, per-request independent receipt trust, alternate suffix selector, eligibility, numbered Help and security summaries are implemented. The transcript uses direct API calls and private-directory helper results. Native streams remain suppressed to avoid disclosing secrets. The version and SHA-256 dependency locks cover 35 downloaded inputs. Offline pip hash validation passed.
* M06. The full suite passed 61 checks in 101.512 s. Fresh extraction on the development host verified 1,005 hashes and 20 manual references. Two extracted self-tests took 5.93 and 5.28 seconds. A separate PowerShell-only extraction and verification passed on that host. A clean VM was unavailable. No Windows feature or global configuration was changed.

For clean Windows qualification, copy the exact practice ZIP and [Verify-Practice.ps1](../../companion/Verify-Practice.ps1) to a fresh offline Windows 11 x64 VM. Run the script with -Archive pointing to that ZIP as an ordinary user. It retains a new extraction under TEMP. Check launch, USB-free simulated flows, clipboard, keyboard and mouse, screen reader, console scaling, warning visibility and endpoint protection in the VM. Record OS version and results separately. The packaged inventory includes Python, OpenSSL, libffi and Microsoft runtime DLLs. Native license review, dependency source obligations, artwork clearance and publisher authentication remain release gates. Physical testing requires separate permission.

## FT-06 · local practice acceptance, 22 December 2026

**Simulated workflows passed. Physical release remains unqualified.** Tested FT-05 source at 677c1e9 on Windows 11 x64 build 26100 with CPython 3.14.6. PST 0.2.0-dev.1 practice ZIP is 23,384,162 bytes. Its SHA-256 is `d733f441d449da9d064105e0fe2fcf8b91af45ea8e1e35de555de6ade4e9fc72`. This digest identifies a local evaluation artifact. It is not a publisher signature.

|Evidence|Result|
|---|---|
|Regression discovery|52 tests in 82.616 s passed, including synthetic ROM, package and backup tampering, cancellation, same-unit restore, interrupted recovery, lease handling, private Windows vault, renderer and terminal integration|
|Additional profile suite|3 passed in 5.486 s. Repeated risk gate at 80×24 with keyboard input, corrupt preferences with incident retained, portable preferences, path separation and unique log names|
|Installation coverage|Guided partial and both individual components, full keep and restore, interrupted clean with A restore, worker restart with clean completion and subsequent matching update. No device discovery or real firmware inputs|
|Packaging|Source and frozen self-tests passed. Fresh extraction to a Unicode path with spaces. Verified ZIP CRC, 998 file hashes, 20 manual references and four SVGs. Windows System32 alone on PATH. Two complete extracted self-tests took 5.17 and 4.49 s including backup and simulated readback|

Run from the checkout in the locked isolated Windows environment. The acceptance script checks this exact archive before extracting. A fresh build will have a different hash due to new simulation receipts, screenshot timestamps and packaging metadata.

```powershell
$env:PYTHONPATH = "$PWD\companion\src;$PWD\companion\tests"
python -B -X utf8 -m unittest discover -s companion/tests
python -B -X utf8 companion/accept_windows.py $PracticeZipPath
```

The worker calls Python methods directly. The log records operation phases, API names, range and progress data, backend version, verification and sanitized failure text. There is no shell flash command or per-method process exit code. Raw loader output, Windows ACL helper streams, keys, private paths and serial frames are deliberately excluded. Keep logs private even in practice.

This was a fresh extraction on the development host. Clean Windows VM, real console fonts and clipboard behavior, assistive technology, endpoint protection, signing, redistribution clearance, hardware and security commissioning remain open. No live port enumeration, physical tests, firmware changes, release or distribution. Keep the hardware adapter excluded from this package. The original qualification matrix below remains a plan, including cases beyond this run.

## FT-01B review update

Proposal A approved with orientation correction. See [installation and recovery](installation.md), [updated proofs](previews.html) and [review evidence](review.md). FT-02 requires new approval. Keep the existing safety gates.

## Owner gates

1. Review the revised right-side terminal approximation, destructive confirmation, backup and incident screens. Proposal A remains the approved illustration.
2. Confirm Windows x64 baseline, independent version, proposed license, one-directory ZIP and offline package trust owner. Resolve source and artwork rights separately. Keep firmware out of the bundle until cleared.
3. Approve or revise the initial restriction to inventory-confirmed V2 Case A development units and reviewed signed components. Obtain a trusted board inventory, exact boot/OTA validation fixtures, complete build component provenance and signer lifecycle. Existing archives alone cannot supply this.
4. Test the proposed separate printed public-key fingerprint across PC loss. Confirm privacy/storage expectations. Unavailable trust blocks restore. No general restore path has been physically demonstrated.
5. Keep protected maintenance pending enrollment and runtime evidence, independently validated backup and recovery access. No first-boot security changes, third-party overrides or provisioning authorized. Future physical work needs separate authorization.

## Sequence

|Round|Exit evidence|
|---|---|
|FT-01 design|Owner accepts policy, scope and visual proofs. Current stop|
|FT-02 backend|Start with read-only adapters and fake transport. Review schemas, signatures, state machine, backup and incident journal before enabling any write implementation. Require no-write invariants, restore and readback simulations|
|FT-03 terminal|All workflows, manual parity, risk gate, settings, log and accessible navigation pass with simulated transport|
|FT-04 visuals|Approved cell renderer, motion, themes, resize, host contrast and responsiveness pass on FT-03 screens|
|FT-05 distribution|Offline manual and Help agree, all rights resolved, locked build, inventory, sources and clean ZIP smoke test|
|FT-06 acceptance|Repeat failure suite and isolated clean Windows tests, then separately approved LABWAVY qualification and owner release decision|
|FT-07 deferred|Native Linux and macOS builds, permissions, device identity, signing, terminal and hardware qualification|

Share FT-03/04 fixtures and one UI integration run while retaining separate functional and visual sign-offs. Reuse the exact FT-05 ZIP digest for FT-06. Never merge safety review, hardware authorization or release decision. Defer advanced third-party trust, additional boards, encrypted maintenance and migrations for separate decisions. Browser flashing excluded. Firmware manual follows PST separately.

## Test matrix

Future tests only. Use synthetic flash, nonpersonal fixtures, virtual serial and child-process fault injection. Run both guided and manual entry. Assert exact ordered calls, state transitions and persisted evidence. For every rejected plan assert **zero erase, write, provisioning and automatic boot calls**. For completed plans compare the entire simulated flash including sector tails and prove the second device stayed unchanged.

|ID|Fixture or stimulus|Required result|
|---|---|---|
|P01|Missing component, truncation, bit flip, wrong SHA-256, post-review swap|Invalidate package and consent|
|P02|Malformed JSON, duplicate keys, unknown version/field, oversized input, traversal, reserved path, symlink|Reject before file use|
|P03|Rehashed malicious package, unsigned, wrong or revoked signer, changed receipt|Block even with matching file hashes|
|P04|Invalid offsets, integer overflow, overlap, sector-only overlap, out of bounds, padded merged file|Reject with affected region|
|P05|Wrong chip/revision, wrong capacity, incompatible map, unexpected selector or pending rollback|Stop before plan|
|D01|Multiple ESPs, unrelated USB churn, changed COM, duplicated or absent serial, wrong identity after reconnect|Require unambiguous re-identification|
|D02|Missing driver, charge-only cable, busy port, boot-mode change, unplug during inspection|Explain probable causes, release lock, no automatic port switch|
|S01|Unknown fields, secure download, blocked USB, encryption, Secure Boot, missing enrollment|Display evidence gaps and precise blocks|
|S02|Declared first-boot changes, contradictory claims, revoked boot key, secure version below floor|Specific transition warning, no override|
|B01|Low space, unwritable or inaccessible folders, collision, second instance|Fail safely, no overwritten copy|
|B02|Disconnect, partial read, independent mismatch, flush/reopen failure, bad receipt|Mark incomplete, no authorization|
|B03|Other chip, older epoch, missing trusted key, incompatible restore, failed current backup|Keep both archives unchanged|
|W01|Selected app0 and app1, identical/different pack, assets-only and full component sets|Correct authorized ranges and unchanged retained data|
|W02|Cancel at each boundary, interrupt each sector, kill worker, lose UI, restart with journal|Safe stop before mutation or incomplete incident after intent, no blind resume|
|W03|Tool success but readback differs, preserved byte changed, stderr error, boot unavailable|Never show verified success without matching evidence|
|W04|Qualified same-chip simulated restore|New snapshot first, explicit data-loss consent, byte-exact result|
|L01|Interleaved streams, fragmented secret canaries, ANSI injection, flood, nonzero exit, export denied|Safe ordered transcript, zero canaries across all sinks, retry export|
|U01|Corrupt config, first launch and repeat, guide suppressed, keyboard-only, mouse-only, screen reader|Risk always gated, guide reachable, focus visible, all tasks possible|
|U02|Resize through minimum during warning and write, limited glyphs, 16/256/true color, six themes, motion off|No hidden confirmation or status loss, progress independent of animation|
|Z01|Clean standard-user offline Windows VM without tools, Unicode paths, extract ZIP, cold/warm runs|No downloads, full Help and notices, record startup times and security warnings|
|Z02|Windows Terminal, classic console, embedded host, clipboard unavailable|Record support per host, stable fallback or explicit unsupported state|
|B04|Transfer backup with pinned, changed or missing fingerprint|Only an independently authenticated receipt proceeds to normal restore gates|
|W05|Full keep versus full reset, incompatible stores, previous experimental firmware, pending migration, HMAC enrollment|Default keep. No automatic reset. Exclude protected reset. Verify settings after boot or report uncertainty|
|W06|Failed app or table under authenticated pending intent, altered sectors elsewhere, stale journal, B read failure and interrupted restore|Only bounded damage with complete A and B qualifies. Repeat snapshot on retry. Never boot an incomplete app|
|W07|Assets-only plan with wrong app digest, residual tails or incompatible selected slot|Check exact signed image length and hash independently, reject mismatches|
|H01|Separately authorized sacrificial LABWAVY with disposable data and independent recovery|Record inventory, two reads, selected slot, app and asset comparison, readback, cold boot, About and retained settings. Full and restore require separate consent|

Capture PST version, ZIP and fixture digests, OS/terminal, mode, expected/observed outcome and redacted evidence per case. Fail release on any unsafe call, unresolved rights, missing required host capability, secret exposure or unverified recovery claim. Keep destructive failures simulated. No live eFuse experiments.
## FT-07 · supervised LABWAVY acceptance

1. Verify the FinalRC ZIP against the independently supplied SHA-256. Extract fully on clean Windows x64 without developer tools. Run PST.exe --self-test then launch PST.exe. Check offline manual, keyboard, mouse and themes.
2. With separate owner authorization use only a known open Case A lab board with disposable settings, stable power and a known compatible build. Check settings after restart. Close serial tools. Hold BOOT through RESET and release BOOT. Follow three USB scans or enter the current ROM COM port.
3. Make a standalone backup. Check receipt, both hashes and restore eligibility. Save the fingerprint privately. Re-enter ROM for each session. Stop on any security or identity mismatch.
4. Choose Full Firmware Flash and Keep. Check suffix, package, selected slot, verified safety copy and ranges. Cancel once before consent. Repeat and approve under supervision. Require range and complete readback success. Verify actual restart, RC1 version, settings, Agenda and assets.
5. On disposable data test restore and compare original bytes before boot. Exercise guided Partial and separate assets then app. Test Clean last with extra loss consent. Separately supervise interruption and Recovery with stable power. Keep original backups and local profile. Verify security stays unchanged. Clear redistribution rights before sharing.
