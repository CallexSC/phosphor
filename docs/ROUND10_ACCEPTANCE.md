# Round 10 — radio personalization and memory diagnostics

Started at 588c72a. Phase A at 71aeb46. Operator approved both pairs, SLAY, CAT, Random policy, names and diagnostic extensions, and separately authorized R10-A01. The isolated fix at 08b91d3 precedes Phase B at 134da1b. See DEVNOTES §§67–69 for the baseline, build evidence and hashes. Wavy02 acceptance remains open. Visual sign-off covers the five static reference frames.

## R10-A01 — pause buffer overrun corrected in source

The original ESP32-audioI2S Audio.cpp setPinout requested 16,384 bytes for output but pauseResume cleared 32,768 bytes. psram_unique_ptr.hpp alloc uses bytes even for int16_t. LocalPlayer.cpp calls this on user pause and paused queue recovery. Use the corrected candidate for retests. Both output and resampler now call ps_ptr::clear using their tracked byte sizes, preserving existing allocations, semaphore and resume behaviour. The 2,048-byte WAV input block can expand to 8,192 B, with MP3 and AAC using the existing frame decoder paths. No change to codec support. The guarded MSVC test in tools/check_audio_pause.py checks the production pause and clear bodies for local, web stream and web file modes, the 16,384 and 262,144 B regions and untouched adjoining guards. No physical reproduction or established connection to the two unplayable tracks or memory readings.

## Visual decision

Run `python -B tools/radio_preview.py OUTPUT_DIRECTORY` from the root with local MSVC. Keep PNGs outside firmware. The host fixture extracts the VFD and machine branches of Gadget.cpp and ClockFaces.cpp, actual fonts, palette, Vfd.cpp and RadioFace.cpp through the equalizer. It supplies synthetic metadata, fixed time, preferences defaults, 14 levels and a live beat (116 BPM, count 8, phase 0.42, STEP_A without hop). Phase A captured Classic before introducing the prototype. The fixture now uses the production geometry exclusively. Classic PNG SHA-256 309be92f54728c3c9decf4a755f8ebd8bca416a42f8d590b9daab923e2ce12e5 matched after adding the studies. Keep the original PNG for pixel comparison. PNG compression can vary between hosts.

| File | Approved design | Lit cells | VFD slot rectangles |
|---|---|---:|---:|
| classic.png | Original lead and turn | 299 | 1131 |
| male.png | Two broad silhouettes, opposite weight shifts | 322 | 1154 |
| female.png | Two flared skirts, mirrored buns | 252 | 1084 |
| slay.png | Solo disco point, flares and glints | 277 | 1109 |
| cat.png | Waving paw, whiskers and curled tail | 379 | 1211 |

Each screen is 640 × 172. All five PNGs from 134da1b matched the approved frames byte for byte with changes confined to x342–420, y27–123 including halo. RadioFace_TextEnd limits scrolling titles to x340 for new silhouettes, preserving Classic. Host runs exercised all seven pose indices, hops, stop, session retention, theme switches and both languages. Amiga tests used the production fallback background. Check real hardware motion, Atari clipping and background artwork on Wavy02.

RadioFace.cpp paints discs, polygons, lines and rectangles into one 26 × 32 Cells grid. The left torso helper covers steps and spin. The right hair, torso and skirt change with the turn. Still hands, shoulder lean, embracing arms, raised hands and offsets belong to combined poses. Neither partner has an independent skeleton or timing. Classic retains its original geometry. Compose new pairs from local partner coordinates with a common hand anchor and opposite step offsets. Use the same seven pose indices for solo gestures, sparkles, tail and paw. Rebuild only the active cache on a confirmed change. Keep slot, EQ, clipping, AMIGA waiting ink and VFD glow unchanged.

Radio.cpp tracks bass-weighted spectral flux at 24000/1024 blocks per second, autocorrelates 128 blocks and pulls phase towards onsets. Loudness, full history and confidence above 0.12 gate beat detection. Radio_Beat extrapolates phase and drops live status after 300 ms. While playing, dancers allow 2 s since last beat. Otherwise they stand still, dim when stopped. Slow entry below 92 BPM, exit at 100. Sway advances on half beats. Steps alternate by count with a one-row hop for the first 18%. Fast entry above 134, exit at 126. A/B/spin/B hops for 30%. Strength does not scale bodies. Radio requests 50 ms refresh, both Gadget and ClockFaces call the same slot and EQ. No new timer or background drawing needed.

