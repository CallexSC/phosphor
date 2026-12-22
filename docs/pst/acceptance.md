# FT-01 · decision and qualification plan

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
