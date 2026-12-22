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