Round 9B development map RadioFace.cpp.o contributions by address prefix 0x42/0x3c/0x3f are 7,233 B code, 810 B flash data and 2,643 B RAM respectively, including EQ, cassette and preferences. Two static grids and seven packed poses account for 832 + 832 + 896 = 2,560 B. No dancer PSRAM or per-frame heap needed. Each VFD frame scans 832 cells for unpack and three drawing passes, one rectangle per empty cell and two per lit cell. CAT adds 80 calls in this pose. These counts exclude other UI and transfer time. See DEVNOTES §69 for actual linked deltas. Cache construction and transfer latency need physical checks.

Personal / Kişisel → Radio dancers / Radyo dansçıları. Stable ui/dancers byte IDs 0 Classic / Klasik, 1 Male/male / Erkek/erkek, 2 Female/female / Kadın/kadın, 3 Random / Rastgele, 4 SLAY, 5 CAT / Kedi. Missing or unknown selects Classic. Preserve radio slot and EQ keys. Edit a draft, Save commits, Cancel discards. No audio restart. Random chooses uniformly among the three couples on a new radio session or committed switch to Random. Keep the pick in RAM through station changes, reconnects, page changes and background play. While stopped show Classic. Advance the session serial on a fresh play intent and resolve lazily when dancers next render. Persist only Random. SLAY and CAT remain direct choices.

## Memory investigation

Wavy02 development v2.0.3-107-gc498393 showed RAM 95%, PSRAM 24% during background MD-349 playback with 48 recursive tracks, 46 playable. Classification **2, 4, 6**. Ambiguous labels, incomplete simultaneous coverage and runtime measurements needed. No mixed-pool arithmetic defect found.

- DiagnosticsPanel.h sample uses heap_caps_get_info and heap_caps_get_total_size with identical masks per page, MALLOC_CAP_8BIT plus INTERNAL or SPIRAM respectively. All selected capabilities must match. These are registered byte-addressable regions. Static sections and unavailable regions reduce what can enter the heap. They are outside the used numerator. Allocator overhead and other non-free space can contribute to total minus free. Physical PSRAM from esp_psram_get_size is separately shifted by 20 for MiB. The compiler's 126,144 B static and 201,536 B remainder do not measure free heap.
- Each page caches total, total minus total_free_bytes, minimum_free_bytes and largest_free_block. It shows total, used, reconstructed free, minimum and largest in bytes. Integer floor of 64-bit used × 100 / total feeds both bar and percentage. Zero total or used above total yields unavailable. At 95%, free is above 4% and at most 5% of that heap. At 24%, above 75% through 76%. Page changes invalidate the sample. Visible draws refresh after 1,000 ms, with display-off and closed guards. Separate views are asynchronous. Minimum sums regional low watermarks since initialization, potentially reached at different times. Largest is a current single block.
- Arduino 3.3.12 Esp.cpp free getters used by status omit 8BIT. Startup.cpp separately truncates internal heap to KiB. Neither supplies these percentages. Before Round 10, core Diagnostics.cpp Diag_Memory at enabled level 4 captured internal free/min/largest, external free/min and INTERNAL|DMA free/largest. DMA overlaps internal memory. Never add them. DMA minimum and simultaneous full snapshots were missing. See pinned IDF 5.5.5 esp_heap_caps.h and [Espressif heap API](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/mem_alloc.html).
- Round 10 labels internal and PSRAM heaps explicitly, rejects inconsistent totals before subtraction and adds overlapping internal DMA free, minimum and largest bytes on the internal page. Refresh stays at 1 Hz. The existing level-4 schedule now pairs the original Memory record with HeapDetail using the same timestamp and phase, including inttotal, pstotal, pslargest and dmamin. No extra task, new polling loop, application data or durable log. Subsamples are sequential. A pair can be incomplete if the queue or sink drops a record.

## Allocation inventory

Sizes are source requests or estimates, excluding metadata unless stated. No runtime placement measurements.

