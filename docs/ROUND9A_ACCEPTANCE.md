# Agenda physical acceptance for Round 9A

All checks pending. Record board, firmware revision, mode, language, theme and observations after separate deployment approval. Use disposable synthetic appointments. Retain [MD-349 and earlier checks](ROUND8_ACCEPTANCE.md), including [alarm and lock retests](ROUND13_ACCEPTANCE.md).

- [ ] Check English and Turkish in all four themes on glass. Inspect date, time, counter, selected title, accents, edge clearance and disabled controls at normal and dim brightness. Compare both clock formats, noon and midnight.
- [ ] Try no records, past only, one appointment, ties and 16 appointments. Check the first and last boundaries, repeated taps, vertical swipes, the next row and gaps. Each deliberate action advances once at most. Check horizontal exit and return to the first upcoming record.
- [ ] Check short, just-fitting and 38-character titles. Verify stationary short text, two-second pauses, readable motion without spill, full final characters and restart on selection. Watch through a minute boundary, display wake and alarm interruption.
- [ ] With synthetic data verify offline reboot retention, date rollover, unverified clock, local time gaps and folds, recovery consent and trusted-LAN session exit. Ensure private text stays out of diagnostics and snapshots.
- [ ] During background playback compare static and moving screens. Record touch latency, audible glitches, heap minima, largest internal and DMA blocks, PSRAM, task stack margins and recovery across repeated entry and exit. Leave unobserved conditions pending.

- [ ] R9A-F02/F03 after the combined build. While scrolling, edit the same title, delete, insert before it and reorder via trusted LAN. End editing, test expiry and verify the replacement starts at the left. Check unchanged redraws continue scrolling at 25 px/s with 80 ms moving frames and two-second holds. Judge readability and audio under load.
- [ ] R9A-F04. Check both edges on Agenda, rapid preview taps, sideways exit, Settings return on eligible pages, BOOT, lock, wake and alarm interruption. Confirm a single action per contact and no volume change. Host dispatch checks at 9a2eac5 passed.
