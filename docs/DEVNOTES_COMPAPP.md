# Phosphor Service Terminal · companion development history

## FT-01 · investigation and design · 22 December 2026

**Proposed PST 0.1.0-dev.1** for Windows x64. Reserve **PST 1.0.0** for the independently accepted Christmas distribution. No release, installed companion, device operation or permission to write. Owner review of [17 visual proofs and replay](pst/previews.html), policy and architecture is the next gate. The supplied FT-01 brief replaces historical handoffs. Owner correction places companion history here in existing docs. There was no .docs directory.

Started clean on christmas-2026 at 91eb1ea4c73790d886133e72554271f44dd773ea, origin [CallexSC](https://github.com/CallexSC/phosphor), upstream [melihkoray](https://github.com/melihkoray/phosphor). Treat Golden Master RC1 as owner-designated frozen firmware. [Firmware record §§76–77](DEVNOTES_Phosphor.md) documents lab evidence and outstanding qualification, without granting distribution rights. Preserve all firmware inputs and candidate artifacts. This round adds only this record and companion design files under docs/pst.

PST should let a recipient maintain a known Wavy offline without a developer workstation. Prefer a blocked operation with an explanation and retained backup to an uncertain write. Support future independent packages through a reviewed manifest and trust process. No raw binary escape hatch.

- [Investigation, lab workflow, security matrix and recovery](pst/safety.md)
- [Architecture, packaging, interaction and manual](pst/design.md)
- [Firmware schema](pst/firmware.schema.json) and [backup schema](pst/backup.schema.json) are JSON Schema 2020-12 drafts. Semantic checks in the safety report are mandatory.
- [Roadmap, test matrix and owner decisions](pst/acceptance.md)

### Decisions and evidence

Use an isolated Python worker behind a typed service boundary. Textual renders immutable events. Ship an offline one-directory ZIP candidate. Require signed plans, same-session double-read backups and explicit erase footprints even for manual operations. Limit the initial write candidate to qualified development devices. Protected profile maintenance needs separate enrollment evidence and physical qualification. Secure transitions and restricted devices remain blocked.

Case A dimension drawings and photographs informed a left-side cell drawing with a narrow edge and a stepped housing behind it. The default instrument is cyan with amber actions. Reviewers can compare the same menu in six palettes, then inspect the blocked warning, output, navigation and mascot states. Browser controls only navigate proofs and replay frames. The proof book contains simulated data.

Host evidence includes source review, local archive comparisons, layout and padding inspection, JSON structure and static cell checks. No target compilation, packaging, Textual session, security probe, USB enumeration, backup, restore, erase, OTA, provisioning or hardware test. No push or publication. Firmware resource delta zero by scope. Record future round/date, base, independent PST version, decisions, changed paths, simulated versus physical evidence, unresolved gates and release hashes here.
