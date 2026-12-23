# PHOSPHOR — Christmas Magic 2026 verification

**Date:** 23 December 2026. **Release:** Christmas-2026-RC1 / v2.0.3-126-g7134d85. Exact source commit: `7134d858b3adf13ff285afb1412578ae2b5eb2f9`.

## Deliverables

| File | Bytes | SHA-256 |
|---|---:|---|
| Phosphor_Christmas_Magic_2026.zip | 5,663,029 | `ee65d5aedab08a22656c3973e747f6d1964516d91904868eaa2671fb2bbadffe` |
| Phosphor_Christmas_Magic_Manual.zip | 514,319 | `9adfa2bce433d217769cb03b9d484f423be4f498c7c8439973177e4442e391e6` |
| FLASHING_GUIDE.md | 24,263 | `a25af33526cd622a725b12ceb5c4806732728a008435cb82f112ee96bdb39e50` |

The full ZIP extracts as one Wavy directory with START.html, README.txt, SHA256SUMS.txt, Manual, Firmware, Update and Source. Source contains GPL-3.0 notice, license, and a narrow Git export of the exact source commit's firmware, vendored libraries, ordinary tracked assets and build scripts. No raw private startup assets, developer records, backups or service terminal are distributed. The manual-only ZIP extracts as Manual/index.html and its self-contained assets.

## Completed checks

| Check | Result |
|---|---|
| Original release package | All 10 original ZIP members byte-for-byte identical, including both signed manifests and detached signatures. |
| Firmware component verification | All six sizes and SHA-256 digests match the original manifest. |
| Full ZIP integrity and extraction | Passed CRC test, extracted to a fresh directory, checked 133 distributed files against SHA256SUMS.txt (manifest excludes itself). |
| Standalone manual | Passed CRC test, extracted independently, and all its files equal those in the full distribution. |
| Screenshot provenance | 109 native 640 × 172 screenshots, original bytes and SHA-256 match supplied screenshot manifest. All selected files are indexed; no invented screenshot. |
| Engineering illustrations | Four local SVGs parsed successfully; include separate exterior, gesture, cell anatomy and holder-polarity references. No asserted battery installed orientation. |
| Offline references | 279 local HTML link/resource references validated, including fragments; no missing images or duplicate IDs. Repeated against both extracted packages. No external runtime assets. |
| Canonical guide | Standalone Markdown matches the packaged guide byte-for-byte. Twenty PowerShell command blocks match both HTML renderings verbatim. |
| PowerShell syntax | All twenty blocks parsed without errors using the Windows PowerShell AST parser. No firmware command executed. |
| eFuse preflight | Explicit named read-only summary validated with espefuse 5.7.0 in virtual mode. It is not a hardware measurement. |
| Compatibility check | Nine host cases pass, using original compiled application/asset components and synthetic OTA selection: original app+assets, original app with RC1 assets, RC1, app1 selected; reject wrong table, invalid selector CRC, occupied reserved storage, altered application, altered assets. No physical device dumps used. |
| Browser | Actual extracted file:// pages rendered in Edge on Windows. The desktop visual test confirms theme switch (also visually confirmed C64 screenshot), search, Escape dismissal, enlargement open/close, and copy-button text-selection fallback on a denied clipboard. The browser test did not verify permitted OS clipboard writes. Responsive styling and narrow layout inspected; print-to-PDF succeeded. |
| Spoilers and privacy | Startup surprise frames/raw inputs excluded. Security limits and use of isolated disposable guest credentials are described. The original signed unit/firmware records are preserved, not modified. |

## Remaining limitations / decisions

- **No physical validation or flash:** no hardware connected, no firmware built, modified, flashed, restored, provisioned, or pushed. The reviewed commands and host tests do not establish that every physical scenario will pass.
- The original signatures were retained intact, but signing-key authenticity was not independently established against an external trusted public-key pin. SHA-256 is integrity checking, not sender authentication.
- Actual radio endpoints, installed cell orientation, battery charge telemetry and electrical behavior are not independently certified by this work.
- Screen captures are genuine supplied host renders, not photographs of physical acceptance. Only available comparable variants are included in theme tabs; not all 462 screenshot files are needed.
- The standard Edge DOM-dump test timed out. A screenshot-visible interaction harness was used instead. The immediately inspected image-complete flag was false just after changing themes; the subsequent captured C64 render confirms that the image loaded. Clipboard denial fallback was tested; live OS clipboard acceptance, assistive-technology auditing, cross-browser testing, and every printed page's visual inspection remain unverified. A print PDF was successfully generated internally, not included in the gift ZIP.
- Source availability is provided separately from firmware files; locally prepared private cosmetic inputs are not included. The ordinary tracked-source export does not promise a byte-identical rebuild of the private asset binary.
- User requested a reserve of at least 2% of the five-hour usage allowance. Automated live usage check was unavailable; progress checkpoints and explicit user-provided readings were used.

## Recovery

All inputs and editable handbook sources remain in CHRISTMASMAGIC. The canonical guide is Wavy/Update/FLASHING_GUIDE.md; work/manual.md and work/build_manual.py generate the handbook. work/verify_and_package.py creates and validates both archives. work/verification.json records final archive digests and the exact verified extraction directory. CHECKPOINT.md describes recovery. The report is intentionally outside the recipient ZIP.