- Touch349Board.cpp requests three PSRAM RGB565 surfaces of 220,160 B each and two 11,008 B DMA staging chunks for the rotated panel. net.cpp requests another frame for state.image and can allocate a PSRAM screenshot and upload workspace. RetroScene may retain another frame. Preserve DMA constraints.
- Radio.cpp creates one shared Audio engine. Radio streaming adds network buffers, local playback adds SD/file state. Audio.h and Audio.cpp default input requests 655,350 + 24,576 B before alignment. Output and 48 kHz workspace request 16,384 and 262,144 B at pin setup. These and MP3 decoder structures use PSRAM-preferring ps_ptr. See A01. I2S initializes TX and RX with 16 descriptors × 512 stereo 16-bit frames, about 32 KiB DMA payload per direction if fully allocated. Confirm driver usage before considering changes, especially RX with unused DIN.
- MediaCard.cpp keeps catalog work and replacement state in PSRAM. Queue header on 32-bit target is about 20,632 B including 10,000 offsets and 157 pointers. Each 64-record page adds 16,384 B. A 48-entry queue needs one page. Two full queues can overlap during decoder handoff (about 5.19 MB combined with headers). This does not explain internal heap usage directly.
- Dynamic task stack requests in bytes include radio and network 8,192 each, weather 6,144, motion 4,096, optional lookup 6,144 and enabled diagnostics 3,072. Treat as internal budget plus control blocks. Audio uses static xAudioStack[3500]. Wi-Fi configuration allows 8 static and 32 dynamic RX buffers. Driver, TCP/TLS, HTTP, strings, filesystem handles and task lifetime require measurement. Presence of PSRAM does not establish placement for ordinary allocations.
- Agenda.cpp allocates Session in PSRAM. WifiUi.cpp draws into existing surfaces with bounded local title and mask arrays. Startup.cpp uses a transient 20,480 B PSRAM dictionary. DiagnosticsPanel caches a static Data and formats local rows. Core diagnostics retain a static buffer capped at 8 KiB. No new allocations or migrations in Phase A.

## Wavy02 checklist for v2.0.3-111-g134da1b

- [ ] Record revision, mode, theme, language, uptime, workload and sample timestamp. Use disposable data. At each step capture total/free/minimum/largest bytes for internal 8-bit and PSRAM 8-bit plus internal DMA free/minimum/largest, allocation failures, stack margins and playback continuity. Use numeric checkpoints while other screens own the display. Mark unavailable samples missing. Opening Diagnostics changes foreground state. Use authorized numeric diagnostics with a responsive receiver. Match phase and timestamp, discard incomplete pairs and record drop counts. Hold each stable foreground state through a 30 s periodic sample. Use existing event snapshots for short transitions where possible. If a peak falls between records, mark it unmeasured.
- [ ] Cold boot, sample immediately after startup, then connected idle after 30 s. Start radio, settle 30 s, exercise Classic and each approved choice, change station, leave and return, stop. Check quiet, slow, moderate and fast beats, Random lifetime, themes, EN/TR, Save/Cancel and reboot. Confirm fresh or absent settings select Classic. Leave a changed draft without saving and verify the prior choice. Confirm persisted Random survives reboot without persisting its last draw. Try cassette, empty slot, each EQ, long titles, volume and background playback. Check the smaller Turkish menu label on glass.
- [ ] Sample MD-349 foreground, background, recursive scan, queue handoff and stable playback. Stop and settle. Defer maximum queue and large library testing. Use this corrected candidate to check repeated pause/resume and restoring a paused queue after failed replacement. Check audio continuity, responsiveness, failure counters and unexpected resets.
- [ ] Sample before, during and after Agenda and Wi-Fi keyboards independently. Activate and dismiss saver. Return to connected idle after 30 s and 2 min.
- [ ] Repeat at least three warm cycles under the same conditions. Compare settled free and largest against warmed baseline, distinguish one-time cache plateaus from continued loss. Minimum stays low across closes. Use fresh boots for attribution. Investigate declining blocks, failures or dropouts against actual allocation requests before proposing optimization.

## Physical return from Wavy02 and corrective checkpoint

Operator verified two matching full backups, both development artifact checksums and partial writes of v2.0.3-111-g134da1b. 16 MiB flash, 8 MiB OPI PSRAM. Initial startup, reconnect, retained settings, alarms and Agenda, all five presentations, CAT response, MD-349 playback and pause/resume and expanded diagnostics passed initially. Random drew Classic and kept it across one song. No complete Random lifecycle result yet.

### P05 • High • limited working memory confirmed

All values are bytes. Internal capacity was 268416 throughout. Internal and DMA pools overlap. PSRAM readings and stack margins were not supplied.

