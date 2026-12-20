# Round 11 · Wavy02 startup presentations

The operator confirmed the 8 MiB PSRAM configuration. Retain the Round 6 PSRAM and DMA buffers. On Wavy02 the operator installed the corrected application and assets (v2.0.3-83-g193208b), independently read back and SHA-256 verified both writes and retained a verified pre-flash backup outside Git. Crash Override and Cereal Killer passed primary visual and playback acceptance with extremely smooth playback and no observed lag. Extended PSRAM allocation and recovery testing remains open. See [Round 12](ROUND12_ACCEPTANCE.md) for the new checks and superseding KIDD retirement. Use 193208b for the correction and keep dd2f542 as the independent RLE regression reference.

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

The firmware image and assets are separate. The corrected pack has 78 entries, including two PLZ1 movies. Round 6 and the old 153-entry pack lack these entries. The corrected firmware skips missing choices and uses Classic at boot without rewriting the saved preference. Use matching local artifacts only after separate installation authorization. Protected firmware requires an enrolled device. No enrollment is part of this test.

## Round 11 procedure and remaining extended checks

The KIDD steps below apply only to historical Round 11 firmware.

1. Record device revision, version, asset pack and free, minimum and largest internal, DMA and PSRAM blocks. Compare stack margins and allocation failures at boot, after repeated previews and during background audio.
2. Verify a fresh preference starts Classic. Cycle Classic, Phosphor System, KIDD MD-349, None/Yok, Crash Override and Cereal Killer in both languages. Verify save and reboot, including old animation and greeting flags. Confirm KIDD transitions from scan to welcome at 2 s and ends at 5 s. Verify System and KIDD greeting controls after returning from a movie.
3. Check both movies at cold boot and through Settings preview. Compare with the local production stills. Look for wrong colours, clipping, stale rectangles, tearing, missed frames or a blank transition. Time from first visible frame. Expect 52 frames in 4.33 s and 25 in 2.08 s, once each, then Clock or Settings. With animation disabled expect the midpoint still for 2.2 s.
4. Repeat previews, including immediately after skip. Check touch consumption through release, alarm, timer, setup, battery prompt, display off and shutdown priority. Confirm no click-through, stuck presentation or audio interruption. Check offline startup and recovery with a missing pack on a separately authorized test device.
5. Record pacing under load, heap recovery and any watchdog resets. Retain the Round 6 prompt checks in DEVNOTES §47 and the separate protected qualification and release gates.
6. Confirm the runtime PSRAM size and compare largest free blocks before selection, while playing and after cancellation or completion. Expect one transient 20480-byte dictionary plus allocator overhead. Record selection and first-frame latency. Check for fragmentation across repeated previews with audio and Wi-Fi active.
7. Check skipped-frame recovery during busy periods, especially across a keyframe. Confirm a static still stays unchanged across second boundaries. Check brightness overlay appearance and removal, panel wake and return to normal content. Verify actual transfer counts with instrumentation if available. The host checks cover the scheduling predicate and rendered output only.
