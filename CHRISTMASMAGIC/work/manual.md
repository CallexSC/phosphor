# Welcome to Phosphor

**Christmas Magic 2026 · Owner's handbook**

Robin, welcome to your little desk companion. Wavy brings together a retro electronic clock, weather station, digital music deck, internet radio, pocket organizer, tiny animated worlds and a few things to play with. It is designed to work locally, without a cloud account or subscription. Set it up the way you like; hide anything you don't use.

@themes VFD:vfd_clock.png|C64:c64_clock.png|Amiga:amiga_clock.png|Atari:atari_clock.png || One device, four visual personalities. Choose a theme to compare authentic clock captures.

**Your release:** Christmas-2026-RC1 · firmware `v2.0.3-126-g7134d85`. This manual covers that exact release, not older software that may still be on Wavy. To update, start with the firmware chapter. You needn't update just to read the manual.

> **Before connecting to Wi-Fi:** This personal Christmas build stores Wi-Fi profiles and Agenda records without at-rest encryption. The local browser interface is HTTP, not HTTPS. Secure Boot and flash encryption are disabled. Use a separate guest network with disposable credentials, avoid sensitive appointments, and do not give strangers physical access. The swipe lock is an input guard, not a password or data protection. Full backups can contain private or previously deleted information; never upload or share them.

## How to use this handbook

Use the chapter navigation or search above. Each chapter has stable links and previous/next navigation. Screenshots are actual 640 × 172 firmware-renderer images generated for this RC1 with simulated, fictional data and peripherals; they illustrate the interface, not new hardware or networking tests. Select a theme where available and open any screenshot for its full native image. Real time, radio metadata, battery percentages, names and appointments will differ. No network connection is necessary to read, browse, print or search this manual. Without JavaScript, the text and links still work and screenshots remain individually viewable.

@shot startup_system_welcome.png || A calm greeting, if the System presentation is selected. There are also a few things best discovered on the device itself.

# Hardware & battery

Wavy is the Waveshare ESP32-S3-Touch-LCD-3.49 V2 in its Case A enclosure. The following reference drawings are illustrations based on the supplied assembled-device photographs, not dimensioned manufacturer drawings. The photographs depict the case style; its color and installed software may differ from yours. The similar rear PCB photo was not treated as an exact Rev1.1 drawing.

@illustration hardware.svg || Exterior identification — front, button-side and rear perspective (schematic, not to scale). Refer to the physical markings on your own Wavy.

| Identification | Specification |
|---|---|
| Model / board | Waveshare ESP32-S3-Touch-LCD-3.49, V2, PCB Rev1.1, Case A |
| Processor | ESP32-S3, dual-core, revision v0.2 |
| Touch display | 3.49-inch capacitive IPS, landscape 640 × 172 pixels |
| Flash / PSRAM | 16 MiB flash; 8 MiB embedded PSRAM |
| Audio | ES8311 codec, mono speaker; integrated microphones (not a recording feature in this release) |
| Motion / time | IMU with accelerometer and gyro hardware; firmware uses acceleration for motion interactions; RTC for retained time |
| Connections | USB-C data/power; microSD (TF) slot |
| Battery | Case A uses one compatible 18650 lithium-ion cell; 3.7 V nominal-class single-cell supply. Confirm replacement compatibility with the actual board/case and existing cell. |

## The exterior

The long glass face is the touchscreen. The side with the three buttons includes RESET, PWR and BOOT, with the USB-C connection at the end. Use the enclosure icons and rear label to distinguish the buttons. The opposite long side has the microSD slot. USB-C supplies power and is used for firmware maintenance. Do not insert or remove a card while it is being used; use the SD eject control first.

The **PWR** button is used for power/visibility, **BOOT** for locking/waking and brightness, and **RESET** for a hardware restart if required. Reset is not a factory reset. During ordinary firmware updating do not use BOOT/RESET to enter download mode: esptool handles connection automatically.

## Battery polarity: read before replacing a cell

Your battery is already installed. Leave it installed unless replacement is genuinely necessary. The cell sits in the internal Case A battery holder, behind the enclosure. The actual holder has positive and negative markings. Do not rely on an illustration for which end is left or right when installed.

@illustration battery.svg || 18650 cell anatomy. The positive contact is isolated from the metal can by the insulating ring; the negative end is the opposite terminal. Flat-top positive contacts may be almost flush.

@illustration holder.svg || Safe matching of identified cell terminals to the actual holder markings. The diagram does not identify which end is left or right in Wavy.

**Match the + end to the + marking and the − end to the − marking in the actual holder.** A positive terminal often has a raised central contact and an insulating ring, but a flat-top cell may have little or no raised button. Use its printed polarity and terminal construction, never the ability to fit as a test of polarity. If you cannot identify both the holder's markings and the cell's terminals with certainty, stop and ask for help.

Use only a compatible, undamaged single 18650 lithium-ion cell of the appropriate voltage, terminal style and physical length specified for the Case A unit. The project lab used a Samsung INR18650-35E 3500 mAh cell; this is a reference, not a promise that every third-party 18650 or protected/button-top variant fits. Do not substitute other lithium chemistries, multiple cells, spacers, loose foil or adapters. Consult the manufacturer's specifications if in doubt.

- Disconnect USB, then fully shut Wavy down before opening the case or replacing the battery. Display-off alone is not shutdown.
- Inspect the wrap, positive insulating ring and terminals. Do not use a cell with damaged insulation, dents, swelling, corrosion, leakage, overheating or unusual odor.
- Never short the terminals, carry a loose cell alongside metal items, puncture it, bend it or reverse it. Never force it into the holder.
- A tightly fitted cell is not a reason to pry with a screwdriver, knife or other sharp/conductive tool. If it cannot be removed gently and safely, stop and ask a qualified person for help. Do not tear the wrapper.
- Charge with the device's intended USB-C power input and a suitable reputable USB supply in a dry, ventilated area away from heat and flammable materials. Do not charge a damaged or abnormal cell. If the device becomes unusually hot, disconnect power if safe and stop using it. Store away from moisture, direct sunlight and conductive objects.

No exact charge current, full-charge time, charge termination indicator or guaranteed runtime is specified in this manual. Battery percentage and the lightning symbol are estimates, not direct charger telemetry.

# Getting started

## First power-on