|Sample|State|Internal used|Free|Min|Largest|DMA free|Min|Largest|
|---|---|---:|---:|---:|---:|---:|---:|---:|
|M01|MD-349 playing|255772|12644|10840|7668|4884|3080|4340|
|M02|MD-349 stopped|250124|18292|10840|7668|10532|3080|4340|
|M03|Radio playing|253036|15380|10840|7668|7620|3080|4340|
|M04|Radio stopped|250176|18240|10840|7668|10480|3080|4340|
|M05|Fresh connected idle|249876|18540|14696|10228|10780|6936|10228|
|M06|MD-349 again|255464|12952|12340|7668|5192|4580|4852|
|M07|Repeated pause/resume, final stop unknown|255464|12952|12340|7668|5192|4580|4852|

Idle used 93.09%, playback about 95%. Stops returned 5648 and 2860 B respectively in both views. Stopped totals differ by 52 B. Contiguous capacity recovered less well. M06/M07 show no net decline. Minima record history. Placement changes or fragmentation are plausible. No proof of leakage, corruption or failed allocation.

### Allocation review and decisions

Development map for 134da1b places .dram0.data at 0x3fc98f00 (0x6fb7 B) and .dram0.bss at 0x3fc9feb8 (0x17d28 B). Use section addresses to exclude flash constants from nm. The compiler static figure includes alignment. Examples include the interrupt stack (4192 B), Wi-Fi g_cnxMgr (3880 B), static PeriodicTask audio stack (3500 B), radio beep scratch (1920 B) and the bounded diagnostic ring. These remain internal. No stack high-water values accompanied the samples.

|Owner and lifetime|Placement and requirement|Decision, potential gain and gate|
|---|---|---|
|Snowglobe.cpp cabin 8400 B and globe 3400 B, previously permanent BSS|UI task arithmetic and drawing only, no DMA, ISR or cache-off access. Same access context as picture and collision mask.|4bcb3b2 allocates zeroed particles in PSRAM on first use of each scene and retains them with its two 27520 B planes. Gross 11800 B before pointers and guards. Partial failures free all three, skip draw and wait five seconds before retry. Test frame pacing, shake, taps, hold, and both scenes with audio.|
|Gadget.cpp weather sky 6800 B permanent BSS|UI-only grid, eligible for PSRAM|Future gross 6800 B. Requires fallback on allocation failure and weather animation timing tests. Left separate to limit changed scenes.|
|Touch349Board rotation through display lifetime|Two internal DMA chunks, 172 × 32 × 2 = 11008 B each. Three 220160 B PSRAM surfaces.|Keep throughput, transfer lifetime and overlap. No assumed saving. Latest DMA largest blocks would not support recreating one whole chunk. Check full refresh under load.|
|Shared Audio constructor through destruction|TX and RX each request 16 × 512 stereo frames with 16-bit data, 32-bit slots. Nominal 32768 B sample payload per direction plus driver costs. Not a heap measurement.|No application RX reader found. Both handles required in pin setup, enable, clock and slot reconfiguration and destruction. RX removal could save a channel but needs driver allocation tracing, duplex clock, codec, tone and transition tests. No DMA relocation. Check channel init failures on hardware, some IDF returns are unchecked.|
|Task stacks during active services|Internal requests in bytes, loop 8192, network 8192, radio 8192, motion 4096, weather 6144, diagnostics 3072. Transient init 6144, optional lookup 6144 and update 10240. Core audio_out 4096 gated off by default hasSpeaker=false on this board. Static decoder priority 6, radio priority 3, both core 0.|No reductions. Collect existing Loop, WifiSetup, AudioInit, Radio, Logger and applicable AudioOut high-water records in bytes. No direct decoder high-water in that list. Check worst-case TLS, SD, flash and callback depth before any change.|
|Playback engine until destruction, codec work while active|Input 655350 + 24576 before alignment, output 16384, resampling 262144, MP3 Huffman, IMDCT and other decoder work use PSRAM-preferring pointers. Ordinary new Audio, small objects, mutexes and strings can consume internal memory.|Retain buffer sizes. Stop releases source resources without dismantling I2S. No deterministic savings from moving ordinary allocations without tracing. Constructor and pin setup failures need fault testing.|
|Wi-Fi while enabled, service requests and stream sockets|Pinned sdkconfig prefers internal ordinary allocations up to 4096, reserves 0, tries PSRAM for Wi-Fi/lwIP. Static RX 8, dynamic RX up to 32, static TX 8. HTTP clients, sockets, redirects, TLS handshakes and VFS handles have variable peaks. net.cpp uses PSRAM for image, screenshot and upload.|No globally safe migration inferred. Measure join, scan, weather, local HTTP, reconnect and TLS separately. Small ordinary allocations can split DMA-capable blocks. No Wi-Fi or allocator changes.|
|MediaCard work and alternate catalog, current and candidate queues|PSRAM catalogs, 64 × 256 B record blocks, 10000 track cap. Queue header about 20632 B on target. Up to 157 blocks per queue. SDMMC driver and FAT handles have separate internal costs.|Keep old queue through candidate open for rollback. Failed allocation stops expansion. No internal savings counted. Measure overlapping queues and decoder reopen, then discard, ejection and recovery.|
|Inactive graphics and fallback|Px.cpp tries PSRAM then ordinary malloc for 27520 B. ps_ptr may use ordinary allocation without PSRAM or by explicit request. This differs from retrying a failed ps_malloc. Startup dictionary 20480 B is transient PSRAM.|No evidence that fallback ran. Trace allocation failures before removing recovery paths. No savings credited for existing PSRAM allocations.|

