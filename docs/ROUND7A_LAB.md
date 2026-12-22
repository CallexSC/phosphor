**Round 7B hardware confirmation** — Operator verified Wavy Rev1.1. ESP32-S3 rev 0.2 at 240 MHz, 16 MiB flash, 8 MiB OPI PSRAM, 640 × 172. Wavy02 uses Samsung INR18650-35E nominal 3500 mAh. USB, charger state, termination and current remain unavailable.

# Round 7A · Wavy02 measurement sheet

Use with [O1–O7 and component references](ROUND7A_INVESTIGATION.md). No measurements below have been taken. No firmware or configuration changes required for the first pass.

## Collection

1. Record run ID, installed version, board revision, cell markings/age, ambient conditions, meter model, range, resolution, specified accuracy and probe points. Use voltage mode only across safely accessible battery terminals with insulated probes. Skip inaccessible points. Keep protection intact. Use normal approved charging and normal use only. Stop at normal conservative recharge, unexpected heat, damage or instability. Never seek shutdown, repeat a long zero run, probe fine-pitch live parts or derive cutoff from this sheet.
2. Keep network, station/track, volume, orientation and room conditions consistent. Record actual configured and effective light where available, Night Dim, prompts, lock, scene and transitions. Use existing settings and skip unavailable states. Timestamp on an independent clock. At each steady point take three readings 10 s apart after about 3 minutes, plus the immediate reading for changes. Note unstable values rather than averaging across transitions. Repeat in reverse workload order at comparable levels on a second day.
3. **Now** read percent where visible. On a trusted LAN read only battery_v (filtered, 0.01 V), uptime_s, reset, fw, display, brightness and dim from /status if available. Transcribe only needed fields, never archive the full response. Keep request rate consistent and include a no-poll control. Do not wake or switch pages to read hidden values. Leave unavailable fields blank. With PC USB and a receiving serial console, capture only BAT raw count mean, mv (unfiltered reconstructed battery), filtered_mv, pct, inferred_charge and samples. Check time/order and losses. Opening serial or plugging in can change power or reset the board. USB serial alone cannot establish the unplugged raw value.
4. **Later instrumentation gate** requires synchronized unplugged raw mean, direct mean calibrated pin mV, reconstructed mean, filtered mV, count, age, sequence and uptime across changes. A bounded volatile history viewable after the workload would avoid changing it. No persistent trace. Current mv/3 approximates mean calibrated pin mV after rounding. It is not an independent divider measurement. Record observed LED and cable separately from firmware inference.

Copy the header and expand each row per observation. Unique key = run + step + elapsed seconds + repeat. Use NA for unavailable values. Include event-relative times in notes.

~~~csv
run,step,elapsed_s,repeat,state,USB_LED,brightness_dim_display,cell_V,pin_V_optional,UI_pct,uptime_reset,raw_mean,pin_mV_cal,bat_mV_mean,filtered_mV,pct_est,inferred_count,age_seq,notes
A,M01,,,normal charge end observed powered off,,,,,,,,,,,,,,record LED before disconnect
A,M02,,,unplugged off rest,,,,,,,,,,,,,,0 and 5 and 20 min
A,M03,,,boot battery idle Wi-Fi connected,,,,,,,,,,,,,,first display and settled
A,M04,,,normal clock typical brightness,,,,,,,,,,,,,,reference
A,M05,,,lower then higher available brightness,,,,,,,,,,,,,,return to M04
A,M06,,,active saver,,,,,,,,,,,,,,fixed scene then rotation and tilt
A,M07,,,auto-off idle,,,,,,,,,,,,,,compare manual lock separately
A,M08,,,MD-349 playing visible,,,,,,,,,,,,,,same track and volume
A,M09,,,MD-349 background screen off,,,,,,,,,,,,,,check uninterrupted audio
A,M10,,,radio playing visible,,,,,,,,,,,,,,same stream and volume
A,M11,,,radio background screen off,,,,,,,,,,,,,,note reconnects
A,M12,,,normal discharge reference workload,,,,,,,,,,,,,,every 15 min and at changes
A,M13,,,PC connect after ordinary charge,,,,,,,,,,,,,,before and after
A,M14,,,PC disconnect,,,,,,,,,,,,,,watch uptime and relaxation
A,M15,,,USB at ordinary recharge point,,,,,,,,,,,,,,never force depletion
A,M16,,,normal charging,,,,,,,,,,,,,,every 15 min and LED changes
A,M17,,,manual shutdown unplugged after normal use,,,,,,,,,,,,,,immediate and 1 and 5 and 20 min
~~~

