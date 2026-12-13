# Start Codex — Phosphor Christmas firmware

Work directly in my existing Phosphor repository on Windows, on branch `christmas-2026`.

First read root `AGENTS.md` and `CODEX.md` completely, then read `docs/DEVNOTES_Phosphor.md` and `docs/HANDOFF_PROMPT_A3.md` completely (the supplied handoff may retain its original spelling `HANDOFF_PROPMPT_A3.md`). These files are mandatory instructions and specifications, not optional background. Follow the rereading policy before every stage and after context compaction/resumption. Inspect actual branch, HEAD, status and relevant source. Preserve existing user changes.

A1 and A2 are already compiled, documented and pushed. Begin directly with **A3 — secure explicitly activated captive portal**, including the crash-dump security investigation. Continue autonomously through A4, A5, B1, B2 and B3 (MD-349), then C1/C2 if appropriate without delaying the shipping build. Follow the complete approved requirements and acceptance gates in the documents. Investigate hardware-backed credential encryption alongside networking. No plaintext credentials in any dump, including development firmware. No unnecessary decoders, framework changes, dependencies or resource consumption; preserve capacity for future applications.

Implement entire stages, review source and run lightweight checks before compiling. **Build only at completed stage boundaries** using `.\build.ps1 -SkipLibraryInstall`; targeted rebuilds are allowed to fix actual failures. Record measurements, update DEVNOTES and create isolated local milestone commits. Local commits are authorized. **Never push to any remote; I will do all pushes manually.** Do not rewrite history, change partitions or upgrade dependencies without permission.

The hardware is expected Tuesday December 15 or Wednesday December 16, 2026. Until I confirm arrival, perform source implementation, review and compilation only; no physical validation claims. No flashing, OTA deployment, eFuse programming or irreversible provisioning without my separate authorization. Prepare a consolidated physical test plan for the customized firmware.

Do not stop after an implementation plan or ask for approval on routine decisions. Execute the work, document genuine blockers, and continue independent safe work where possible. Keep DEVNOTES current so another session can resume without reconstructing the conversation. Report actual build results and local commits, distinguish pending hardware validation, and never claim unperformed tests or remote pushes.

Start now by reading the mandatory files and inspecting the checkout, then implement A3.
