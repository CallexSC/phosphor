# FT-01B · findings and evidence

Review against FT-01 at 550f89b. This round revises the specification and visual prototypes. Its tests exercise draft constraints and examples only. Implementation and release require separate acceptance.

|Finding|Disposition and remaining proof|
|---|---|
|H01, M02|[Three choices](installation.md) and signed plan constraints. Full keep is the default full option. No partial reset.|
|H02|Define byte preservation and post-boot acceptance separately. Account for Arduino NVS recovery and LittleFS rescue. Validate exact release pairs on a lab unit.|
|H03|[Incident recovery](installation.md#interrupted-installation) separates unit identity, original A and incident B. A damaged app alone no longer deadlocks recovery. Unreadable state still blocks.|
|H04, M04|One bundled publisher key for the gift, no service. Separate private local receipts with independently retained fingerprint for transfer. Key custody, signed artifacts and cross-PC verification still required.|
|H05|Define five exact components, separate assets and explicit clean footprint. Existing development files agree. No signed release bundle produced.|
|M01|Exactly 16,777,216 bytes at zero. Null identity of firmware, layout or table implies archive-only. Require digest equality and evidence independently of schema.|
|M03|Exact signed installed app size, digest and selected slot required for assets-only.|
|M05|See [lab mapping](safety.md#lab-procedure-crosswalk) and enforcement below.|
|M06|Same-unit protected qualification checklist in installation.md. Enrollment and protected reset remain outside ordinary maintenance.|
|M07, L05|Resolver and license inventory below. Actual frozen bundle audit and clean machine testing remain release gates.|
|M08|[Proofs 12–17](previews.html#p12) show full choice, successful backup, clean confirmation, interrupted installation, restore review and blocked recovery.|
|M09, L02–04|[Corrected Proposal A](case-a.svg), right USB-C, upper-right buttons, connected outlines, Wavy control details and progressive replay. Reproduce with [proofs.py](proofs.py).|
|L01|120×36 preferred, 80×24 compact minimum proposed. Windows console buffer passed. Visible host tests remain open.|

## Lab parity and failure checks

|Owner procedure|Future enforceable decision|
|---|---|
|1–5|Select signed directory and unique private output. Require candidate disappearance, return and independent positive chip identification. No remembered COM5.|
|6|Stop on flash-ID error, wrong capacity, mismatched chip or uncertain security.|
|7–9|Two independent 16 MiB reads, no intervening application run, 921600 candidate. Check both exit codes, lengths, SHA-256 equality, durable receipt and fresh disk reads before opening consent.|
|10–12|Use authenticated release identity, rehash components, compare the exact pack slice at 0x910000. A printed digest alone is insufficient.|
|13–14|460800 candidate. Check map, selector and active image. Lab app0 offset is conditional. Preserve boot configuration for partial writes. No implicit app header rewrite. Matching assets are skipped. No reset between operations.|
|15|Require tool success, independent expected-byte readback and preserved-region comparison before restart. Verify startup and settings separately.|

PowerShell 7.7 Test-Json passed 19 positive and negative checks on the two drafts, including full and plan-level examples, clean/keep conflicts, wrong slot, missing installed app evidence, partial reset, protected reset, incident restore and incorrect backup bounds. Synthetic document shapes do not establish cryptographic trust, hash equality or physical compatibility.

A paper policy model enumerated 128 combinations of current app recognizable, same identity, known compatible security, authenticated A, verified B, valid incident intent and damage inside bounds. Exactly two reach restore review, one with each app-recognition value. The other 126 stop. Five synthetic sector-set examples allowed subsets of sectors 16–18 and rejected differences outside. This is a consistency check, with no operational recovery software. Test forged or stale journals, power loss and real loader behavior later.

## Windows evidence

Each of 23 screens was written to and read back from an isolated hidden native Windows console using wide-character buffer APIs, at 120×36. The HTML replay was exercised through 40 timer ticks with 36 distinct poses and a matching final frame. The visual exports simulate Consolas. A console buffer check cannot confirm glyph appearance, input, mouse selection, screen reader behavior or actual Textual performance. Before accepting FT-04, exercise Windows Terminal and conhost at 100%, 125% and 150% scaling, including 80×24, resize mid-confirmation and monochrome. No system profiles changed.

### Preliminary resolver inventory

Pip dry run with isolated settings, ignore-installed, no cache and binary-only candidates on Windows AMD64. [Packaging assessment and wheel hash](design.md). For redirected subprocess reports use explicit UTF-8. A CP1252 dry-run report failed on non-ASCII package metadata. UTF-8 succeeded. Test this in the worker and avoid forwarding untrusted text.

These are package metadata declarations for the 34 selected distributions including build tools. Resolve exact grants and notices in the actual artifacts, native libraries and optional resources before shipping.

|Declared license family|Candidates|
|---|---|
|GPL-2.0-or-later|esptool 5.7.0|
|GPL with packaging exception|PyInstaller 6.22.0|
|Multiple classifiers, inspect individual grants|pyinstaller-hooks-contrib 2026.11|
|MIT|rich-click 1.9.9, textual 8.2.0, jsonschema 4.25.1, PyYAML 6.0.3, platformdirs 4.16.0, attrs 26.1.0, jsonschema-specifications 2025.9.1, markdown-it-py 4.4.0, mdurl 0.1.2, linkify-it-py 2.2.3, pefile 2024.8.26, referencing 0.37.0, rich 15.0.0, rpds-py 2026.9.1, setuptools 84.2.1, altgraph 0.17.5, mdit-py-plugins 0.8.0|
|MIT-0|cffi 2.1.1|
|BSD unspecified|pyserial 3.5, intelhex 2.3.0, colorama 0.4.6|
|BSD-3-Clause|click 8.5.1, pywin32-ctypes 0.2.3, websockets 17.4, pycparser 3.12|
|BSD-2-Clause|Pygments 2.21.1|
|Apache-2.0|esp-pylib 1.2.1|
|Apache-2.0 or BSD|cryptography 51.0.1 (3-Clause), packaging 26.4 (2-Clause)|
|PSF-2.0|typing_extensions 4.16.0|
|Public domain claim, verify fallback|reedsolo 1.7.0|

No dependency was installed. An isolated resolver pass is not a tested executable. Keep the offline manual, local notices, matching source and signed release checklist in FT-05. Exclude rights-uncleared material from redistribution.
