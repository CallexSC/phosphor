# Lab Round 4 · Wavy02

Physical acceptance and release approval are pending. Record firmware ID, configuration, theme, language, power source and observations for each run. Keep prior candidates available for rollback. Use a developer device and existing provisioning and recovery gates. This checklist does not authorize flashing or enrollment.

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
