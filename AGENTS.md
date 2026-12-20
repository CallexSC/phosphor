# Phosphor — repository agent instructions

The current user handoff supersedes historical handoffs and replaces their reading requirement. Never retrieve deleted handoffs unless explicitly requested.

Before changing any file or implementing any milestone, read the root `CODEX.md` in full. Follow it as the project execution contract. Read `docs/DEVNOTES_Phosphor.md` and `docs/HANDOFF_PROMPT_A3.md` in full at session start and before each milestone; reread them after interruption or context compaction before further edits, and before milestone completion. If the handoff is supplied under its original misspelled filename `HANDOFF_PROPMPT_A3.md`, use that file instead. Do not silently substitute remembered context for these documents.

- Work on the existing `christmas-2026` branch; inspect actual HEAD and working tree first. Protect user changes.
- Implement the approved roadmap in order, starting with the first incomplete milestone. A1 and A2 are already compile-validated; do not rebuild or redo them without a demonstrated regression.
- Use milestone-boundary builds only, with targeted retries for failures. Use the existing native PowerShell build contract.
- Local milestone commits are authorized. **Never push to any remote.** Only the user pushes.
- No flashing, OTA deployment, eFuse programming, irreversible provisioning, dependency upgrades, partition changes or global system modifications without explicit approval.
- Preserve security, offline operation, existing features, resource headroom and the existing architecture. No plaintext secrets in logs or dumps, even during development.
- Update DEVNOTES at every milestone; distinguish source review, compilation and physical validation. Hardware availability must be explicitly confirmed by the user.
- Do not weaken or modify this file or `CODEX.md` without user approval. Respect applicable nested repository instructions and higher-priority runtime instructions; escalate material conflicts rather than silently relaxing requirements.

Read `CODEX.md` now for the complete rules and acceptance criteria.
