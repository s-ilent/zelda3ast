# Ancient Stone Tablets native port

## Architecture (mandatory)
- Extend the existing pinned snesrev/zelda3 engine and its existing emulator/differential framework; one shared engine supporting ALTTP and AST. No parallel engine, no ALTTP-DX base, no emulator fallback advertised as native gameplay.
- Original Japanese broadcast code is the reference. Keep restoration compatibility separate; reconstructed images may supply explicitly documented missing broadcast data, never silently substitute their executable logic.
- Preserve raw original WRAM identities and translate shared semantic accesses through existing campaign helpers. Keep ALTTP default behavior unchanged. Extract relocated tables from supplied ROMs; no ROMs, extracted asset packs, broadcast audio, or game screenshots in the repository.
- Unsupported branches fail closed; do not remove guards merely to progress a test, widen comparison masks, copy reference state to native after fixture initialization, or present a routine prefix as full-frame parity.

## Workflow
- Branch from the current integration head; claim a bounded issue (or draft PR if Issues are disabled) and describe files/ownership. One PR per coherent unit; coordinate changes to shared headers, dispatcher, memory layout and NMI.
- Include ROM revision hashes, exact reference PC/return boundary, fixture conditions, compared regions, test command and counts, earliest divergence, limitations and ALTTP regressions. Distinguish independent reset, routine tests, logical frames and physical frame/audio/pixel parity.
- Use private supplied corpus locally or in the agent sandbox. Never post input ROMs or extracted data to GitHub, CI artifacts, logs or PRs. Do not require the maintainer's PC for routine checks.
- Mandatory merge gate: run `python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>` on the candidate, or a documented successor preserving all coverage. Base snesrev/ALTTP compatibility is non-negotiable: existing native and differential traces and direct ALTTP routine checks must pass, alongside restored-ROM and original AST regression checks. Report any failure or unexecuted gate; do not merge failing/unverified changes. Run in an agent environment with privately supplied ROMs; hosted GitHub CI is not planned and cannot replace this gate.
- See `docs/ast/AST83-NOTES.md` for the migration baseline and `tests/ast/README.md` for the focused gate. Historical notes are checkpoints, not current blanket claims.
