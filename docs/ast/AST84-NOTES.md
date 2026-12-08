# AST84 — Original overworld map construction (Track A)

Base: master `b19abac168941ad3ae753c13bdd3f3277ebb6f95`; issue #3. Original Japanese episodes, exact SHA-256 identities in `tests/ast/input-hashes.json` (original_w1 through original_w4). The extended runner verifies all input hashes. No supplemental image is mapped by the new map probe.

## Implementation

- Original compressed quadrant pointer directories at $82:EDA4 and $82:EF84: 64 high and 64 low streams per episode, validated for bank bounds, termination, 256-byte decompressed length and legal back-references.
- The four packed Map32 definition bases are read from original long-load operands at $82:EB02, EB42, EB82 and EBC2. Validate table lengths and all stream Map32 indices before enabling the original campaign data. Reuse the existing snesrev decompressor and Map32 expansion rather than duplicating their execution.
- Original Map16-to-Map8 words are loaded from bank $8F:8000, selected by the existing shared accessor only for original AST. ALTTP and restored-ROM data selection is unchanged.
- All 64 single quadrants and 49 in-grid four-quadrant origins are supported. Out-of-grid four-quadrant origins and nonordinary quadrant indices fail closed.
- The existing tilemap generation and NMI upload routines require no changes for the tested input paths.

## Differential boundaries

| Stage | Original entry | Stop before outer RTS | Cases |
|---|---|---|---:|
| Single quadrant | $82:E9EC | $82:EA8E | 512 |
| Four quadrants | $82:E9A1 | $82:EA8E | 392 |
| Map16-to-Map8 | $82:F18E | $82:F1DD | 392 |
| Tilemap VRAM upload | $80:8F8A | $80:9030 | 392 |

The 904 map fixtures are initialized independently with zero and patterned WRAM. The 392 four-quadrant fixtures continue to the two later stages using their own outputs, with explicit independent caller input for the VRAM page ($CC; 0 or $1000), distinct camera/stripe offsets and DMA draining after each reference opcode. Compare WRAM, SRAM, VRAM, CGRAM and OAM at every boundary. Only the existing direct-page scratch ranges $00-$0F and $BD-$CD and active stack are excluded; no additional mask was introduced. All 1,688 stage comparisons passed.

## Full private gate

Run `python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>`. Final candidate passed:

- 13,723 chained exit logical frames; 28 outdoor-property cases (seven per episode).
- 1,296 direct exit comparisons (992 AST and 304 ALTTP).
- 1,688 new stage comparisons (422 per episode).
- Ten prior trace gates: ALTTP 120 native frames, ALTTP 10 differential frames, eight restored cold/carry runs.

Direct Git clone was unavailable in the execution sandbox. Reconstructed the pinned upstream source using the private AST83 patch stack, restored upstream unchanged files and reconciled line endings; aggregate checks over path/blob SHA lists for all 202 files under src, snes, assets, third_party and other match the GitHub master tree. The three original gate probe sources and supporting inputs were individually hash-matched. The candidate source and test blobs were individually matched to the GitHub blobs after transfer. Local verification commit identity differs from GitHub because the reconstruction is based on the upstream history. The historical ALTTP trace controls are retained hashes, not newly rebuilt pristine traces.

## Remaining boundary

This is an isolated routine chain, not a complete overworld-loading module, natural outdoor frame, pixel comparison, or playable exploration. The chained opening exit fixtures still stop at $82:852B. Track C owns the SPC bank transition there ($0136 is set in the natural exit fixtures); no bypass is introduced. Next: original overlay and screen-build callers, integrating the verified map chain after the SPC transition, then original outdoor dispatch, movement and transitions. Map8 collision attribute and special overlay semantics are not yet verified.

Shared-file changes: none outside Track A's overworld implementation and focused runner/probe/docs. No change to NMI source, dispatcher, headers, WRAM identities, audio, or player code. No private data or generated results committed.