1. With the battery installed, hold **PWR** for about three seconds to start on battery. USB connection can also power the board. If nothing happens, connect a known good USB-C cable and supply, allow charging, and retry. Do not repeatedly manipulate the battery.
2. Enjoy the startup presentation. A tap skips it; the normal Clock page follows. There is no network prerequisite to opening the basic pages.
3. Swipe left or right to explore. Open Settings from the lower edge with a deliberate upward swipe, or continue sideways until Settings appears.
4. Choose **Region → Language** (English or Turkish), **Date & Time → Time Zone**, and **Region → City** for weather. The clock's time zone is independent of the weather city.
5. Connect Wi-Fi if desired. Set the date/time manually if you want to remain offline. Test the clock, volume and screen brightness. Hide pages you don't need in **Pages → Enabled**.

@shot settings_display_overview.png || Settings: select a category from the left-hand list. The descriptive right-hand panel is not a button until an actual item is open.

## Connect to Wi-Fi locally

Use Settings → Network → Wi-Fi. Tap the connection/status panel to manage networks. Select Nearby/Add network, wait for the scan, select the desired guest SSID, enter the password and submit. The keyboard provides case, numbers, symbols, delete and password visibility; hold/swipe gestures must not take you out of the editor. A slow or failed join shows a recoverable status. Only a successful candidate connection is saved; an incorrect password should not replace a working profile. Avoid sensitive network credentials on this build.

@shot wifi_networks.png || Nearby networks — choose the network you intend to use.
@shot wifi_password.png || Password entry (synthetic example); check case and symbols before submitting.

The device can save up to 16 profiles. Use Saved networks for profile selection, priority (0–9, 9 highest), auto-connect, editing and confirmed deletion; a manual hidden SSID entry is available. The manager reconnects eligible saved networks in the background without requiring internet for a local connection. Explicit Disconnect suppresses automatic retries until re-enabled/manual connection or restart; Disable turns Wi-Fi off and persists. A failed scan or join can be retried. Forget/Erase all in Wi-Fi settings is destructive to saved profiles; it is not the BOOT button's function.

For unusual setup situations the Wi-Fi page offers a **Phone setup AP**: explicitly activate the temporary password-protected setup network, use the displayed details/QR on a trusted device and finish or cancel it. It is not automatically opened on boot or when Wi-Fi fails. The established AP has a five-minute meaningful inactivity timeout and a maximum 15-minute session; it shuts down on completion/cancel. USB Improv is an additional setup interface for supported hosts, not needed for normal use. No open fallback network is intended. If the setup fails, stay offline or retry from Settings instead of resetting firmware.

## Time, weather and device identity

Network time (NTP) sets time when the Internet is available. Without internet use Settings → Date & Time → Set Time to enter local date/time and confirm. See the Clock chapter for retained/unset status and daylight-saving transitions. Choose the appropriate time zone separately, for example Brussels or Berlin. For weather choose the actual city, not necessarily the nearest time-zone city. A weather response never changes the clock zone. The City panel can perform an explicit IP estimate, which may be inaccurate; confirm only if correct. For custom coordinates use the local browser settings described below.

Set Settings → Personal → Device Name to personalize the device. Restart manually if the local network hostname needs to reflect a newly saved name. A display-name change is not a firmware update.

# Controls & navigation

## The page ring

The visible pages form a circular sequence: **Clock → Radio → MD-349 → Agenda → Weather → Timer → Focus → Hourglass → Fish Tank → Snow → Fireplace → Lighthouse → Ship → Lava Lamp → Tools → Play → Settings → Clock.** Swipe sideways to move through enabled pages. Clock and Settings remain available. Disabled pages are skipped; they are not uninstalled.

@illustration gestures.svg || Use gentle, deliberate finger gestures. Start edge shortcuts on the indicated edge, not in the middle of the display.

| Input | Meaning in normal operation |
|---|---|
| Tap | Select or activate the item under your finger; exact action depends on page. |
| Hold | Secondary action, e.g. change a visualization, reset a timer, toggle a setting. Avoid dragging while holding. |
| Swipe left/right | Move through the page ring, or return to Tools/Play from a sub-app. Games can reserve swipes during play. |
| Swipe up/down away from an edge | Volume on ordinary pages; lists, Agenda and editors can consume this instead. |
| Upward swipe from the bottom 16 pixels | Open Settings from an eligible normal page; use substantial travel. |
| Downward swipe from the top 16 pixels | Return to the originating page when Settings was opened via the shortcut. Complete/cancel any modal edit first. |
| Tap active screensaver/startup | Dismiss it; the entire gesture is consumed so no underlying action is intended. |

Horizontal movement takes precedence over an edge gesture. Slow, gentle edge swipes (often near the left side) work better than a short flick. Agenda, active games/tools, previews, lock screens, alerts, confirmations and keyboards own their interaction; finish/cancel those or return to an ordinary page before using the Settings shortcut. The Settings item list scrolls vertically or through row stepping, with Back to the parent category. In an ordinary Settings page opened via the ring, swipe sideways to leave.

## The physical buttons

| Button | Tap / short action | Hold or double action |
|---|---|---|
| BOOT | On an ordinary lit page: lock and darken. From darkness: wake to lock. In brightness panel: close. Acknowledge an active timer/alarm first. | Hold ~3 s: interactive brightness panel when applicable. Optional double-click from dark or visible lock: unlock if enabled. No Wi-Fi reset action. |
| PWR | Toggle screen on/off, or acknowledge active timer/alarm first. | Hold ~3 s to request actual shutdown; on battery hold to start. USB may keep the system powered. |
| RESET | Hardware restart. Only use when a normal restart is necessary; can interrupt writes/audio. | No normal Phosphor long action documented. |

@shot lock_locked.png || The swipe guard: wake to this view, then drag the handle from left toward the far right and release.
@shot brightness_boot_slider.png || BOOT hold: use the brightness slider, then release to apply. DONE, BOOT tap or inactivity closes it.

The lock is not a PIN or password. A completed swipe must travel substantially across the display; an incomplete one slides back. Settings → Personal → Lock Screen enables/disables BOOT double-click unlock and sets automatic locking. Automatic delays include 30 seconds; 1, 2, 5, 10, 15 and 30 minutes. By default auto-lock is off. When locked, background playback and timekeeping can continue; alarms/timers still take priority. Wake, acknowledge an alert and the original lock context returns where appropriate. Restart starts normally, not locked. The physical BOOT switch can occasionally miss very short presses; try a deliberate short press rather than pressing harder.

# Clock & weather

## Clock and daily alarm

@themes VFD:vfd_clock_12h.png|C64:c64_clock_12h.png|Amiga:amiga_clock_12h.png|Atari:atari_clock_12h.png || The 12-hour clock format includes the alarm's AM/PM context. Set 12/24 hour in Date & Time → Clock.

