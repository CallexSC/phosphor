# Phosphor Service Terminal · companion development history

## FT-01B · gift installation, recovery and revised visuals · 22 December 2026

**PST 0.1.0-dev.2 design checkpoint** on christmas-2026 from clean 550f89bf43f9ddc6a83fed9a3210388b897ab5d0. Owner approved Proposal A with upper-right buttons and USB-C on the right. [Corrected reference](pst/case-a.svg), [120×36 proof book](pst/previews.html) and [rebuild script](pst/proofs.py). The terminal study trades exact perspective for connected cell lines. Prefer a simple offline Christmas update without account setup or a service.

The [installation contract](pst/installation.md) and [updated safety review](pst/safety.md) supersede earlier two-mode wording. Partial keeps settings. Full defaults to keep. Clean is a separate, explicitly confirmed development-only reset. All three require verified backups. The owner's approximately 60 retained-settings flashes support the default. Check storage before and after boot. Preserve original A during an incident and require fresh snapshot B. A damaged installed app alone need not block same-unit recovery. No bypass for uncertain identity, security, access or provenance.

[Review evidence and findings](pst/review.md) covers H01–05, M01–09 and L01–05. Updated both schema drafts, [architecture](pst/design.md) and [acceptance plan](pst/acceptance.md). Passed 19 schema examples, a synthetic recovery decision table, five sector examples and 23 Windows console buffer round trips. The 34-package dependency dry run used a cached esptool wheel. No installs, signed firmware package, production backend, build, flash or physical tests. Firmware and its release history remain untouched. Outstanding work includes actual package qualification, visible terminal and hardware acceptance, protected maintenance and redistribution review. Stop for owner approval before FT-02.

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