### P06 • High • stream recovery

Severe SYNTH stutter, apparent failure, retries and lag cleared after switching to a 90s station. No confirmed restart. Stations.h lists Nightride as HTTP MP3 320 kb/s (about 40000 B/s), versus several 128 kb/s presets. No live stream, redirects, codec, bitrate or network conditions verified. The engine handles Location, possible TLS, configured 3000/6000 ms connection timeouts, 4500 ms header guards, frame-based prefill and slow/lost input detection. Low input with five missed checks can trigger an internal HTTP retry. Decoder errors, insufficient supply, allocation failures, slow SD probes and scheduling delays remain distinguishable only with more evidence.

Confirmed source issue in Radio.cpp and Audio.cpp. A connected socket can set m_f_running before decoding, indefinitely renewing the outer watchdog across unsuccessful attempts. 4bcb3b2 accepts positive PCM callbacks after connect, resets retries on progress and starts each nine-second allowance after the blocking connect. Three outer retries then Failed if no progress. The limit covers consecutive no-progress attempts. Intermittent PCM can still renew it. Vendor internal reconnects remain independent. Progress precedes I2S delivery. Local pump and radio are serialized by the owner, local takeover stops a stream, station takeover yields the file, and connect clears stale progress. A01 remains unchanged.

Level 4 numeric events distinguish failed connect, no PCM with running and buffered bytes, and resumed polling gaps of at least 500 ms with buffer occupancy. A poll gap can include delayed task scheduling. Events cannot prove a particular decoder, server, allocation or I2S fault. No URL, title or network identifiers. Repeat SYNTH and the same control station after fresh boot, paused MD-349 and Stop, in foreground and background, with diagnostics open and closed. Compare gap timing, occupancy, stack and heap, UI lag and reset reason. Exercise offline recovery and station switch during retries.

### P07 • Intermittent startup, cause open

First boot animated, later static through cold boot, restored by manually reselecting and saving. Later dancer edit and restart and SLAY cold boot passed. Both boots read ui/startup. Missing or invalid values default to Classic, legacy style 2 retains option flags on Classic. Static bit 4 is independent. Startup taps persist immediately on successful putUChar. Preview, asset failure and dictionary failure do not write NVS. Fallback masks style in RAM. Dancer draft, Cancel, Back and Save use separate state and ui/dancers. No unrelated startup writer or migration found. Production host tests reload after missing assets and simulated fallback. No animation or persistence change.

Separate robustness issue for follow-up. openPrefs marks the handle open even if Preferences::begin fails, suppressing another open that boot. A failed handle also prevents normal saves. This alone does not establish a persistent change or explain the successful same-session save. Inject failed open then recovery in the shared settings fixture before changing shared namespace behavior. On recurrence record selected style, animation toggle, decoder counts, reset reason and asset version before resaving. Compare preview, warm restart and cold boot before and after unrelated Save and Cancel.

### Secondary findings