Clock displays current time, date, battery estimate, alarm and relevant status. Tap the alarm bell or hold the clock to toggle the alarm; tap the alarm hours to advance one hour and minutes to advance five minutes. Hours cycle through the day even in 12-hour display. Confirm AM/PM carefully. An alarm is one daily scheduled time, not an Agenda reminder or a calendar recurrence editor. It needs a valid clock. When it rings, tap to acknowledge, or use BOOT/PWR. Scheduled duplicate firing within the same local minute is suppressed; changing to a different due minute can ring again. There is no catch-up for a skipped time and no general snooze/weekday scheduler. The alarm can wake a dark or locked screen; a radio wake can take over MD-349 without resuming the old track automatically. If radio cannot play, the alarm has tone fallback. Test with a nearby time before relying on it; use an independent alarm for important commitments.

@shot vfd_clock_ringing.png || Alarm active; acknowledge before continuing normal navigation.
@shot clock_unset.png || If time is unset, synchronise or set it manually. Never assume a plausible but unverified date is trustworthy.

## Clock sources and daylight saving

Time is kept as UTC internally with verified RTC retention, converted using your selected local time-zone rule. Network synchronization is optional once valid time exists; an RTC-retained time is not freshly synchronized and may drift. Settings → Date & Time → Set Time shows status and allows editing the local date/time, review and confirmation. A skipped DST hour cannot be entered; a repeated hour may need an explicit occurrence choice. Use the retained-clock forget operation only for deliberate recovery/rollback when prompted, not every restart. Forgetting the RTC makes trusted time unavailable until manual set or network sync.

@shot settings_date_time_set_time_edit.png || Adjust the local date and time using the step controls, then review and confirm.
@shot settings_date_time_time_zone.png || Pick the local time zone; select a rule-bearing city or a clearly labeled fixed offset as appropriate.

## Weather

@themes VFD:vfd_weather_clouds.png|C64:c64_weather_clouds.png|Amiga:amiga_weather_clouds.png|Atari:atari_weather_clouds.png || Weather presentation in four themes. Forecasts and city data require internet access.

Weather shows the configured location's conditions and forecast where available. Select Region → City, choose a preset and tap the name to save, or explicitly request IP lookup then review the result. A custom LAN setting allows manual coordinates, label and supported online lookup. Temperature units are Celsius or Fahrenheit. A failed or offline cold boot can show unavailable/waiting weather; a previously fetched sample can remain until refresh. Weather refreshes in the background, normally on a roughly 20-minute cycle, with shorter retries after failures. It does not update the clock time zone. Tap relevant weather information to inspect the available forecast view. Forecasts are not emergency alerts or a substitute for official weather warnings.

@shot vfd_weather_forecast.png || Forecast view: weather samples reflect the selected location, not the clock's time-zone preset.

# MD-349 · Digital audio system

MD-349 plays music from microSD entirely offline. It has a dedicated retro deck and separate three-row library browser. Sound is mono through the same speaker/engine used by Radio. Only one audio source plays at a time; opening another page does not itself stop playback.

@shot md349_playing.png || The deck displays track name, position, mode, progress/duration where available, volume, audio format and analyzer.

## Prepare a card

Use a compatible microSD card with a readable FAT filesystem (FAT32 is a practical choice for a normal 32 GB card). Back up the card before any formatting on a PC. Wavy does not format it automatically. Copy ordinary supported audio files into the root or folders, e.g. Music/Artist/Album. No sync service or special media software is required. Eject from Windows before inserting it into a powered-down Wavy or an explicitly safe-to-remove device. If the card is not found, use the SD controls to mount/retry.

| Media | Support |
|---|---|
| MP3 | Main supported format. Unprotected conventional MP3 is the easiest choice. |
| AAC | ADTS AAC (.aac); common compatible streams/files. |
| M4A | Unprotected AAC in supported M4A containers; unusual atoms, DRM or other encodings may fail. Apple Voice Memos M4A was observed to fail on an earlier checkpoint; convert a copy to MP3 if necessary. |
| WAV | Supported PCM WAV (8/16-bit, mono/stereo input down to mono playback). Not every WAV encoding. |
| FLAC, Opus, Vorbis, DRM | Not supported in this build. |

## Library and PLAY ALL

@shot md349_library_root.png || Library root; tap folders to descend or select a track. The three-row listing scrolls with the arrows.
@shot md349_library_nested.png || Nested folder view. Use Parent/Root to go back without losing the running track; PLAY ALL includes playable descendants of the selected folder.

Tap **LIBRARY** to open the browser. Root goes to the card's top level; Parent goes one folder up and restores the former window. Use arrows to step the three visible rows. A track tap cues or selects it according to the current deck state; PLAY ALL builds a recursive queue from the currently open folder. This is different from selecting an individual file, and it does not require updating the index first. The active track is highlighted if present in the visible listing. Return to Player to see the transport. Browsing alone does not interrupt an active queue. Session folder and scroll position persist during page navigation, not across card changes or every restart.

Library Create/Update/Rebuild actions maintain a portable index on the card; the music files remain authoritative. Update discovers changes, Rebuild makes a fresh index. Stop local playback before mutations, wait for indexing and avoid removing the card. Cancel if needed: the prior valid index is retained where recovery succeeds. Missing, invalid or empty index does not mean your files were deleted. Browse live folders independently, including read-only cards where possible. No library is required for basic card use.

@shot md349_library_options.png || Library maintenance options. Indexing and playback are different operations.

Recursive PLAY ALL limits: up to 8 directory levels from root, 239 path bytes, 50,000 examined entries and 10,000 playable tracks, subject to runtime resources. Hidden/system and unsupported files are skipped. A limit, memory or scan error rejects the candidate rather than silently truncating the queue. Try a smaller or shallower folder. Replacing a huge queue can use substantial PSRAM; maximum-size physical performance is not established.

## Playback controls

Tap Play/Pause to start or resume; tap Stop to end the current playback. Previous/Next changes tracks (skipping directory rows during playing or paused transport; a paused skip cues the new track from its beginning). Change volume with the on-screen controls or ordinary vertical swipes. The mode selector cycles sequential playback, repeat one, repeat all/scope and shuffle; the on-screen mode indicates the active choice. A compatible track's EOF advances automatically in sequence. Progress may show dashes when duration is unknown. Track filename is the reliable title fallback; advanced tags or album artwork are not guaranteed. Controls may briefly show Busy while the shared audio/storage owner completes a request.

@shot md349_paused.png || Paused playback preserves the current file until selection/stop/other-source takeover.
@shot md349_repeat_one.png || Repeat mode is shown on the deck; select the mode that matches the listening session.
@shot md349_invalid.png || Invalid track: the file may be corrupt, unsupported or have an unusual container. Try a known-good MP3 or convert a copy on a PC.

