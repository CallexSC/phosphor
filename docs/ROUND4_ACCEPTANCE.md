# Lab Round 4 · Wavy02

Physical acceptance is partial. Release approval is pending. Record firmware ID, configuration, theme, language, power source and observations for each run. Keep prior candidates available for rollback. Use a developer device and existing provisioning and recovery gates. This checklist does not authorize flashing or enrollment.

## Recorded Wavy02 session

The operator reported a partial Wavy02 test of development firmware `v2.0.3-69-g7047c73`. ESP32-S3 v0.2 reported 16 MiB flash and embedded 8 MB PSRAM. Runtime PSRAM availability and use remain unknown. Secure Boot and Flash Encryption were disabled. HMAC block 0 was unenrolled, so the operator selected development firmware for lab testing.

The full 16 MiB backup and a second independent read had identical SHA-256 hashes. Bootloader and partition table matched the candidate, OTA metadata selected `ota_0`, and the assets differed. The operator wrote the application at `0x10000` and assets at `0x910000`. Both passed esptool hash verification. Persistent storage, bootloader, partition table and OTA selection were left intact.

The restructured Settings menu worked and Screensaver was accessible. Idle activation after five minutes, random selection and timed changes at five-minute intervals were observed. Snow, Fireplace and LighthouseShip appeared. Radio continued through activation, display and observed transitions. Picking up and moving the device left the saver active. One tap dismissed it. The report does not establish which mode was active for each transition.

No functional defect surfaced in this session. The item previews invited ineffective taps and AUTO ON / AUTO OFF was unclear. All broader checks remain open, including runtime memory margins, full media and interruption coverage, protected operation and recovery.

## Round 5 follow-up · pending

For `v2.0.3-71-g9dd16f7` see DEVNOTES §45 for archive manifests. The installation instructions below apply only to Round 4. After separately authorized installation, repeat the navigation checklist for all 19 settings. Check the right pane reads as prose in both languages and all four themes, including accented characters. Tap each paragraph and confirm no action. Open the category on the left and verify Back restores focus and scrolling. In Display → Screensaver check OFF/ON and KAPALI/AÇIK, persistence after restart, preview while disabled, timed activation, radio continuity and single-tap dismissal. Keep all untested checks below open.

## Review candidate and installation decision

Use firmware `v2.0.3-69-g7047c73` from source `7047c73`. The two archived builds use different profile storage. Select only the configuration already qualified for this board. Development uses ordinary NVS and is limited to disposable lab credentials. Protected requires independently confirmed compatible protected storage and prior HMAC enrollment in block 0. Never switch profiles to work around an unknown state. Check crash privacy and recovery before credential tests.

|Archive under .git|SHA-256 of SHA256SUMS|
|---|---|
|round4-review-development-7047c73|F6118BC85620489D5D57AC510AA25E199CE204F28857058DB172EC9E33C8D48C|
|round4-review-protected-7047c73|4203791B9F3032AEED515DDAFEA8C63185ED1910C447E86596D3A90983268447|

**Stop if the device history is uncertain.** Before any write, independently confirm Wavy02 identity and port, V2 16 MiB board, current image and storage variant, boot selection from OTA metadata or a trusted boot record, working rollback and private backup, and permission for plain USB writes. Stop for secure boot, flash encryption, restricted download mode, pending rollback, missing enrollment evidence or any ambiguity. A prior lab report or the mere presence of a backup does not establish current state. Use stable USB power and close serial monitors. The following Windows PowerShell blocks are for a separately authorized operator. Run setup from the repository root, then choose just one procedure.

```powershell
$ErrorActionPreference = 'Stop'
$port = Read-Host 'Confirmed Wavy02 COM port'
if ($port -notmatch '^COM[1-9][0-9]*$') { throw 'Invalid COM port' }
$variant = Read-Host 'Confirmed existing storage variant (development or protected)'
$expected = @{
    development = 'F6118BC85620489D5D57AC510AA25E199CE204F28857058DB172EC9E33C8D48C'
    protected = '4203791B9F3032AEED515DDAFEA8C63185ED1910C447E86596D3A90983268447'
}
if (!$expected.ContainsKey($variant)) { throw 'Unknown variant' }
$d = (Resolve-Path ".git\round4-review-$variant-7047c73").Path
if ((Get-FileHash "$d\SHA256SUMS").Hash -ne $expected[$variant]) { throw 'Manifest mismatch' }
foreach ($line in Get-Content "$d\SHA256SUMS") {
    $hash,$file = $line -split ' ',2
    if ((Get-FileHash -LiteralPath "$d\$file").Hash -ne $hash) { throw $file }
}
$app = "$d\firmware.ino.bin"
```

