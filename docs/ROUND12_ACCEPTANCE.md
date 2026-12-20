# Round 12 · Wavy02 acceptance

**Pending on hardware.** These steps describe an operator test after separate installation authorization. Preserve the verified backup and Round 11 archives. Use matching local application and assets. Keep movie art, packs, movie previews and builds private until redistribution rights are resolved. Protected testing requires an already enrolled device and separate qualification. No reset, enrollment or deployment is authorized by this checklist.

## Evidence already reported

Wavy02 runs corrected Round 11 v2.0.3-83-g193208b. The operator verified both writes by independent readback and SHA-256 and confirmed 8 MiB PSRAM. Both movies looked excellent and played smoothly without observable lag. Extended memory checks were inconvenient without onboard diagnostics.

Round 6 bottom-up Settings entry and top-down return worked, including with radio and MD-349. Volume remained usable with familiarization. The correct GitHub destination looked small. BOOT taps occasionally appeared ineffective. Some longer presses displayed an off-style, apparently Turkish scale in English. KIDD removed the two intended stages and retained the unwanted one. Retirement supersedes restoration.

## Record per run

Record firmware, configuration, board revision, language, theme, audio source, uptime and result per check. Use disposable data. Keep credentials, names, private media details and raw dumps out of reports.

- [ ] Open Settings from the lower edge, scroll to System, tap Diagnostics. Confirm CPU opens. BACK stays at top left in all five panels. Select RAM, PSRAM and Storage. The list reveals System. Tap RAM to reveal CPU again, or swipe through the list. BACK restores System with Diagnostics selected. A second BACK restores the previous root viewport. Repeat in English and Turkish across themes.
- [ ] From each panel use the top-edge return shortcut. Confirm the originating page and uninterrupted audio for both radio and MD-349. Repeat with volume gestures, screen off/on and Settings re-entry. Look for lag, stale overlays, unwanted touches, or abnormal power draw.
- [ ] CPU first shows N/A or YOK for load. After one second compare both bars at idle and during ordinary playback. Check model, MHz, chip temperature in Celsius and uptime. System should show firmware, build, model/revision, flash, active slot and ESP reset reason code. Compare to known boot information.
- [ ] Record internal and PSRAM heap bytes, free, minimum, largest and used. Check used + free = heap total and largest ≤ free. Compare detected PSRAM to 8 MiB. Allocatable totals can differ. The minimum may stay low after recovery.
- [ ] Record PSRAM before selection and after each batch of ten previews per movie, alternating completion and cancellation, including immediate restart, static still and audio load. Record allocated, freed, live, allocation errors and asset errors. Validation probes also count. Expect balanced deltas, live zero on return and no new errors with valid assets. Compare settled free and largest blocks across batches. Investigate sustained decline, stalls or resets. The page cannot sample during a movie. Use separate authorized instrumentation for in-flight peaks, DMA and stack margins.
- [ ] Confirm smooth 52-frame Crash Override and 25-frame Cereal Killer at boot and preview, first-frame timing, interruption priorities, skip through release and return to content. Follow [Round 11](ROUND11_ACCEPTANCE.md) for extended checks.
- [ ] Compare Storage used/total/free with matching artifacts and mounted filesystem statistics, allowing whole-unit truncation. Verify LittleFS refresh after a settings or Agenda write. SD shows mount-time values through index changes. Eject and remount to refresh. Check absent/ejected card shows unavailable. With an already mounted card compare published MiB during playback. Ensure no mount, media writes or playback disruption from viewing the panel.
- [ ] On original Round 12 only, check short BOOT taps through the brightness ladder. For corrected Round 13 builds use the [lock, brightness and acknowledgement checks](ROUND13_ACCEPTANCE.md). Check localized brightness and percent order, legibility, dismissal and uninterrupted underlying playback across themes.
- [ ] Only on builds containing 54abe22 or later, hold BOOT past five seconds. Verify profiles and connection survive with no reset or restart. The original Round 12 build still resets Wi-Fi on a hold. Keep GPIO0 at reset separate.
- [ ] Check the enlarged github.com/CallexSC/phosphor path and full scheme on About. Verify no collision with local settings or update text.
- [ ] Check old KIDD preference loads Classic, fresh default Classic, None/Yok skips, System greeting and animation toggles persist and both movies retain selection across restart. KIDD must be absent in selection and preview. Verify MD-349 identity and controls. On a separately authorized artwork-free installation verify unavailable movies are skipped and saved movie preference survives fallback.

Keep Round 8 blocked pending physical acceptance. Release also requires prior security, storage, resource and rights gates.