Switch to other pages or an automatic saver without stopping the current track. Explicit radio play replaces the MD stream; radio stop does not stop local playback. Conversely selecting a local track can take over the radio. An alarm may acquire the radio. No automatic replay after eject, remount or failed new collection.

## Eject, mount and errors

Tap the storage/SD control from MD-349 or Settings → Storage → SD Card. Choose Eject, confirm, then wait for **SAFE TO REMOVE** before physically removing the card. Eject stops local playback, closes files/indexing and unmounts; a delayed or failed eject is not safe-to-remove. A deliberately ejected card stays unmounted until explicitly mounted. After insertion choose Mount and confirm. Do not remove while indexing, ejecting, mounting or reading.

@shot md349_safe.png || SAFE: it is now safe to remove the card after successful teardown.
@shot md349_no_card.png || NO CARD: tap and confirm the player restart/retry; this reinitializes MD-349/storage, not the entire Wavy.
@shot md349_library_unavailable.png || Library unavailable: use Retry or return to Player; existing playback need not be stopped merely to retry the library.

CARD ERROR / NO TRACKS / EMPTY / MISSING TRACK / READ FAILED have different causes. Check safe insertion, card format and a known-good file, retry or remount. A card removal or fault stops local reads; an uncertain teardown can require a normal restart. Do not format a card just because MD-349 reports an error.

# Internet radio

@themes VFD:radio_bars.png|C64:radio_c64.png|Amiga:radio_amiga.png|Atari:radio_atari.png || The Internet radio with its live-style display, shown in available theme captures (synthetic playback data).

Connect to an Internet-capable Wi-Fi network. Tap the Radio display to play/stop, or tap a preset genre/group to start it. Repeated taps on that genre step through its stations. Default groups are 80S, SYNTH, 90S, CHILL, LOFI, JAZZ and TR90, with stations assigned to each. Custom station groups can be configured from the trusted LAN settings interface with direct stream URLs. Station availability changes independently of firmware. Only direct MP3 and AAC audio streams are supported; a normal web page, HLS playlist, Ogg/Opus stream or authenticated website cannot be treated as a supported direct stream. Connecting may take time; the firmware retries bounded failures. If NO SIGNAL/FAILED is shown, tap play or the station to retry, or select a different working station. Some preset endpoints can fail even with Wi-Fi connected. No broadcaster availability is guaranteed.

@shot radio_connecting.png || Connection in progress. Give it a moment; a failed connection does not imply a broken speaker.
@shot radio_failed.png || A failed stream; retry or select another station. Check Wi-Fi and internet before changing settings.

## Visualizations and dancers

Hold the equalizer area to cycle visualization styles (including bars, peaks, mirror, scope, VU, cassette and other provided looks); hold the dancer area to change the visual presentation where supported. The animation uses audio-derived tempo/levels, not literal stereo channels. Choose Settings → Personal → Radio Dancers and select Classic, Female, Male, Random, SLAY or Cat, then Save. A random choice holds for the listening session until playback intent ends; it does not jump on each track or frame. Cancel leaves the saved choice intact. Station titles and metadata depend on the stream; some offer none.

@shot radio_dancer_cat.png || Cat dancer, one of the selectable styles.
@shot radio_scope.png || An alternative audio visualization. It is not a laboratory measurement.

Radio continues playing through ordinary page navigation, screensavers and display blanking. Return to Radio and stop when finished. Local playback, alarm ownership, network loss and shutdown can replace or end the stream; radio has live stop/reconnect, not a paused time-shift buffer. The same shared visualizer can reflect local music elsewhere. Volume changes apply to the shared output.

# Agenda · Personal organizer

The Agenda is a local organizer with up to 16 appointments. It is not a cloud calendar or an independent appointment alarm system. The saved title uses printable ASCII, and dates/times are local civil times under the selected time zone. Use a valid clock before relying on the upcoming list. Records survive ordinary reboot and offline use; they are not encrypted, and logical deletion is not secure erasure.

@shot agenda_multiple.png || The selected appointment is prominent; the next appointment appears below as a preview. Long selected titles scroll.

## View, create, edit and delete

Use Prev/Next or vertical swipes to step by one, or tap the next preview. Open Manage to see all records, including past events. Choose New or select a row and Edit. In the shared form pick the title, enter text on the keyboard, set date and time using the steppers (24-hour entry), review and Save. The page uses your global 12/24-hour display choice. A missing title, impossible date, nonexistent/repeated local minute or storage failure is rejected with a clear state. Correct the draft or retry; do not keep tapping Save blindly. Cancel explicitly discards the draft.

@shot agenda_manage.png || Manage lets you choose an existing appointment or create a new one.
@shot agenda_create.png || New appointment form. The date/time fields and title share a single form.
@shot agenda_keyboard_uppercase.png || Tap keyboard keys to enter the title. Change case, number/symbol layout and backspace; save/cancel before leaving.
@shot agenda_edit.png || Edit uses the same form. Check the entry and save when ready.
@shot agenda_delete.png || Delete requires explicit confirmation. Review the selected record, then confirm or cancel.

Horizontal gestures do not leave the form, keyboard or confirmation accidentally. Finish Save/Cancel first. The selected view refreshes after a change. Past records remain manageable; no catch-up alarms are created. Changing time zone keeps stored wall-clock appointment values, which may cause a civil-time conflict. A skipped or repeated new DST minute is rejected; edit conflicting records rather than assuming an absolute time conversion.

## Local-browser Agenda editor

Agenda offers a physical, temporary trusted-LAN editing session. Open its LAN/Edit option on Wavy and use the displayed local address and session code in a browser on the same permitted local network. The listener is on port 8081 during that explicit session. Client isolation on a guest network may block access: enable peer access only temporarily on a trusted isolated network if needed. Do not forward the port or expose it to the Internet. End the session on the browser and device when finished. A failed close or timeout is not proof of logout; close on the device. Device display-off closes the private Agenda view.

@shot agenda_lan_pairing.png || Temporary local pairing; all shown values are dummy examples.

If only one recoverable generation remains, Wavy can request physical consent before displaying recovered items, which may include deleted records. An unsupported or unusable store is not a blank calendar. Stop editing and seek assistance rather than reformatting. Settings, Agenda and backup images remain private despite the device's local input guard.

# Ambient worlds & automatic screensaver

