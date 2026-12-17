# Wavy02 Lab Round 2 | 17 December 2026

## T1 decision before implementation

Initial christmas-2026 HEAD a3f71b8 had staged section 36. External commit 8474fea captured just those notes during inspection. All 66 Christmas and Round 1 manifest entries verified. Round 1 source a044769 remains the comparison image. No device evidence this round.

Touch349 at 0x51 uses the PCF85063. SensorLib 0.3.1 initImpl toggles register 3 bit 7 and restores it. Avoid this probe. Direct I2C already supports checked contiguous calendar transfers. Christmas setDateTime writes local fields including normal weekday but leaves RAM alone. Round 1 writes local fields and a biased offset 128..232. Neither establishes provenance. Never infer UTC from either, including a plausible offset. After upgrade require manual correction or successful network time.

UTC v2 uses a distinct RAM code 0x5A, a one-time rlcd NVS format witness and a weekday counter advanced by three modulo seven relative to Sunday zero. The counter advances at UTC midnight. Both old writers replace this redundancy on complete calendar writes. No hardware weekday alarms are used. Check mode, OS, BCD, range and weekday on every import. Invalidate RAM and verify before calendar writes, verify the entire calendar before publishing the marker last, then read back again. Refuse missing evidence. These checks cannot detect every plausible bit error, interrupted legacy write, stale clock, lost tick or malicious rewrite. No per-sync flash journal.

Loop owns system time and I2C. Queue validated SNTP input before system mutation. Bootstrap once from verified UTC, never compile time. Correct immediately in either direction. Keep elapsed timers monotonic. A skipped alarm minute is missed, a repeated minute uses the existing fired-day guard. No historical replay. Timezone selection only changes civil conversion.

## Rollback

Before any downgrade invalidate the v2 witness by clearing the rlcd rtcV2 key using approved maintenance access, or use the on-device forget-retention action. Verify invalidation and stop if it fails. Use the Round 1 recovery procedure and matching archive. Keep alarms disabled, synchronize and check local time before relying on old firmware. Christmas can display UTC as local and can leave stale metadata. After any unplanned rollback or interrupted older write treat the clock as unknown, force a fresh correction and compare with UTC before use. Do not mix settings from incompatible storage modes.
