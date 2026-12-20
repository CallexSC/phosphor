# Round 11 · Wavy02 startup presentations

The operator confirmed the 8 MiB PSRAM configuration. Retain the Round 6 PSRAM and DMA buffers. Source and host verification do not establish device acceptance.

## Local test assets

Credit [mainframed/Hackers-Plymouth](https://github.com/mainframed/Hackers-Plymouth/tree/4ef388e1e9384cd3c48f7515c719f458a65ab118) and the operator-supplied adaptations identified by SHA-256 in DEVNOTES §49. No explicit grant for redistribution of the video-derived artwork was found. Keep GIFs, generated frames, previews, packs and associated builds local. Resolve underlying artwork rights and required notices before distribution. The Phosphor license does not establish those rights.

The normal build packs only the original assets. For local reproduction from Windows PowerShell, set the path to the folder containing the two approved 4-bit files. Only the local conversion and frame comparison require Pillow (tested with 13.0.0). Run the artifact checks after each build before changing variants. These commands do not deploy firmware.

```powershell
$env:PHOSPHOR_TEST_GIFS = Join-Path $HOME 'Downloads\PHOSPHOR_CODEX\NEW_STARTUP_ANIMS'
python -B tools/check_native.py
if ($LASTEXITCODE) { throw 'Host checks failed' }
foreach ($variant in 'protected','development') {
    $options = @{ SkipLibraryInstall = $true; LocalStartupGifs = $env:PHOSPHOR_TEST_GIFS }
    if ($variant -eq 'protected') { $options.ProtectedKey = 0 }
    .\build.ps1 @options
    python -B tools/check_artifacts.py --local-startup-gifs $env:PHOSPHOR_TEST_GIFS
    if ($LASTEXITCODE) { throw 'Artifact checks failed' }
    python -B tools/check_storage_elf.py
    if ($LASTEXITCODE) { throw 'ELF checks failed' }
}
```

The firmware image and assets are separate. A device retaining the Round 6 pack will skip the new choices and use Classic for a saved movie at boot. Use matching local artifacts only after separate installation authorization. Protected firmware requires an enrolled device. No enrollment is part of this test.

## Physical checks still open

1. Record device revision, version, asset pack and free, minimum and largest internal, DMA and PSRAM blocks. Compare stack margins and allocation failures at boot, after repeated previews and during background audio.
2. Verify a fresh preference starts Classic. Cycle Classic, Phosphor System, KIDD MD-349, None/Yok, Crash Override and Cereal Killer in both languages. Verify save and reboot, including old animation and greeting flags. Confirm KIDD transitions from scan to welcome at 2 s and ends at 5 s. Verify System and KIDD greeting controls after returning from a movie.
3. Check both movies at cold boot and through Settings preview. Compare with the local production stills. Look for wrong colours, clipping, stale rectangles, tearing, missed frames or a blank transition. Time from first visible frame. Expect 52 frames in 4.33 s and 25 in 2.08 s, once each, then Clock or Settings. With animation disabled expect the midpoint still for 2.2 s.
4. Repeat previews, including immediately after skip. Check touch consumption through release, alarm, timer, setup, battery prompt, display off and shutdown priority. Confirm no click-through, stuck presentation or audio interruption. Check offline startup and recovery with a missing pack on a separately authorized test device.
5. Record pacing under load, heap recovery and any watchdog resets. Retain the Round 6 prompt checks in DEVNOTES §47 and the separate protected qualification and release gates.