Phosphor has seven selectable ambient scenes: Fish Tank, Snow, Fireplace, Lighthouse, Ship, Lava Lamp and Weather. Each is also an ordinary selectable page. That distinction matters: when looking at an ordinary interactive scene, its touches and motion affect the scene; when the automatic screensaver or Preview is active, a tap exits instead of operating the scene. The motion effects remain active without dismissing the saver.

## Explore the scenes

@themes VFD:vfd_fish_tank.png|C64:c64_fish_tank.png|Amiga:amiga_fish_tank.png|Atari:atari_fish_tank.png|Natural:natural_fish_tank.png || Fish Tank — natural and theme-rendered alternatives when corresponding authentic captures exist.

**Fish Tank:** tap to feed the fish; tilt to affect the scene. **Snow:** tap or gently shake to stir snow; hold to change cabin/globe. Holidays controls the winter lights. **Fireplace:** tap to wake the cat. **Lighthouse:** tap for a large wave. **Ship:** tap the water; motion can affect the sea. **Lava Lamp:** tap for new colors. **Weather:** displays the configured location and available forecast data. Move Wavy gently; never shake it hard or strike the screen.

@themes VFD:vfd_snow_cabin.png|C64:c64_snow_cabin.png|Amiga:amiga_snow_cabin.png|Atari:atari_snow_cabin.png || Snow cabin. Hold on the ordinary Snow page to switch to the globe.
@themes VFD:vfd_fireplace.png|C64:c64_fireplace.png|Amiga:amiga_fireplace.png|Atari:atari_fireplace.png|Natural:natural_fireplace.png || Fireplace — the cat may wake when tapped.
@shot vfd_lighthouse.png || Lighthouse scene; tap to raise a wave.
@shot vfd_ship.png || Ship and water scene.
@shot vfd_lava_palette_1.png || Lava Lamp scene, distinct from the full-screen utility Lamp.

## Automatic screensaver configuration

Open Settings → Display → Screensaver. ON/OFF determines automatic entry. Select Idle delay (1, 2, 5, 10, 15, 30 or 60 minutes), the scene mode, and Preview. Single chooses one specific scene. Random chooses a random allowed scene on each activation and avoids the preceding pick when possible; it does not rotate during one activation. Cycle rotates the selected/all scenes in the defined order; Each sets scene duration (15, 30, 60, 120, 300 or 600 seconds). All/Selected governs the eligible set in applicable modes. At least one scene must remain selected. Preview works even when automatic activation is Off. Tap to leave; normal idle timing resumes. There is no need to change page visibility to use a scene as a saver.

@shot settings_display_screensaver_single.png || Single: choose one scene and preview it.
@shot settings_display_screensaver_cycle.png || Cycle: picks from all/selected scenes and changes at Each interval.

Alarm/timer completion, lock and priority events can interrupt a saver. Editing private Agenda or Wi-Fi, games/tools and other modal states inhibit idle entry. Sleep/auto-lock can still darken or lock the screen. A saver preserves the underlying page and active audio; it is not USB sleep or a power-off event. Auto Page (Settings → Pages) is a separate ambient-page rotation in the normal ring.

# Timers, tools & games

## Timer, Focus and Hourglass

@themes VFD:vfd_timer_idle.png|C64:c64_timer_idle.png|Amiga:amiga_timer_idle.png|Atari:atari_timer_idle.png || The countdown timer. Bottom keys add preset minutes or clear; tap the main display to start/pause.

**Timer:** use the bottom minute keys (including the −1 minute adjustment) to build a countdown, then tap the main face to start/pause. Hold to reset; tap the clear key to return the timer to zero. A completed timer can wake the display and plays a notification; tap or press a button to acknowledge. It uses elapsed time rather than time-of-day. It is not an appointment reminder. **Focus:** tap to start/pause a work/rest session, hold to reset; use the focus/break timing settings in browser settings for your preferred intervals. Stay aware of notifications; this is a simple focus aid, not a productivity account. **Hourglass:** tap to cycle 5, 10, 15 and 20 minutes and refill the glass, then turn Wavy so the sand flows under gravity. Its behavior depends on orientation, not a precision stopwatch.

@shot vfd_focus_active.png || Focus session running; pause or reset when you need to.
@shot hourglass_vertical.png || Hourglass uses acceleration/orientation.

## Tools

@themes VFD:tools.png|C64:c64_tools.png|Amiga:amiga_tools.png|Atari:atari_tools.png || Tools tiles: tap to open, then swipe sideways to return.

| Tool | How to use it |
|---|---|
| Level | Place Wavy gently on a stable surface. Tap to set the current orientation as zero; hold to clear the reference. This is a relative indicator, not a calibrated construction instrument. |
| Coin | Tap or gently shake to flip a virtual coin; wait for its result. |
| Breathe | Tap to start/pause a four-phase inhale/hold/exhale/hold animation (four seconds each); hold to toggle the beep. Follow only if comfortable. |
| Score | Tap the relevant side to add one, hold to subtract one. Scores run 0–99. Tap the top-center reset twice within two seconds to clear both. |
| Lamp | Full-panel light. Opens at 25%, single taps advance to 50%, 100%, then OFF and return to Tools. Double taps cycle colors without changing brightness. |

@shot level.png || Level: tap to zero the displayed reference, hold to clear.
@shot score.png || Score: use the two score areas and the center reset control.

## The Lamp, not the Lava Lamp

@shot lamp_brightness_50.png || Lamp at 50%: the brightness overlay indicates the step. Captures cannot reproduce actual emitted brightness.

When opened the Lamp always starts at **25%**. The first deliberate single tap advances to **50%**, next to **100%**, next to **off and closed**. A double tap (two releases within about 280 ms) changes color only: warm/cool white, red, green, blue, amber and rainbow options are in the cycle. A single tap waits briefly to ensure it is not a double. Extremely fast doubles may occasionally be interpreted as singles; use two clear taps. Horizontal swipe returns to Tools; display-off or lock ends the Lamp. Ordinary screen brightness is restored on leaving: Lamp adjustments are temporary, do not persist a brightness preference and do not release normal Night Dim/battery policy. The Lamp is intentionally separate from the ambient Lava Lamp scene. Use full brightness sparingly on battery.

## Play

@themes VFD:play.png|C64:c64_play.png|Amiga:amiga_play.png|Atari:atari_play.png || The three Play games. Tap a tile, then follow the game's title/pause prompts.

