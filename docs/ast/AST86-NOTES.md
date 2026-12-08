# AST86 — Original ordinary event overlays and outdoor spotlight control (Track A)

Parent AST85 PR #12, 470087a4cf22c81accd953697a595ba170c993e6 (stacked on #9). Issue #3. Exact original Japanese ROM identities original_w1..w4 in tests/ast/input-hashes.json; no supplemental ROM mapped by the map probe.

## Implementation

- Original $9C:C348–C359 event overlay dispatcher uses a table at $9C:C35A, 25 distinct constant edit handlers for the 64 ordinary screen indices. At campaign configuration extract bounded constant Map16 position/value pairs from the handler patterns ($9C:C45A–C75A), including shared tails and indexed stores. Validate dispatcher signature, handler bounds, recognized patterns, termination, aligned BG2 destinations, tile range and pair count; reject unknown patterns. No CPU/emulator invocation in native runtime; gameplay consumes the extracted data only. No derived tile lists committed.
- Native Overworld_LoadEventOverlay applies the pairs. Original ordinary screen construction now honors event bit $20 between screen-$33 adjustment and bomb-door restoration, matching original ordering. ALTTP/restored paths unchanged. Special screen paths remain guarded.
- Existing native Module10_00_OpenIris and Spotlight_ConfigureTableAndControl require no changes for tested outdoor spotlight cases. Verify the whole 18-step radius sequence, ending at radius 126 and canonical module 9. This is the inner control sequence, excluding enclosing Sprite_Main and LinkOam_Main, not 18 complete logical frames.

## Verification

The existing map probe was extended without expanding WRAM exclusions. Each stage compares independently advanced WRAM, SRAM, VRAM, CGRAM and OAM. For spotlight also compare DMA channel 6/7 configured registers (exclude untouched DAS0/1); synthetic scanline 200 satisfies the original vertical counter wait. Reference stops before outer return; direct event call before RTL.

| New stage | Original entry / stop | Cases |
|---|---|---:|
| Event overlay direct | $9C:C348 / C359 | 512 |
| Event-enabled screen build | $82:E219 / E224 | 1568 |
| Event-enabled screen upload | $80:8F8A / 9030 | 1568 |
| Outdoor spotlight opening | $82:9B29 / 9B2F | 1024 |
| Outdoor spotlight subsequent control | $82:9A4C / 9A4B or final 9B15 | 17408 |
| Total | | 22080 |

Event direct fixtures: 64 indices x two initial WRAM patterns x four episodes. Event-enabled build fixtures: 49 in-grid origins x eight entrance/bomb-door/pattern combinations x four episodes. Spotlight: 64 indices x four fixtures (player positions, facing, room $20, normal room and two big-rock doorway variants) x four episodes, 18 steps each; no reseeding between steps. CPU caller registers are initialized at each routine entry as in earlier routine probes.

Full mandatory command: `python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>` passed (exit 0). 32328 map/loading/spotlight stage comparisons, 1218462714 reference instructions; 13723 logical room-exit frames, 28 outdoor-property prefixes, 1296 direct exit comparisons (992 AST + 304 ALTTP), all ten retained compatibility traces. Exact corpus hashes checked by runner. All 10248 prior map rows match AST85 field-for-field, and four legacy CSVs byte-identical. First intermediate event-only gate also passed (13896 map/loading rows).

Sandbox checkout inherited from AST84/85 recovery with matching source tree. The final runner copied the edited tracked sources before the local candidate commit 7808fd7, so its logged local HEAD is the prior c83eee6; actual tested source/probe/runner blob hashes f4420da29cd7d969231858a215740e32cfe3bf9a, 155ff8b728a1558c6243bd2b211ba0d6325ad85c, 0d4746da0e9482d68d95f38b20f58b4d8df33d77 match the submitted GitHub blobs individually.

## Integration boundary

Natural chained opening still stops at $82:852B pending Track C's required SPC transfer/handshake. No forced flag, bypass, new production dispatcher, NMI, shared headers or player edits. Spotlight wrapper sprites/OAM, subsequent overworld walking, screen transitions, and physical pixel/audio parity remain unverified. Next: original overworld collision attribute lookups, wrapper and bounded outdoor movement; connect complete logical frames once SPC is verified. Track E runner restructuring overlaps the stage-count assertions; preserve both suites and rerun combined gate before merge. No ROMs, extracted assets or private results committed.
