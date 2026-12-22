# FT-01 · architecture and design record

## Process boundaries

Proposed future sibling companion/ with pyproject.toml, hash-locked dependencies, src/pst/, tests/{fixtures,contracts,simulations}, packaging/windows/ and manual/. Keep the present docs/pst proofs separate. No import from firmware, build scripts or current working directory. No loading plugins from packages.

|src/pst area|Owns|
|---|---|
|ui|Textual screens, focus and presentation only|
|discovery|Port snapshots, composite interface matching|
|identity|Chip, inventory, board and flash evidence|
|security|Observation provenance, transitions and compatibility policy|
|packages|Bounded JSON, signatures, image and range validation|
|backups|Two-read snapshots, receipts, comparison and restore plans|
|flash|Component planning and verification through private transport|
|operations|Single-device lease, journal, state machine and cancellation|
|events|Typed immutable progress and results|
|logs|Redaction, spool, replay and export|
|config|Versioned preferences and atomic changes|
|presentation|Theme tokens, frame clock and reduced motion|
|help|Offline topics, guide, license index and manual anchors|
|platform|Known folders, ACLs, trust storage, serial, clipboard, subprocess and host capabilities|

The headless worker owns the entire [transaction](safety.md), including mandatory gates. UI sends bounded intent, plan digest and explicit consent. No generic command executor, UI-supplied offsets or “skip backup” flag. A local inherited pipe carries schema-checked events with operation ID, sequence, UTC time, phase, bytes, optional total, reason code and permitted next actions. Reject stale replies. Keep one serial owner. Loss of UI never authorizes another component. Persist state before mutation and record verification before clearing intent. Simulations implement the same transport contract. Linux and macOS replace platform adapters and packaging.

### Output and storage

Bundle a private console worker with a fixed dispatch table. Launch directly with absolute executable and argument array, no shell. Emit actual executable/argv with explicit redaction markers or Python API name and sanitized arguments. Capture binary stdout and stderr concurrently with independent readers, incremental decoding, CR progress handling and final drain before exit. Separate control channel from tool text. Disable ANSI styling and trace payloads. Sequence by observation, retain stream labels, exit or exception, version, timestamps, verification, phases and remediation. A PowerShell adapter is optional for approved read-only tasks only. Record its real script identity, parameters, host encoding, streams and process and native exit statuses. No invented console transcript.

Sanitize before display, spool, clipboard or export. Use known safe message templates with bounded fields, join fragmented records, escape controls, strip terminal escapes and hyperlinks. Suppress unrecognized payloads with reason and count. Never capture raw serial traffic, secrets, dumps, flash bytes, SSIDs, private titles, key material, full identifiers or personal paths. Give every operation a searchable, scrollable complete relevant transcript, follow/pause, select, Copy and Save. Keep a bounded visible tail over a private temporary redacted spool. Check capacity first, signal lost output explicitly, stop before further mutation if audit capture fails. On save failure retain session and offer another folder. Logs default off for permanent storage, unique UTC filename, no overwrite or uploads. A minimal crash journal is separate from optional logs.