**Keeper:** tap a lane to light it and guide ships safely. Hold to pause; during active play swipes are reserved, so pause or return to title before swiping sideways to the tiles. **21 (Blackjack):** a ten-hand match, most hands won takes the match. Tap the available Hit/Stand choices, or gently knock once to Stand and twice to Hit where enabled. Do not actually strike the glass or enclosure hard. **Runner:** tap the top half to jump, bottom half to duck and avoid obstacles. Follow the in-game prompts for restart/pause and swipe sideways from the appropriate title/pause state to return. Game progress pauses while the display is dark; no physical action can bypass lock. Games are offline and need no SD card or account.

@shot keeper_ready.png || Keeper: use the lanes to protect the harbor.
@shot blackjack_play.png || 21: play a hand and keep track of the match.
@shot runner_run.png || Runner: upper and lower areas control movement.

# Complete Settings reference

Settings has eight categories and 22 items. Open from an eligible bottom-edge swipe or the normal page ring. Choose the left list category, then its actual row; the category summary on the right is descriptive. Scroll to reveal further items. Back returns to the previous level and preserves the list viewport. In typical value panels, the left/right controls step through choices; a center value or explicit Save applies where indicated. Some choices are immediately saved while staged edits require confirmation. If the panel reports SAVE FAILED, keep the previous active setting in mind and retry carefully. Never assume a preview alone is saved.

## Display

@shot settings_display_theme.png || Theme selection; choose the appearance of the entire UI.

| Path | Options and effect |
|---|---|
| Display → Theme | VFD, C64, Amiga, Atari. Changes the color and visual design across pages. Natural appearance exists for some ambient artwork, not as a fabricated fifth global theme. |
| Display → Brightness | 5–100%; panel arrows step approximately ten percentage points. BOOT hold offers fine adjustment. Deliberate adjustment can override current dim caps; persisted configured brightness is separate from applied level. |
| Display → Night Dim | Off, 22:00–07:00, 23:00–07:00, 00:00–08:00. Uses local clock and a 15% ceiling at night. A deliberate brightness adjustment releases the current night ceiling until the window ends or restart. |
| Display → Screensaver | ON/OFF, idle delay, Single/Random/Cycle, Scene(s), All/Selected, Each (Cycle only), Preview. See Ambient worlds for all timings and behavior. |

@shot settings_display_night_dim_scheduled.png || Night Dim offers fixed overnight periods. It is not a permanent 15% brightness preference.

## Date & Time

| Path | Options and effect |
|---|---|
| Date & Time → Clock | Toggle 24 HOUR / 12 HOUR. Includes alarm and Agenda presentation; time storage remains canonical. |
| Date & Time → Set Time | Status of trusted time; edit local date/time; review/confirm; resolve repeated DST occurrence if applicable; forget RTC with explicit confirmation. NTP synchronization can set trusted time after internet connection. |
| Date & Time → Time Zone | Select and tap to save one of 72 supported clock choices (some are fixed offsets, labeled as such). The zone changes local presentation of the retained absolute instant, not weather coordinates. |

@shot settings_date_time_set_time_status.png || Time status distinguishes retained, synchronized, manual or unavailable time. Verify it after a firmware change or long shutdown.

## Region

| Path | Options and effect |
|---|---|
| Region → Language | English or Turkish; changes UI labels. |
| Region → Units | °C (Celsius) or °F (Fahrenheit). |
| Region → City | Cycle among 76 weather presets, tap name to save a staged candidate. On current value, tap for explicit IP estimate; review before saving. For a custom label/latitude/longitude use trusted LAN settings. |
| Region → Holidays | By Date, Always, Off. Controls winter holiday lights on Snow; not a public holiday calendar. |

@shot settings_region_city.png || Choose the weather location separately from the time zone.

## Pages

| Path | Options and effect |
|---|---|
| Pages → Enabled | Choose page with arrows, tap its name to show/hide. Clock and Settings always shown. Other ring pages can be hidden without deleting data. |
| Pages → Auto Page | Off, 1, 5 or 15 minutes. Automatically turns eligible ambient pages after inactivity. Does not launch games, private editors or media navigation. Pauses during interaction, saver or alerts. |

@shot settings_pages_enabled.png || Select one page at a time and toggle its visibility. This is how you simplify your own Wavy.

## Network

Settings → Network → Wi-Fi: current connection and local address; manage enable/disable, disconnect/resume, saved profiles, nearby discovery, manual/hidden SSID, priority and automatic policy settings, editing, confirmed deletion and erase-all, and explicit phone setup AP. A profile stores ordinary NVS data after connection success. Never confuse deletion with secure erasure. See Getting started for the actual connection flow.

@shot settings_network_wifi.png || Wi-Fi status and entry to management.
@shot wifi_saved.png || Saved profile list; select a profile to inspect/connect or edit policy.
@shot wifi_profile.png || Change priority and Auto policy, then Save policy. Editing network identity/password requires fresh password input.

## Storage

Settings → Storage → SD Card: mounted/unmounted status, cached capacity/free space, confirmed Eject or Mount/remount, progress and recoverable errors. Capacity is sampled by the media owner at mount, not continuously re-counted; an unavailable figure is not zero free space. Safe eject coordinates local audio, files and indexing. Never remove until safe. See MD-349 for library and media recovery. Settings does not provide an automatic card-format feature.

@shot settings_storage_sd_mounted.png || Mounted card information and available eject action.

## Personal

| Path | Options and effect |
|---|---|
| Personal → Device Name | Edit using the shared keyboard, review/save. ASCII letters normalize to lowercase; digits retained, separators normalize. A LAN-suggested name requires local review/save. Network DHCP/mDNS name changes after restart. |
| Personal → Startup | Classic, Phosphor System, None and the two Christmas choices (Crash Override, Cereal Killer). Tap Style to cycle. Animation/static and Greeting controls appear where applicable. Preview uses the selected presentation, tap to skip. If assets unavailable, Classic fallback. No new behavior is implied by any animation. |
| Personal → Lock Screen | Swipe lock, optional BOOT double-click unlock (enabled by default), Auto Lock Off/On and delay 30 s/1/2/5/10/15/30 min. No PIN, no remote secure login, no protection against flash extraction. |
| Personal → Radio Dancers | Classic, Female, Male, Random, SLAY, Cat; Save/Cancel. Changes dancer presentation, not radio station or decoding. |

@shot settings_personal_device_name.png || Device identity panel; a locally saved name takes effect on-screen, with network name refreshed at restart.
@shot settings_personal_startup_system.png || Select/preview System or another startup presentation. The Christmas surprises are intentionally not pictured here.
@shot settings_personal_lock_screen.png || Configure automatic locking and optional BOOT double-click.
@shot settings_personal_radio_dancers.png || Choose a dancer style and explicitly Save or Cancel.

## System