- F01. Production pause and clear bodies tested with unallocated storage, semaphore refusal and 32 uninterrupted cycles per mode on unchanged guarded buffers. Production LocalPlayer tested separately with fake engine rejection, paused restoration and successful replacement. No real-time concurrency claim.
- F02. Play and PlayUrl increment the serial only on off-to-on. Station change, automatic connect and background rendering keep it. Stop or local takeover clears intent. Selection caches only Classic, Men or Women and invalidates on preference change. Host serial/reconnect cases passed. Physical lifecycle still open.
- F03. 5f069ed validates nonzero capacity, free within capacity and minimum and largest within current free from one info call per pool. Invalid groups show unavailable. No cross-time comparison.
- F04. Level 4 records share phase and millisecond timestamp. Match within one boot, discard ambiguous or incomplete pairs. No in-tree parser requiring adjacency found. Separate enqueues permit interleaving and loss. Periodic sampling every 30 s plus state and operation checkpoints. Memory events bypass ordinary one-second suppression. No strict global pair rate cap. Queue remains 48 records within 8 KiB, oldest overwritten and counted, drain nonblocking for producers. Production queue host test forced three overwrites, detected the orphan and verified all surviving pairs. Test slow receiver and drop counters.
- F05. Host exercised four themes, EN/TR, long ASCII station and artist/title, all styles, hop/spin, CAT and SLAY, and Amiga tracker. VFD bounds station to 13/16 bytes, machine labels fit cells, scrolling uses slot-aware end. Paired short/long pixel checks held the non-Classic companion rectangle and tracker rows unchanged across 30 offsets. Classic PNG hash matched. No demonstrated overlap. Slot and geometry assertions do not prove every rendered glyph. Check Turkish glyphs and extreme poses on glass.
- P01. CAT response passed with occasional slow movement. Live beat expires after 300 ms, dance hold lasts two seconds, tempo hysteresis uses 92/100 and 126/134 BPM. No trace correlates confidence with the observed tracks. Keep approved motion.
- P02. Cancel restores the saved draft in place, Back leaves the page, Save commits. Retain the shared settings model.
- P03/P04. See ROUND9B_ACCEPTANCE.md for MD-349 observations.

### Paired physical comparison after separately authorized deployment

Use the same Wavy02, Wi-Fi, volume, theme, track, card and station. Record version, uptime, foreground page and allocation errors. For every row capture internal and PSRAM capacity/free/minimum/largest and DMA free/minimum/largest in bytes, plus task margins. Use matched numeric pairs through at least one 30 s interval. Establish the original warm sequence M01 local, M02 explicit Stop, M03 radio, M04 explicit Stop. Cold boot for M05 connected idle, M06 same local file and M07 same file after repeated pause/resume with final state explicitly recorded. Add a separate verified Stop. Compare settled 30 s and 120 s readings, then repeat three cycles including both snow modes. Compare largest blocks independently of total free. Record new lows per boot and any dropout, failed allocation or downward trend. Keep release blocked pending adequate measured margins.

## Independent Wavy02 baseline R10C (v2.0.3-114-g5f069ed)

Owner captures, each with 280,168 B internal capacity. DMA is a subset, never additive.

### 4.1 Internal RAM

All memory quantities are in bytes.

| ID | Workload | Used | Free | Minimum free | Largest block |
|---|---|---:|---:|---:|---:|
| R10C-M01 | Fresh boot, Wi-Fi connected, idle | 89% | 30,308 | 26,472 | 21,492 |
| R10C-M02 | MD-349 playing | 91% | 24,716 | 24,120 | 16,372 |
| R10C-M03 | MD-349 explicitly stopped | 89% | 30,308 | 24,120 | 21,492 |
| R10C-M04 | 90s radio playing | 90% | 27,520 | 24,120 | 19,444 |
| R10C-M05 | SYNTH radio playing | 90% | 27,472 | 24,120 | 18,420 |
| R10C-M06 | Radio explicitly stopped | 89% | 30,152 | 24,120 | 21,492 |
| R10C-M07 | MD-349 playing again | 91% | 24,552 | 24,120 | 16,372 |
| R10C-M08 | MD-349 after repeated pause/resume | 91% | 24,552 | 24,120 | 16,372 |
| R10C-M09 | MD-349 explicitly stopped again | 89% | 30,152 | 24,084 | 21,492 |
| R10C-M10 | Cabin snow with background playback | 91% | 24,060 | 18,968 | 15,860 |
| R10C-M11 | Snow globe with background playback | 91% | 24,108 | 18,968 | 15,860 |

### 4.2 Internal DMA memory