For M13–M15 sample at −30, −5, 0, +5, +10, +30, +60, +120 and +180 s where practical. Note UI refresh time, reset, missing samples, cable type and host enumeration. Repeat separately with normal power-only supply if available. Compare a load change without USB. Do M17 on a separate discharge if necessary. Repeat M04–M11 at early, middle and later ordinary charge levels. Take M04 again between loads to separate drift from sag.

## Decisions from the data

- Compare simultaneous unfiltered battery mV minus 1000 × cell V across charge levels and loads. Separately compare filtered minus unfiltered to quantify lag. Report median bias, range, repeat spread, meter uncertainty including digits, ADC rounding and time mismatch. Reject failed/stale pairs. A rounded LAN value can screen for gross differences only.
- Only if already safely accessible to a qualified operator, compare board VBAT and BAT_ADC against the same board ground at steady load. A single meter can bracket pin readings with repeat VBAT readings. Ratio = VBAT / pin V. Compare calibrated pin mV with meter pin mV and terminal V with board VBAT independently. Account for probe loading (nominal source resistance 66.7 kΩ, a 10 MΩ meter lowers the tap by about 0.66%). Without isolated points or known meter impedance label only aggregate error. Never adjust gain from percent.
- Repeat M12 on separate matched runs with a fixed workload from comparable ordinary start to the same conservative stopping condition. Plot voltage against elapsed fraction. Remaining fraction of that **observed interval** is a runtime proxy only. Report incomplete tails as unknown. Compare repeat runs held out from fitting, include step recovery and repeat with different loads and cells. No extrapolation to chemical empty or full.
- True charge-reference testing requires independently integrated battery current with a suitable calibrated logger and safe approved setup. Energy needs paired voltage and current. USB input measurements include charging and conversion losses. Measure display, motion and analysis variants one at a time with identical workloads and repeated controls, including wake time, dropouts, memory minima and largest blocks. No board modification authorized. Stop before choosing coefficients, profiles or savings claims if references are missing.

## 7B synchronized pass (pending, supersedes earlier collection order)

Use the safety and repeat controls above. Film meter and Battery page together with an independent clock. Under System → Diagnostics scroll past System to Battery and Power. Capture Power before and after each series. Match by sample number or mark unmatched. Display refresh is ~1 s while visible. Record dark tests externally with /status only where appropriate. Opening Settings changes the workload.

Battery shows attempt number and valid count of eight, rounded mean raw count and calibrated pin mV, calculated terminal mean mV, filtered mV and estimated percent. Means use successful conversions only. Age is ms since last good batch. INIT seeds, FILTER updates, STALE means >10 s since a successful latest attempt, INVALID means zero valid with old filter retained if available. Dashes mean unavailable. Interval is ms between attempts. Power shows uptime seconds and reset code, configured, effective and last commanded light, night ceiling or override, low episode ceiling or manual override. USB and charge are unknown. Record cable changes by observation.

```text
ID,repeat,external_time,cable_action,load,DMM_mV,seq,ok,raw,pin_mV,calc_mV,filter_mV,est_pct,state,good_age_ms,interval_ms,up_s,reset,set_pct,effective_pct,command_pct,night,low,notes
[ ] B01 Stable unplugged paired readings. Compare calc minus meter and filter minus calc.
[ ] B02 Normal restart. Record earliest visible sequence, reset and settling. Mark missed seed.
[ ] B03 Attach USB. Capture two batches before and every batch for three minutes after.
[ ] B04 Disconnect. Repeat B03 timing. Distinguish reboot from an uninterrupted filter.
[ ] B05 Repeat B01–04 at fixed brightness under idle, background radio and MD-349 loads.
[ ] B06 At natural low entry verify 5, 10 and 70 settings across episodes. Check 15 night cap.
[ ] B07 Raise manually. Repeat samples, change pages, saver, lock, PWR, timeout, wake, alarm and acknowledge.
[ ] B08 Check recovery after three estimates >=22%, next natural low, reboot and saved level.
[ ] B09 Later run longer discharge series above only after paired data review.
```