| Path | What it provides |
|---|---|
| System → About | Firmware version, release/build labels (UNSET is expected in this RC1), hardware and local address/support link where displayed. Verify the Git-derived version after an update. |
| System → Help | Short on-device reminders for gestures, clock, radio, timers, scenes, tools, play and buttons. Some inherited hints predate the final Lamp behavior; use this manual's final tap/double-tap instructions. |
| System → Diagnostics | Battery, Power, CPU, RAM, PSRAM, Storage and System panels. Technical read-only state, not commands or self-test certification. Scroll the list to see all panels; Back returns to System. |

@shot settings_system_about.png || About: the verified firmware version is the most useful identifier when asking for help.
@shot settings_system_diagnostics_cpu.png || CPU: load per core over a measurement interval, current frequency, internal chip temperature where available, and other system readings. First sample or invalid interval may be N/A.
@shot settings_system_diagnostics_ram.png || RAM: allocatable internal byte-addressable heap (not all installed SRAM), current free/used, minimum and largest block, plus DMA-capable information as available. High usage is not automatically a leak.
@shot settings_system_diagnostics_psram.png || PSRAM: separate external heap, not added to internal RAM percentages. Capacity, free/minimum/largest and startup allocation counters where displayed.
@shot settings_system_diagnostics_storage.png || Storage: application/OTA capacity, assets, writable filesystem and cached card snapshot. Values are rounded and unavailable while ownership/measurement is uncertain.
@shot settings_system_diagnostics_system.png || System: chip, revision, version, uptime, active application slot and raw reset reason. Avoid sharing device-specific information publicly.

## Additional local browser settings