| ID | Free | Minimum free | Largest block |
|---|---:|---:|---:|
| R10C-M01 | 22,548 | 18,712 | 21,492 |
| R10C-M02 | 16,956 | 16,360 | 16,372 |
| R10C-M03 | 22,548 | 16,360 | 21,492 |
| R10C-M04 | 19,760 | 16,360 | 19,444 |
| R10C-M05 | 19,712 | 16,360 | 18,420 |
| R10C-M06 | 22,392 | 16,360 | 21,492 |
| R10C-M07 | 16,792 | 16,360 | 16,372 |
| R10C-M08 | 16,792 | 16,360 | 16,372 |
| R10C-M09 | 22,392 | 16,324 | 21,492 |
| R10C-M10 | 16,300 | 11,208 | 15,860 |
| R10C-M11 | 16,348 | 11,208 | 15,860 |


Static recovery is reflected in roughly 11.6–12.1 KB more internal free across comparable historical workloads. Initial player DMA free rose from 4,884 to 16,956 B. First Stop exactly restores idle free. Radio Stop leaves a 156 B difference in both pools, stable after the next player cycle, insufficient evidence of a leak. Pause/resume leaves all six availability readings unchanged. Both Snow scenes retain about 24 KB internal free. Lowest DMA minimum 11,208 B, smallest current largest DMA block 15,860 B.

Historical M01–M08 stand separately including unresolved M02/M08 attribution and missing comparable contiguous DMA data. These snapshots cannot establish long-term leak freedom, PSRAM lifetime, decoder ownership, audible continuity or causes of SYNTH or startup incidents. Acceptance remains open.

## Round 10D post-flash return — pending on Wavy02

After independent diff review and separately authorized deployment, record build version, uptime, reset cause, Wi-Fi condition, volume, track, card, station, theme and foreground page. Use the same device and workload order as R10C. For every row record internal used %, capacity, free, minimum free and largest block in bytes. Record DMA free, minimum free and largest separately. Record PSRAM capacity/free/minimum/largest and decoder counters, especially before and after startup preview and first entry to each Snow scene. Capture stack margins and allocation events. Compare at matched times, with repeated cycles and a long soak before drawing conclusions.

|ID|Workload|Internal|DMA|PSRAM|
|---|---|---|---|---|
|R10D-M01|Connected idle after fresh boot|—|—|—|
|R10D-M02|MD-349 playing|—|—|—|
|R10D-M03|Explicit Stop|—|—|—|
|R10D-M04|90s playing|—|—|—|
|R10D-M05|SYNTH playing|—|—|—|
|R10D-M06|Radio Stop|—|—|—|
|R10D-M07|MD-349 playing again|—|—|—|
|R10D-M08|Same track playing after repeated pause/resume|—|—|—|
|R10D-M09|Player Stop|—|—|—|
|R10D-M10|Cabin and background playback|—|—|—|
|R10D-M11|Globe and background playback|—|—|—|

- [ ] Repeat playing and paused MD-349 to radio and back, including recursive folders and navigation. Switch stations while connecting and playing. Stop during connect and intermittent playback, then restart. Check for hangs, old audio, missing first blocks, file lifetime and responsive controls. Log decoded PCM timing separately from audible results and I2S issues.
- [ ] With Random selected, navigate away and back. Disconnect network through exhaustion. Confirm dormant Failed permits update checks, then restore connectivity and retry on the first ordinary tap. Repeat via station selection. Check identity through both recoveries, automatic retries and station changes. Stop then Play starts a new selection which may match. Compare SYNTH followed by the previously successful control station in foreground and background.
- [ ] Check saved startup style and animation flag before edits, preview, unrelated Save/Cancel/Back, warm restart and cold boot. If the incident recurs, capture settings, actual display, boot conditions, PSRAM, asset and decoder counters before touching the setting. Check cycle, holidays, saver, dancers, display lock, game score and level calibration. Confirm Agenda, alarm and saved Wi-Fi survive. Check all three keyboards.
- [ ] Navigate, tap, stir and hold between both normal Snow scenes with background playback. Allocation injection remains host-only. SnowAllocation identifies Cabin by 420 and Globe by 170. Mask bits 1/2/4 mean picture/mask/particles. Zero indicates recovery. Existing per-event suppression can coalesce reports within one second.
- [ ] Keep historical M02 and M08 questions, SYNTH stutter and intermittent startup incident open. Record independent review and physical verdict separately before acceptance.
