# AST87 — Original passive overworld tile attributes (Track A)

Parent AST86 PR #13, 245f601062742b41260e436700d8d890244da7c0. Issue #3. Original and US identities are the exact original_w1..w4 and us SHA-256 entries in tests/ast/input-hashes.json. No supplemental ROM is mapped by the collision probe.

## Implementation

- Original fine-grained tile lookup $80:887A–88D3 reads Map16 definitions from $8F:8000 and Map8 attributes from $8E:AFD7. Original coarse Map16 lookup $85:DF2A–DF51 reads the attribute window at $9B:E926. Validate original instruction signatures and long-load addresses at configuration; use campaign-specific data in the existing passive lookup functions. Fine attributes differ from US ALTTP in four entries.
- Coarse copy covers the 12-bit index window (4096 bytes), not a claim that all those indices are authored tiles. Reject indices outside the copied window. Existing ALTTP/restored asset selection is unchanged.
- No modification to player, sprite, NMI, dispatcher, shared headers or WRAM layout. Active tile interactions (lift, smash, hammer, secrets) are not part of this unit; direct ALTTP table references in those routines remain to be audited against original behavior.

## New private differential gate

`python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>` compiles the new original_overworld_collision_probe alongside the existing four probes. Exact original and US input hashes checked by runner. Reference stops before outer RTL, with M/X restored to 8-bit and untouched stack. Original reference entries above; US fine $80:882E–8887, coarse $85:FAA2–FAC9.

Two synthetic layouts (small and large map masks), nonzero bases, coordinates wrapping both axes, zero/patterned WRAM. Each index is explicitly assigned to the addressed map cell independently on both sides. Fine lookup exercises all four subtiles of every index; coarse exercises every index once per layout. Original covers full 12-bit index window, US covers 3752 Map16 definitions and 3824 coarse attributes. Not a walking or rendered-pixel test.

Each call compares returned byte and all 128 KiB WRAM except $06–07 (original lookup temporary). SRAM, VRAM, CGRAM and OAM compared at end of each layout. No reference-state copying or broadened existing exclusions.

| Case | Four originals | US ALTTP |
|---|---:|---:|
| Fine lookup | 131072 | 30016 |
| Coarse lookup | 32768 | 7648 |
| Total | 163840 | 37664 |

201504 calls passed, 6820556 reference instructions. Full mandatory runner exit 0: 32328 previous stage comparisons, 13723 logical exit frames, 28 outdoor-property prefixes, 1296 direct exits (992 AST + 304 ALTTP), ten retained compatibility traces. All five prior CSV outputs byte-identical to AST86. New CSV records per-stage/layout counts and instruction counts. The full runner started at reconstructed local HEAD 7808fd7 with the candidate edits present; subsequent local commit 2a0cd9e records the tested files. Three changed source/test blobs individually match GitHub.

## Remaining blockers

Attempted an additional exploratory synthetic empty-actor spotlight wrapper starting $82:9B1A, stopping at tail-called player-OAM RTL $8D:AAC0. First call diverged by 55 WRAM bytes outside prior map-probe scratch exclusions, with SRAM/VRAM/CGRAM/OAM equal. Isolated the earlier sprite call by stopping $82:9B1E: 53 WRAM differences, including an original $B2 actor spawn whose slot state changes at $9D:E8B0. This is a synthetic fixture, not proof that the natural opening takes that branch. Wrapper parity not claimed; no changes to sprite code and no masks widened. Coordinate with B to audit the actor/inventory hook and use valid natural opening state. Natural exit still stops before required SPC at $82:852B; no bypass. Track E runner restructuring overlaps registration of the new probe; preserve all suites and rerun combined private gate before integration.

No private ROMs, extracted data or generated results committed.
