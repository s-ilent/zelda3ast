# AST88 — Original incremental overworld scrolling and transition stripes (Track A)

Parent AST87 PR #16, 1da86361633f2f481b5cb0bcd8b12dd030015945. Issue #3. Exact original Japanese and US input identities are original_w1..w4 and us in tests/ast/input-hashes.json. The scroll probe does not map supplemental ROM data.

## Implementation

- Reuse native OverworldHandleMapScroll and OverworldTransitionScrollAndLoadMap, including cardinal/diagonal direction consumption, ring-buffer offsets, row/column builders and NMI_UpdateOWScroll.
- Ordinary scrolling selects the original small-screen table already extracted in AST85. Original long-indirect stripe loads read $7E:2000 plus unsigned 16-bit Y, including adjacent WRAM and bank crossing. Preserve these reads for original AST rather than substituting zero outside the terrain buffer as in native ALTTP. Reject unaligned reads or tile indices outside the original 4096-entry Map16 definition window. ALTTP/restored table selection, zero substitution and tile limit unchanged.
- No player, sprite, dispatcher, NMI implementation, shared header or WRAM layout changes. Original special-screen scrolling is not enabled.

## Verification

New original_overworld_scroll_probe registered in the mandatory private runner. Independently advance native and original reference after fixture initialization, comparing WRAM, SRAM, VRAM, CGRAM, OAM at each stage using existing AST83 direct-page/stack exclusions. Reference stops before outer RTS. Drain reference DMA before subsequent CPU instructions.

| Stage | Reference entry / stop | Total cases |
|---|---|---:|
| Ordinary scrolling | $82:E6CA / E6F8 | 18432 |
| Ordinary scroll upload | $80:8F3B / 8F89 | 6400 |
| Transition stripe | $82:E665 / E68E | 9216 |
| Transition upload | $80:8F3B / 8F89 | 9216 |
| Chained original terrain | $82:E9A1 / EA8E | 1568 |
| Chained scrolling | $82:E6CA / E6F8 | 12544 |
| Chained scroll upload | $80:8F3B / 8F89 | 6656 |
| Total | | 64032 |

Synthetic stripe cases: all 64 ordinary screen identities, eight legal ordinary direction masks or four cardinal transition masks, nine source offsets including boundary/no-upload cases, varied destination/row indices. Initialize adjacent WRAM with legal nonzero Map16 values to expose the original wrap behavior. Upload only when the independently compared caller requests NMI 3. Actual terrain chains: 49 in-grid four-quadrant origins x eight direction masks x four episodes. Independently build original terrain then issue eight successive scroll requests, respecting pending diagonal components; set identical explicit caller direction and NMI flags only, never reseed maps or VRAM. All 64,032 stage comparisons passed, 281,095,912 reference instructions. Not a controller-driven movement, actual screen transition, or full frame test.

Full mandatory command: `python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>` passed, exit 0. 13,723 logical room-exit frames, 28 property prefixes, 1,296 direct exits (992 AST + 304 ALTTP), ten retained compatibility traces, 32,328 map/spotlight stage comparisons, 201,504 collision lookups, 64,032 scrolling stage comparisons. All six prior AST87 CSVs byte-identical. Exact input hashes checked. Reconstructed checkout inherited from AST87; runner started before local commit 3292d31 (initial local HEAD 2a0cd9e), with candidate tracked changes already present. Three candidate code/test blobs individually match the GitHub uploads.

## Integration boundary

Track C's independently verified original SPC transfer API is now available in stacked PR #15. Next combine the A stack and C2 in an isolated candidate, extend the 28 natural exit fixtures from $82:852B through the genuine transfer and downstream loader, and compare earliest divergence. No SPC bypass or forced flag introduced here. The original spotlight wrapper sprite divergence from AST87 remains unresolved; coordinate with B, do not assume the synthetic bee spawn occurs in natural gameplay. Camera-driven stripe requests, actual screen boundary changes, player movement and full outdoor logical frames remain unverified. Preserve Track E's runner suites when reconciling the common runner. Rerun combined private gate before integration. No ROMs, extracted assets, private paths or generated outputs committed.