## 7C LABWAVY brightness pass · pending

After independent review and separately authorized installation, retain every earlier check. Record firmware, language, window, display state and each sample above. Power SET/EFF/CMD (AYAR/ETK/KOM) shows preference, policy target and last driver command in percent. CMD is software history. It cannot confirm PWM, emitted light or consumption. Blocking fades, Lamp and a dark screen cannot be inspected live on this page. Film transitions externally and record first visible and settled values. Mark inaccessible samples unavailable.

- [ ] C01 With no restrictions compare 70/70/70. Adjust via Settings, BOOT release and intentional LAN request. Open Power immediately after each. Compare all three with the new setting and repeat in English and Turkish. Check unchanged level release, cancelled preview and read-only LAN queries.
- [ ] C02 At 70 check 70/15/15 on night entry. Raise to 80 and verify 80/80/80 and MANUAL through navigation, lock, PWR, timeout, wake, alarm and acknowledgement. Repeat transitions without overriding. Check schedule exit, next entry, disable/re-enable and restart within the window.
- [ ] C03 Repeat B06–08 with both limits. Expect 70/10/10 before adjustment. A request at 10 leaves the battery cap armed. Above 10 releases both. Check 5 stays 5. Confirm three distinct valid estimates at or above 22 clear the battery episode independently of night. Restart must retain preference and reapply grace.
- [ ] C04 Enter Lamp under each cap and both. Follow D01–D05 below for the revised controls, restart, restoration and LAN checks.
- [ ] C05 R7B-F04 remains open. Connect USB during a restricted episode. Record reset, external cable timing, existing inferred charging indication where available and successive estimates. Check uninterrupted recovery at three valid estimates >=22%, independent of the heuristic. Repeat with intentional override before recovery. Separate any reboot from recovery and keep USB/charge unknown on Power.

## 7D LABWAVY Lamp pass · core controls accepted 22 December 2026

Round 7E confirmed boot, 25% entry, single-tap progression and close, and double-tap color cycling. Extremely fast pairs sometimes register as one brightness tap. Accepted for Christmas pending recipient feedback. Keep the detailed cases below open where unreported. See [DEVNOTES §77](DEVNOTES_Phosphor.md) for the battery run and its limits.

Retain all prior checks. Use the same external timing and Power observations as 7C. Record observed release spacing, latency, missed inputs, exit destination, color, visible light and any unexpected preference changes. Keep thermal and battery safety limits in force.

- [ ] D01 Open with SET 5, 70 and 100. The opening contact leaves Lamp at 25%. Space single taps well apart and expect 50%, 100%, then Tools with the panel lit. Expect about 280 ms plus tick latency after release. Hold, drag out and back, swipe vertically and cancel a contact. No level or color action should result.
- [ ] D02 Double tap at each level, especially 100%. Expect only the next color. From a fresh boot check warm white, cool white, amber, red, green, blue, rainbow and wrap. Check retention through level changes and reopening. Try rapid pairs, triples and pairs either side of 280 ms between releases. Watch for a stray close or a tap reaching Tools.
- [ ] D03 At SET 70 enter during night, low battery and both. Close without adjustment and expect 15, 10 and 10 respectively. Repeat after legitimate manual overrides. Cross night entry and exit, a new low episode and three qualifying recovery samples while lit. Check the current limits after each exit.
- [ ] D04 At night start at 70/15/15. Reach Lamp 100%, reject malformed LAN input and verify SET remains 70. Set 80 via LAN. Check SET 80 and continued full light, then close for 80/80/80 with night override. Repeat without LAN for 70/15/15. Check persistence after restart and BOOT slider commit versus cancel.
- [ ] D05 With a single pending, try horizontal exit in both directions, LAN close, app replacement, page change, PWR dark, LAN display off, BOOT lock, timeout and shutdown. Verify dark stays dark, wake guards and lock ownership hold, and no queued action survives. Restart during Lamp. Confirm normal policy, saved SET and fresh entry at 25%. Check normal power protections without forcing deep discharge.