**Prefer application only** when the installed bootloader, partition table and assets are known compatible. Both candidates match the corresponding c3ad644 bootloader, partition table and boot selector image. All 76 asset entries and data match outside the version field. The reader accepts that previous pack. Its logged version may remain older. Use the confirmed selected slot only. Writing the inactive slot alone does not select it. This overwrites the selected application in place and leaves the other slot and data partitions alone.

```powershell
$slot = Read-Host 'Independently confirmed boot slot (ota_0 or ota_1)'
switch ($slot) {
    'ota_0' { $offset = '0x10000' }
    'ota_1' { $offset = '0x490000' }
    default { throw 'Unknown slot' }
}
python -m esptool --chip esp32s3 --port $port write-flash $offset $app
if ($LASTEXITCODE) { throw 'Application write failed' }
```

If only the pack needs replacement on the same layout, include `0x910000 "$d\assets.bin"` after `$app` in that write command.

**Full component installation** requires separate confirmation of a compatible storage map and authorization to replace the bootloader, partition table, OTA selection, app0 and assets. It selects app0 and leaves app1 untouched. This is unsuitable for an unknown layout or a storage migration. Avoid writing `phosphor-full.bin` or the merged image across flash. Padding would overwrite persistent data, including NVS, FFat and protected storage. The component offsets below avoid those partitions on the verified layout.

```powershell
python -m esptool --chip esp32s3 --port $port write-flash --flash-mode dio --flash-freq 80m --flash-size 16MB `
    0x0 "$d\firmware.ino.bootloader.bin" 0x8000 "$d\firmware.ino.partitions.bin" `
    0xe000 "$d\boot_app0.bin" 0x10000 $app 0x910000 "$d\assets.bin"
if ($LASTEXITCODE) { throw 'Component installation failed' }
```

Check esptool verification, boot and About version before continuing. Stop on any discrepancy. Keep the prior archive and backup private.

## Review checks in run order

1. Cold boot on USB, confirm startup, clock, ordinary swipes and unchanged preferences. Walk the navigation table below in both languages and all themes.
2. With Auto off, tap Preview once in each mode. Watch the first frame after lift. Hold and drag a second contact over a different control and release. Expect the same Screensaver panel, no action and no pending restart. Repeat with Auto on. Tap blank Each and Scenes positions across modes, including Single after Selected. Check that no panel opens and settings survive unchanged.
3. Set Auto Page to one minute with several ambient pages enabled and saver Auto off. On Weather, touch at 55 seconds. Check that rotation waits a full minute from release. Repeat with a hold over 65 seconds, a screen wake and a consumed app action returning to an ambient page. No turn during contact. Check a full interval after lifting. For saver wake use a longer saver delay than Auto Page and hold the dismissal over 65 seconds.
4. Set idle to one minute. Repeat the timed test with sustained gentle movement throughout the minute. Expect on-time entry and Snow stirring without dismissal. Follow the pool, playback, priority, Weather and dimming checks below. After alarm or countdown interruption, confirm no stale preview, then time a fresh interval. Disable Auto Page when isolating saver timing.
5. Restart, repeat on battery and compare sanitized memory readings at idle, under combined load and after cleanup over repeated cycles. Record free, minimum and largest internal heap, free and minimum PSRAM, free and largest DMA block, task stack high-water marks with units and allocation failures. Stop for resets, lost audio, declining recovery or inadequate measured headroom. Keep release pending until margins and security are accepted.

## Navigation

Swipe vertically to reveal the eight categories. Tap a category on the left to open its first item. The right pane at the root summarizes that category and ignores taps. Tap Back or swipe down from the first item to restore the highlighted category and scroll position. Horizontal swipes still leave Settings.

