# Round 7B runtime review

Source checkpoint be2882e. References below are in firmware/src/boards/touch349/gadget unless noted. [Battery and brightness measurements](ROUND7A_LAB.md#7b-synchronized-pass-pending-supersedes-earlier-collection-order) come first. All physical checks remain open.

## R7B-05 and 06 · Motion ownership

Motion.cpp sampleTask and Motion_Begin use QMI8658 at 0x6B, accelerometer only, ±2 g, CTRL2 0x03 (nominal 1000 Hz per installed SensorLib 0.3.1 SensorQMI8658.hpp AccelODR), CTRL5 zero and CTRL7 one. Core 0 schedules a six-byte latest-register read at 300 kHz I²C every two RTOS ticks (CONFIG_FREERTOS_HZ=1000, target 500 reads/s). This normally skips intermediate conversions. No data-ready, sequence or FIFO check proves freshness. Late catch-up reads can duplicate a sample, bus failures skip work. Physical cadence and duplicates remain unmeasured.

Each successful read updates raw axes, transformed gravity (120 ms), magnitude baseline (40 ms), shake (350 ms decay), peak buckets and knock detector. Magnitude departure >0.12 g with shake <0.3 and 120 ms refractory sets one consumable flag and increments count. Multiple events can coalesce. Slower polling can lose short impulses even with elapsed-time filtering. Motion_Update in Gadget_Tick is empty.

|Consumer and source|When needed|Dependency|
|---|---|---|
|GameBlackjack.cpp blackjackTick, blackjackEnter|Active 21|Single, paired and deal knocks with touch, tone and phase suppression|
|GameFener.cpp, GameRunner.cpp|None|Touch only|
|Snowglobe.cpp 212–216,690–694|Cabin and Globe draws|Gravity, shake and knock stir|
|Fishtank.cpp 201–207, Wave.cpp 129–135|Fish Tank and Ship draws|Gravity, shake and knock|
|Fireplace.cpp 112, Seaside.cpp 325, Lava.cpp 232, Hourglass.cpp 342|Scene draws|Gravity|
|RetroScene.cpp 172,354–368|Themed scene draws|Gravity in scene effects and shake bursts|
|ToolApps.cpp 164,341|Level display and retained Coin tick|Gravity and shake respectively, Coin can flip while dark|
|Weather, other pages, navigation, shortcuts, wake, lock and alarm acknowledgement|None|No motion reads in those paths|
|core/net.cpp 226 and Gadget.cpp 1643–49|LAN queries independent of display|Running knock count, recent four buckets of peaks and raw axes|

Knock is shared. Full processing remains necessary for continuous diagnostic history even away from visual consumers. A request cannot reconstruct missed peaks or knocks. No reduced rate preserves this. Suspending the producer while dark would silently change existing diagnostics and Coin behavior. R7B-06 deferred pending a decision on gaps and stale values. No new processing states. Future testing must cover filter reseeding, clearing pending events across contexts and immediate response on rotation. SensorLib lists low-power 128/21/11/3 Hz modes with gyro disabled. No ODR or hardware sleep change without wake settling and sensitivity evidence. Stopping software reads alone would leave the sensor running. No power savings measured.

## R7B-07 · Games

Apps.cpp PLAY contains Keeper, 21 and Runner. Apps_Tick previously continued for all three after backlight off. Merely skipping ticks would still advance deadlines. Touch349Board::setDisplayOn now freezes gameTime before collapse and resumes at accepted wake. GameTime.h subtracts elapsed paused milliseconds with unsigned differences. Repeated same-state requests are harmless. App synchronization stays active. Retained Play ticks, gesture and touch input stop. Explicit app close or replacement remains possible. Other apps, alarms, wall time and audio use their existing clocks. A lit lock screen or alarm wake resumes game time.

|File|Retained behavior and correction|
|---|---|
|GameFener.cpp|Step deadlines, crash, idle auto-pause and melody scheduling now share game time. Existing in-game pause and resume delay remain.|
|GameRunner.cpp|Physics dt, zone deadline, death, retries, input and rendering share game time. Existing 100 ms dt limit and substeps remain.|
|GameBlackjack.cpp|Deal, dealer, result, input suppression, knock pairs and jingles share game time. First tick after wake discards pending and latched knocks. A knock exactly at wake can be discarded too.|

Host saver fixture uses production clock and Apps dispatch with a test callback, crosses rollover and repeated one-hour intervals, verifies dark gesture isolation and unaffected tool tick. It checks all game sources for unconverted millis calls. Agenda's isolated gesture fixture supplies the non-game condition. Actual play and timing remain hardware checks.

## R7B-08 · Shared audio (investigation only)

Radio.cpp audio_process_i2s 397–409 marks decoded PCM before spectrumFeed, then mixes tones and allows I²S. This synchronous callback precedes output. The worker consumes decoded evidence for recovery (541), independently of visual results. No analyzer output controls playback. No changes.

- Radio.cpp 95–292 decimates 48 kHz stereo to 24 kHz mono for 14 biquads and publishes normalized levels every 1024 samples (~43 ms). Md349.cpp 131 uses levels while playing. RadioFace.cpp 461 bars, peaks and mirror use the same levels. ClockFaces.cpp 475 adds the C64 Radio border. Radio_Levels accepts radio playing or localSound, preserving local-to-Radio spectrum.
- Stereo RMS and gain feed VU (RadioFace.cpp 542). The 128-point trace feeds scope (575). Radio.cpp 705–743 gates VU, trace and live beat on radio playback. Local spectrum sharing does not imply identical gates.
- Bass onset history drives tempo, confidence, count and phase. RadioFace.cpp dancers 344 onward shares that beat across Classic, CAT, SLAY and other styles. Live beat needs a block younger than 300 ms. The command response (Gadget.cpp 1649, RadioFace_Status 646) also exposes beat/BPM/confidence.
- Other apps, savers and dark display have no immediate visual consumer. History and command status still matter. A cold 128-block history costs about 5.46 seconds to refill. Reusing stale gain, phase, partial blocks or filter state risks transients. Dark suspension could save DSP work but savings are unmeasured. Keep continuous analysis during playback.

## Post-Christmas motion investigation

R7B-06 remains open. These are candidates for investigation after Christmas. Round 7C changes no sensor or processing behavior.

1. With the existing nominal 1,000 Hz sensor output and 500 reads/s firmware target, measure actual read attempts, successful reads, processing cadence, jitter, late bursts and failures. Hardware cadence is unknown. Establish baseline power and runtime under repeatable workloads with the same backlight, audio, network, cell and measurement overhead.
2. Investigate acquisition and processing separately. Compare full-rate service in active motion apps and screensavers with reduced acquisition on information pages and minimal or suspended acquisition while dark. Trace retained Coin across page changes and sleep before allowing any suspension.
3. Continuous LAN diagnostics currently consume motion data. Investigate on-demand full-rate sessions, sample freshness, start and stop transitions and return to the previous context.
4. Exercise every knock consumer listed above across rate changes. Compare missed, duplicate, stale and false knocks, including speaker rejection. Check wake latency, filter recovery, resume and retained state. Repeat M01–02 and G03–04.
5. Compare paired power and runtime measurements against baseline and repeat controls. Report variation and reliability costs before proposing a change. No new frequency selected.

## Operator checks after review

```text
[ ] M01 Compare single/double tabletop knocks in 21, speaker and finger rejection, and LAN count/peak.
[ ] M02 Rotate Cabin, Globe, Fish Tank, Ship, Fire, Sea and Lava. Check tilt, shake, knocks where supported, Hourglass, Level and Coin.
[ ] G01 Keeper mid-step and paused. Test PWR and timeout for 60 s each. Check retained state and no catch-up.
[ ] G02 Runner mid-jump and in zone. Repeat both paths. Check no elapsed-time hit or expiry.
[ ] G03 21 during deal and pending knock. Knock while dark. Verify no queued action after wake.
[ ] G04 Repeat with lock and alarm wake/acknowledgement. Check background MD-349 and radio continuity.
[ ] V01 Check local meters and Radio spectrum during local playback, then radio VU, scope, CAT and SLAY after saver and dark return.
[ ] R01 Compare heap minima/largest blocks, DMA, PSRAM, task stacks, allocation errors and reset codes over repeated cycles.
```