Use [LocalAppData](https://learn.microsoft.com/en-us/windows/win32/shell/knownfolderid)/Phosphor/PST with Firmware, Backups, Logs and settings.json. Schema 1 stores three directories, intro and operation motion on subject to system preference, autoSaveLogs false, showGuide true, theme VFD Cyan. Never persist launch consent. Support explicit portable preference files in a private writable folder, separate from executable and secrets. Offer path entry, tree navigation, clickable Browse and Create. Resolve canonical paths, validate existence, ACLs, actual read or exclusive write probe as applicable, volume space and privacy before saving and again at use. Reject device paths, invalid names, redirection or shared backup storage. Atomic temp, flush, replace. Quarantine corrupt preferences, warn and restore defaults without clearing backups or pending incident state.

## Windows candidate and redistribution

|Dependency|Evidence and choice|
|---|---|
|[CPython 3.14.6](https://docs.python.org/3.14/license.html) x64|Installed regular AMD64 build. Bundle interpreter, PSF license, historical and included component notices|
|[Textual 8.2.0](https://pypi.org/project/textual/8.2.0/)|Candidate universal wheel, Python >=3.9 and <4, MIT. Preserve notice and permission text|
|[esptool 5.7.0](https://pypi.org/project/esptool/5.7.0/)|Installed. GPL-2.0-or-later. Include matching source, license, modifications and build instructions. Audit bundled flasher stub separately|
|[pyserial 3.5](https://pyserial.readthedocs.io/en/latest/pyserial.html)|Installed, meets esptool >=3.3. Retain BSD notice, conditions and disclaimer|
|[PyInstaller 6.22.0](https://pypi.org/project/pyinstaller/6.22.0/)|Candidate with 3.14 support. Check [bootloader exception and Apache portions](https://pyinstaller.org/en/stable/license.html), retain notices and account for changes|

Textual and PyInstaller were absent. FT-01B resolved 34 packages in a CPython 3.14.6 AMD64 pip 26.1.2 isolated dry run ignoring installed packages. PyPI wheels alone failed on esptool. Using the existing local esptool-5.7.0-py3-none-any.whl (SHA-256 6740022048399ba9a8d6082f1988d1dc772c738977438504cdd62fe19f4284f9) with pinned direct requirements resolved Rich 15.0.0, Textual 8.2.0, PyInstaller 6.22.0, hooks 2026.11 and jsonschema 4.25.1 together. Verify the source and build that wheel reproducibly in an approved packaging environment. No installation, runtime compatibility, vulnerability clearance or frozen test is implied. Do not modify the firmware environment. Check Rich compatibility across Textual and rich-click. Qualify and lock jsonschema 4.25.1 as Draft 2020-12 validator with date-time checks and audit its dependencies before implementation. Use established signature APIs from cryptography. Verify dynamic imports, distribution metadata, serial backends, esptool S3 assets, cryptographic DLLs, Textual CSS, themes and manual resources in the frozen tree.

Local metadata includes esp-pylib 1.2.1 (Apache-2.0), reedsolo 1.7.0 (public domain claim, verify fallback), intelhex 2.3.0 (BSD), PyYAML 6.0.3 and rich-click 1.9.9 (MIT), click 8.5.1 (BSD-3-Clause), cryptography 51.0.1 (Apache-2.0 OR BSD-3-Clause). Inventory exact frozen files including Rich, markdown-it, Pygments, native extensions, OpenSSL, Windows runtimes, hooks, fonts if any and transitive resources. Match each to upstream texts, copyright, redistribution rights, attribution, NOTICE, source and modification duties. Unknown rights block inclusion.

The fork carries [GPLv3](../../LICENSE). Credit [original Phosphor](https://github.com/melihkoray/phosphor) and [the fork](https://github.com/CallexSC/phosphor) separately. Verify upstream revision notices and file-specific grants before bundling any firmware. Propose GPL-3.0-only for independent PST subject to owner approval and final compatibility review. Supply complete corresponding source, scripts, notices and modification history for covered binaries alongside distribution, evaluate applicable installation information duties under [GPLv3](https://www.gnu.org/licenses/gpl-3.0.html). The packaging exception does not clear other licenses. Exclude local movie artwork and affected firmware pending rights. Licenses & Credits lists versions, both repository URLs, full local texts, source location, third-party notices and warranty. No invented credits.

Choose [one-directory](https://pyinstaller.org/en/stable/operating-mode.html) native Windows build in a portable ZIP. Extract fully, launch PST.exe without admin. One-file unpacks into temporary storage each start, complicating startup, cleanup, inspection and security scanning. Benchmark cold and warm starts, avoid UPX, test Defender and enterprise restrictions, sign and timestamp executables if approved, publish authenticated checksums only at release. [SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation) can still warn. Never instruct disabling protection. No Python, Git, Arduino, developer tools or network required. Qualify Windows 11 x64 first, verify runtime DLL redistribution. Hardware still needs a working data cable and OS driver for the actual USB interface. Investigate missing drivers via Device Manager and manufacturer guidance separately.

## Visual evidence and interaction

Inspected Waveshare [Case A/B photographs](https://www.waveshare.net/photo/development-board/ESP32-S3-Touch-LCD-3.49/ESP32-S3-Touch-LCD-3.49-details-17.jpg), [angled end views](https://www.waveshare.net/photo/development-board/ESP32-S3-Touch-LCD-3.49/ESP32-S3-Touch-LCD-3.49-details-1.jpg), [A drawing](https://www.waveshare.net/photo/development-board/ESP32-S3-Touch-LCD-3.49/ESP32-S3-Touch-LCD-3.49-details-size1.jpg) and [B drawing](https://www.waveshare.net/photo/development-board/ESP32-S3-Touch-LCD-3.49/ESP32-S3-Touch-LCD-3.49-details-size2.jpg). See [catalog](https://www.waveshare.com/product/esp32-s3-touch-lcd-3.49.htm). Reference only, no redistribution permission assumed. Photos do not establish internal PCB revision. The owner approved Proposal A with corrected orientation. [Revised reference](case-a.svg) shows the right side to expose the connector. The reference is separate from terminal output.

A face 98.50 × 34.80 mm, dark surround 92.69 × 28.99, active 84.00 × 22.58 (640 × 172). Centered approximation gives about 2.9 mm outer rim and 4.35 / 3.21 mm inner margins. Main depth 17.30, overall 31.80 including recessed-width 82.11 rear battery section. B depth 22.80. Use gently rounded corners, right USB opening and shallow upper edge. Three upper-right controls and grille follow the programmed orientation. Their exact positions are illustrative. No invented upper housing. The [proofs](previews.html) approximate foreshortening at cell resolution.

Forty 100 ms frames progressively draw grid, guides, enclosure, double bezel, dimensions, segment test, READY and title. [Rebuild the proofs](proofs.py) with Python 3.14 from the repository root using python -B docs/pst/proofs.py. The replay uses local text rows only. Any key or click consumes skip without activating the next dialog. Use a [Textual widget](https://textual.textualize.io/guide/widgets/) with styled fixed-width lines and a monotonic timer. Skip late frames. The 80×15 cell face at 1:2 cell aspect is 2.67:1 versus 2.83:1 actual. The 68×9 clear display is 3.78:1 versus 3.72:1 actual. Connected box glyphs preserve edges. Blocks light segments. Depth and slopes are quantized. No arbitrary pixel lines or continuous perspective in baseline terminals. The SVG is a design reference only. Fallback to box drawing then ASCII front outline or static title. No image protocol required. Wavy keeps a wide framed face, slow blink in waiting, directional packets during transfer, focused check, verified smile or concerned error with recovery text. Render separately from work, coalesce paints and stop immediately on errors. Animate only measured byte progress or explicitly indeterminate activity. Reduced motion disables movement and segment flash.

Use the six proof palettes across every surface through background, text, border, focus and warning tokens. True color preferred, nearest readable 256 colors then tested ANSI 16 pairs, finally inverse, brackets and text. Test user-overridden palettes. Aim for 4.5:1 body contrast. Prefer Windows Terminal, test classic conhost and embedded terminals for glyph width, mouse events, clipboard and resize. Prefer 120×36. At 10×20 pixels per cell the viewport needs 1200×720. At 12×24 it needs 1440×864. Both leave room on a 1920×1080 display. At 15×30 it consumes the full height before chrome, so reflow instead of shrinking type. Center the 100×30 content when space permits. Respect [host window settings](https://learn.microsoft.com/windows/terminal/customize-settings/startup) and font scaling. Never edit profiles or require fullscreen. Provisional minimum 80×24 stacks panels, wraps warnings and pages output. Below minimum keep incident/status text accessible, inhibit confirmations and request enlargement. Relayout invalidates confirmation, preserves worker, focus and scroll. No hidden default destructive action.

Menu keys 1–8 follow proof order. Arrows move, Tab and Shift+Tab traverse, Space toggles, Enter activates, F1 opens contextual Help, Escape backs out only when safe. Mouse click, wheel, selectable output and explicit buttons mirror keys. Show focus with inverse plus marker. Trap focus in dialogs, restore afterward. Require all warning pages visible before separate unchecked acknowledgment and explicit action. Bind exit shortcuts to safe cancellation rules. Test keyboard, screen reader and copy behavior on real hosts.

Every launch runs optional intro, mandatory risk notice as shown, optional first-run guide with explicit acknowledgment and suppression checkbox, then menu. Guide remains in Help. Exit is available without accepting risk.

## Offline manual and integrated Help

Bundle manual/index.html with local CSS, illustrations, screenshots, optional local search index and script, no external dependencies, network calls or device APIs. Semantic landmarks, skip link, visible focus, heading anchors, text alternatives, responsive single column, six palettes, reduced motion and printer stylesheet. Include a continuous searchable text view for Ctrl+F without scripting. F1 uses the same topic IDs offline.

|Chapter|Questions answered and content|
|---|---|
|Start|Purpose, risk notice, guide replay, data cable, power and prerequisites|
|Identify|Which COM port, why missing, unplug differences, drivers, contention and boot mode|
|Packages|Where to put files, trust, full versus partial, effect on settings and slot selection|
|Backup|Why required, default and chosen locations, private storage, two reads and limits|
|Install|Lead with partial keep for compatible updates. Show full keep and separate clean data-loss confirmation in guided and advanced walk-throughs, then verification|
|Restore|Older images, same-device rule, current state backup, version floor and refusal examples|
|Security|Secure Boot checks signers, flash encryption protects stored bytes, profile keys differ, why blocked|
|Recovery|Original A and incident B, safe interruption and re-identification, no boot, private receipt fingerprint transfer, retain backup and escalation|
|Preferences|Copy/save logs, export failures, directories, animation controls and themes|
|Credits|Both projects, versions, license texts, notices, source and local support information|

Browser flashing and the separate firmware user manual remain outside this work.