If Wavy and your computer/phone are on the same permitted trusted network, open the local settings address shown under Wi-Fi/About in your browser (normally the device's HTTP `/settings` page). Do not expose this service to the Internet, work networks or untrusted clients. A guest network with client isolation may block it; only permit local peers temporarily when necessary. The local interface is not authenticated administration or HTTPS. Its request header is not a password. For privacy, do not enter sensitive credentials or records in an untrusted browser session.

The LAN page exposes Device Name proposal (physical Save required), location lookup/custom weather label, latitude −90…90 and longitude −180…180, time-zone selection, display language, clock format, temperature, night dim, visible pages, focus/short/long break durations (1–180, 1–60, 1–120 min respectively), radio groups and station names/URLs. Use its explicit save actions, review values and refresh after saving. Radio names are limited to 16 letters in the editor; URLs must be actual compatible direct audio streams. Keep custom settings and radio endpoints private where appropriate. Agenda is edited via its separate, time-limited local session, not by opening settings. Internet is needed for geographic lookup, forecast or streaming, not for the ordinary local page itself.

# Power management

## Battery display and power policy

@shot clock_charge_indicator.png || Lightning icon is inferred from battery voltage, not a direct USB/charger sensor. It can lag after connecting or unplugging.
@shot settings_system_diagnostics_battery.png || Diagnostics → Battery: raw/calculated/filtered voltage estimate, valid samples and age/status. Not a calibrated charge meter.
@shot settings_system_diagnostics_power.png || Diagnostics → Power: configured SET, effective EFF and last-commanded CMD brightness. CMD is not a measured LED current or physical light output.

The battery gauge is voltage-based and smoothed. Charging, load, temperature and recent voltage history can change the indicated percent, even without an equivalent change in stored charge. The lightning bolt uses a two-minute trend and high-voltage heuristic; it can remain after unplugging. Power source may display UNKNOWN because direct charging telemetry is unavailable. Invalid or stale measurements retain an earlier estimate and are marked in diagnostics. Do not rely on exact remaining percentages or a fixed runtime. Charge before the battery gets very low; do not intentionally deep-discharge it or leave it unattended when behaving abnormally. No independent new critical-voltage shutdown threshold was established.

After warm-up, a valid estimate below 20% can automatically enter the battery brightness restriction (10% ceiling) when charging is not inferred. Three consecutive valid estimates at or above 22% release the episode; a deliberate brightness adjustment above 10% releases the current battery cap. Night Dim independently caps light at 15% during its configured window, and a deliberate adjustment releases the current night window. Darkness overrides both. Lamp has its own temporary intensity; when it closes the usual brightness policy resumes. Brightness changes and estimated battery readings may take a moment to settle.

## Display-off, lock, shutdown

- Screen off: panel rendering/backlight are gated. Network, elapsed timers, alarms, audio and other background work can continue. Screen-off does not necessarily mean low-power deep sleep.
- Auto-lock: a configurable inactivity timer locks and darkens. Wake to the swipe guard; optional double-click BOOT unlock. Brightness panel closes after DONE, BOOT or approximately eight idle seconds.
- Automatic screensaver: a visible animated scene, consumes energy and does not shut down Wavy. Auto Page similarly cycles normal scenes.
- Actual shutdown: hold PWR about three seconds; it stops/cancels audio and requests power-latch release. USB can sustain the board after this request. Do not treat screen darkness while on USB as proof of electrical isolation. Disconnect USB and shut down before battery maintenance.

Battery-powered use, screen-off, lock, audio continuity and startup have been exercised on lab builds, but exact runtime depends on battery condition, brightness, speaker, network, animations and workload; no guaranteed duration is specified. Long-running media/memory and all hardware corner cases remain outside exhaustive acceptance.

# Offline operation & storage

| Works without Wi-Fi | Requires Wi-Fi / Internet |
|---|---|
| Clock and local alarm after trusted manual/RTC time, timers, Focus, Hourglass, ordinary Settings, themes, lock, tools and games | NTP synchronization uses internet when available |
| MD-349 with a readable SD card, local file playback and library | Internet radio requires an internet-capable network |
| Agenda local view and offline create/edit/delete | LAN browser Agenda editor and local settings require network peer connectivity (not necessarily internet) |
| Ambient scenes and automatic saver; a previously fetched weather sample may remain visible | Fresh forecast and IP/online city lookup require internet |

Wavy uses internal flash for firmware, assets and persistent preferences/appointments. The SD card holds music and the rebuildable music index. No card is required for basic clock, weather display, games, tools or Agenda. Wi-Fi profiles, device name, language, display settings, page choices, alarm and Agenda are ordinarily retained over restarts. Media browser position and playback queues are session state; restart is not a guaranteed playback-resume feature. Clock retained time is distinguished from fresh synchronization. Use backups before updates because retention does not equal data safety.

Local Wi-Fi profile deletion and Agenda record deletion remove logical records only. Copies can remain in flash or prior backups, and recoverable Agenda generations may contain older content. The RC1 is intentionally unenrolled/ordinary storage, not hardened for sensitive information. A factory erase, enrollment or security transition is not part of this owner's manual.

# Care & maintenance

Clean the enclosure and screen with a soft dry microfiber cloth; disconnect USB and power off first. If necessary use a slightly damp cloth, avoiding openings and excess liquid. Do not spray cleaners inside, immerse the device, use abrasive materials, or apply pressure to the glass. Avoid heat, dampness, strong sunlight, metal debris in ports, shocks and tightly bending cables. Keep a safe workspace when changing a card. See Hardware & battery for mandatory polarity and handling advice.

Back up irreplaceable SD files on your PC. Use the full verified flash backup procedure before updating, and keep it outside the distribution folder. Don't overwrite a previous backup. Prefer the normal compatible partial firmware update; no Internet OTA installation is needed for this distribution. Don't install upstream firmware simply because a notification refers to a different project release. The Christmas fork includes distinct functions and storage assumptions.

# Firmware updates & recovery

The following complete guide is the canonical standalone flashing guide, rendered from the identical Markdown source. You can also read a plain Markdown copy in the distribution's `Update` folder. This is not a connection to Wavy, and the manual never executes any commands. Copy one block at a time into PowerShell, check its results, and honor the stop conditions. Never skip the backup stage.

@guide

# Troubleshooting

| What you see | What to check |
|---|---|
| Device will not start on battery | Hold PWR ~3 seconds; connect a reliable USB supply to charge. Verify the compatible cell if replacement is required; don't pry or reverse the battery. If startup continues to fail, seek help. |
| Display dark but music still plays | Screen is off or locked, not necessarily shutdown. PWR/BOOT wake as applicable; swipe unlock if locked. BOOT hold changes brightness. |
| Swipe unexpectedly changes volume | Start Settings entry at very bottom, move substantially straight up; use a gentle swipe. Modal views own touch; cancel/save the current editor first. |
| Cannot return from Settings | Finish staged edit or confirmation. Shortcut-opened Settings returns via top-edge downward swipe; ordinary Settings can exit sideways. |
| Wrong time/date or alarm missing | Check Date & Time status, correct zone and valid manual/RTC/NTP time. Review AM/PM and enabled bell. Alarm is daily time-of-day, not a catch-up or calendar reminder. |
| Forecast doesn't update | Select correct weather city and save. Check Internet; wait for refresh. Device may be offline or data unavailable. Time zone is a separate setting. |
| Wi-Fi scan/join fails | Ensure enabled, retry nearby scan or manual SSID, check password. Try a trusted isolated guest network. Failed candidate should not replace a working profile. |
| Browser cannot connect | Verify same local network/address, guest isolation and appropriate session. No port forwarding; use trusted peers only. |
| NO CARD / CARD ERROR | Check SD using safe eject/remount. Test a known readable card and file; do not format without independently backing up data. |
| Empty/invalid library | Wait for loading, retry or use live folder browsing. Explicit Create/Update/Rebuild after stopping playback if necessary. |
| INVALID TRACK / missing duration | Test standard MP3, confirm file exists, convert copy of unsupported container. Not all AAC/M4A/WAV variants decode. |
| Radio connecting / NO SIGNAL | Check internet and direct stream format. Retry once or choose another station. Some endpoints stop working. |
| MD stops when radio starts | Expected shared audio ownership: playing a new source replaces the previous one; ordinary page navigation alone does not. |
| Agenda empty or time warning | Verify clock; Manage shows past records too. Review changed-zone conflict and recovery prompts. Do not erase a damaged store. |
| Unexpected battery jump/bolt | Voltage and trend-based estimate, not direct USB sense. Check battery/power diagnostics; wait for readings to settle. Do not use estimates as charging confirmation. |
| Saver seems stuck | Tap once to exit; motion alone is not dismissal. If lock is active, wake and unlock. A stuck/unresponsive unit may need a restart after ensuring no writes in progress. |
| Firmware update fails | Follow the separate step-by-step firmware recovery section, keep backups private, stop on a mismatch. Do not force flash or erase. |

If you encounter persistent overheating, smell, damaged battery insulation, electrical damage or unusual charging behavior, stop using the device and seek appropriate hardware assistance; firmware flashing is not a remedy for a hardware safety problem.

# Technical reference & acknowledgements

## Terms

| Term | Meaning |
|---|---|
| VFD | Vacuum fluorescent display; Phosphor's retro-inspired visual identity, rendered on IPS pixels rather than a real VFD. |
| RTC | Real-time clock retaining time independently of Internet synchronization; its validity/accuracy must still be checked. |
| Wi-Fi / LAN / NTP | Wireless local network; local area network; Internet time synchronization protocol. |
| NVS | Non-volatile storage for small flash settings and Wi-Fi profiles; ordinary/unencrypted in RC1. |
| PSRAM | External working memory for UI and audio buffers; 8 MiB fitted on this board. |
| Firmware / assets | Executable application and separately flashable read-only image/font/visual asset pack. |
| OTA slot | One of two application regions; the selector determines which image boots. |
| SD / TF | Removable microSD card; separate from internal firmware flash. |
| COM port | Windows serial device identifier used by esptool. |
| SHA-256 | A 256-bit file fingerprint used to verify exact bytes. |
| Secure Boot / flash encryption | Separate hardware/software security protections; neither enabled in the personal RC1. |

## Release identification and credits

Phosphor is based on the open-source project by **Melih Koray** (github.com/melihkoray/phosphor), customized in Alex's fork (github.com/CallexSC/phosphor), branch `christmas-2026`. Exact Christmas source: `7134d858b3adf13ff285afb1412578ae2b5eb2f9`; firmware `v2.0.3-126-g7134d85`. Phosphor is distributed under GPL-3.0; retain the copyright and license of the original project and compatible third-party components. Hardware and product reference photos are associated with Waveshare. Other marks and media remain the property of their respective owners. This private gift edition includes locally prepared cosmetic content with wider redistribution rights not established; please do not publicly distribute its asset pack or extracted artwork.

The firmware package and manual are separate from physical-test certification. RC1 component hashes match the released manifest and recorded build; host captures are authentic rendering, not evidence that every physical scenario was exercised. Exact battery orientation in the actual compartment, electrical cutoff/charging specifications, all radio endpoints, full large-library performance and encrypted storage qualification are intentionally not claimed. Source and license information accompany this distribution; external links are references only and not required for offline reading. For updated product documentation, see docs.waveshare.com/ESP32-S3-Touch-LCD-3.49; for technical flashing reference see docs.espressif.com/projects/esptool/.

Made for Robin, Christmas 2026. Enjoy your Wavy — and let the surprises surprise you.