|Category|Items in order|
|---|---|
|Display|Theme, Brightness, Night Dim, Screensaver|
|Date & Time|Clock, Set Time, Time Zone|
|Region|Language, Units, City, Holidays|
|Pages|Enabled, Auto Page|
|Network|Wi-Fi|
|Storage|SD Card|
|Personal|Device Name, Startup|
|System|About, Help|

## Using the saver

Open Display → Screensaver. Tap Auto to enable or disable. Tap Idle to cycle through 1, 2, 5, 10, 15, 30 and 60 minutes. The mode button cycles through Single, Random and Cycle. Preview works while Auto is off. Tap the glass once to return. Configuration changes take effect after successful storage.

- Single shows the chosen page. Tap its name to choose another.
- Random picks once per activation, avoiding the previous random choice when possible.
- Cycle advances in the table order below and wraps. Tap Each to select 15 or 30 seconds or 1, 2, 5 or 10 minutes.
- Random and Cycle share All or Selected. For Selected, tap Scenes, toggle individual pages, then tap Done. The accent colour marks included pages. The last selected scene stays on. Choosing All preserves the custom selection.

|Page|Firmware mode|Persisted bit|
|---|---|---:|
|Fish Tank|Aquarium|1|
|Snow|Snow|2|
|Fireplace|Fire|4|
|Lighthouse|Sea|8|
|Ship|Wave|16|
|Lava Lamp|Lava|32|
|Weather|Weather|64|

The request names seven entries while referring to six. All covers exactly the six animations and Weather. Winter means Snow. Settings → Pages → Enabled remains independent.

## Physical checklist

- [ ] Start with existing preferences. Check identity, city, time zone, Wi-Fi profiles, language, visibility, audio and startup preferences. Expect Auto off, five minutes idle, Single Snow, All, one minute per cycle for a missing saver record.
- [ ] Visit all eight categories and every control listed above. Try first and last rows, blank rows, the divider, root summary, vertical gestures, Back, cancel and confirm. Check scroll position, focus and lack of unintended edits. Repeat in English and Turkish and inspect VFD, C64, Amiga and Atari.
- [ ] Verify manual access to all seven scenes with Auto off. Hide Snow and Weather from ordinary swipes. Select Single Snow and one minute. Wait on a recognizable page. Check the activation threshold and reset it with a touch shortly before expiry.
- [ ] Pick up Wavy02, tilt, rotate and shake. Verify snowfall responds and the saver stays active. Put it down. Touch, hold, drag across a sensitive control and release. Verify complete restoration without an action, sound or page change. Repeat with a tap and a swipe.
- [ ] Configure Random with only Ship and Snow. Verify no other page and no immediate repetition across entries. Wait several intervals to rule out rotation.
- [ ] Use Cycle with Snow, Ship and Weather at 15 seconds. Check ordering, wrap, motion and one-page stability. Check All covers exactly seven. Hide the underlying page through ordinary web settings and verify Clock fallback on dismissal.
- [ ] Turn Auto off. Preview each mode and shake during Snow. Check immediate launch, wake consumption, exact Settings return and unchanged Auto status. Repeat with Auto on.
- [ ] Play MD-349 across entry, several rotations, preview and dismissal. Listen for interruptions, check track time and automatic progression, then repeat with radio and check for reconnects. Confirm ordinary stop, source switch and safe SD removal still work.
- [ ] Trigger an alarm during preview and during idle playback. Verify immediate presentation, existing sound policy, silence and return to the underlying context with a fresh interval. Repeat with timer completion and a low-battery prompt. Verify ordinary alarms outside saver use.
- [ ] Check brightness, Night Dim across both window edges, screen off, deliberate wake and shutdown. Enable Auto Page and verify a full interval after dismissal. Verify page turns do not prevent idle activation.
- [ ] Check Weather online with known location, units and language. Rotate repeatedly without extra requests, disconnect Wi-Fi, check the last available sample, and cold-start offline for missing data. Confirm immediate touch response throughout.
- [ ] Leave keyboard, setup portal, clock edit, erase and media confirmations open beyond the idle interval. Check startup and its preview. Verify a fresh interval after each workflow. Check critical notices and recovery only under separately authorized procedures.
- [ ] Reboot and check saved status, times, mode, scene and custom pool. Repeat representative checks on battery. Log sanitized heap minima, largest internal and DMA blocks, stack margins, resets, audio stability and responsiveness during extended concurrent playback, networking and rotation.
