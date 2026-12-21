# Round 9B continuation and acceptance

Operator accepted development v2.0.3-107-gc498393 after independent review. Confirmed version, startup animation retention, automatic Wi-Fi reconnection, settings retention, Agenda persistence, Agenda and Wi-Fi keyboard input and accidental swipe prevention, Wi-Fi Device Name keyboard, alarm configuration retention, SD recognition, recursive PLAY ALL, ordinary touch navigation and long folder marquee all passed. Names scroll fully into view behind PLAY ALL, accepted. Button width is cosmetic backlog. Two of 48 MP3s would not play, cause unknown. Empty folders untested. Large catalogue performance and maximum queue replacement memory deferred until the larger drive is available. Alarm scheduling remains open. R9B-F02 and F04 closed, F03 deferred for performance testing and F05 deferred for diagnostic classification. Detailed unchecked scenarios below remain outside this sign-off.

## Earlier test plan

Host checks and both firmware builds passed at 5833ce3 including 9a2eac5. Physical checks below remain pending. Open Manage to see all records, then New or Edit. Tap the left or right half of each field for minus or plus. Use Title for text and Delete inside Edit. While editing, try repeated left-side keys, sideways drags and vertical edge gestures. Verify the draft survives, including after a failed save. Check navigation resumes on a fresh swipe after Save or Cancel. Repeat on Wi-Fi SSID and password entry with disposable data, including Join and Cancel. See DEVNOTES §§61–64 and retain [Round 9A](ROUND9A_ACCEPTANCE.md) and [MD-349](ROUND8_ACCEPTANCE.md).

- [ ] R9.4, R9.5, R9.7 and R9.8. With Wi-Fi off, create and edit synthetic appointments. Check both languages, themes, title limits, cancellation, full capacity, ties, date bounds, leap day, gaps and folds. Verify reorder and marquee reset. Ensure LAN and local edits cannot race.
- [ ] R9.6. Verify confirmation identifies the intended row. Cancel, confirm, try repeated taps and interrupt with wake or alarms. Check stale selection and failed writes.
- [ ] R9.9. Verify both generations, recovery consent, offline reboot, browser interoperability, clock changes, privacy, playback and runtime headroom. Record host, build and hardware results separately.
- [x] Verified revision, artifacts, storage mode and crash privacy on both builds. Physical tests require separate authorization.

## Corrective checkpoint on Wavy02 (remaining detailed coverage)

- [ ] Start on a keyboard and release outside it. Repeat near both display edges and hold still over a key. Interrupt an active touch with an alarm. Check for leaked input, lost text and accidental navigation on Agenda, SSID, Password and Device Name.
- [ ] Cancel Agenda editing and navigate with a fresh swipe. Check Device Name Save and Cancel, including restart behaviour.
- [ ] Open a parent containing multiple artists, albums and direct files. Tap PLAY ALL without updating the index. Check exact tracks, sibling exclusion, active rows, previous, next, repeat and shuffle. Reopen Library at the same window and repeat on one artist. Verify English and Turkish controls.
- [ ] Try empty, missing and over-limit trees, Cancel, Stop and card removal during scanning on disposable media. Check ongoing audio and responsiveness. Measure heap, PSRAM, largest blocks and task stack during replacement of a large queue and after cleanup. Check decoder rejection and recovery.

## Round 10 Wavy02 follow-up

Playback and pause/resume passed initially. See [M01–M07](ROUND10_ACCEPTANCE.md) for the operator's internal and overlapping DMA readings. M07 has no verified Stop. R10-A01 is retained. Host coverage includes 32 cycles on the same buffers per mode, lock refusal, null storage and paused queue reopening after decoder rejection. Retest on disposable media with ongoing audio and capture stack, PSRAM, DMA largest and stop recovery. The two rejected files remain unexplained.

- P03. Slight delay on Play. Header validation, file open and prefill precede decoded sound. No measured bottleneck. Retain buffering and time tap to first PCM and audible output separately.
- P04. Operator saw 7:22, 7:39, 7:34, 7:45 and 7:29 before settling at 7:22. Vendored Audio.cpp recalculates estimated seconds from audio data size and evolving average bitrate. VBR is possible, file properties unknown. The nearby abs expression applies to a comparison in the bitrate notification path. That flag does not freeze the duration calculation. Keep reporting the engine estimate pending matched CBR/VBR and known-duration checks. No extra reads, scan or smoothing.
