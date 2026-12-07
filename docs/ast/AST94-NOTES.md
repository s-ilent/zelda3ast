# AST94 — Original ordinary screen-transition mechanics

Parent AST93 draft #36, ff07085259b11eb1e2cfc1c6125778808c74bb77. Issue #3. Maintain shared native engine, mechanic-driven eligibility and original-data selection. No production room, week, screen or slot allowlists added.

## Implementation

- Admit the ordinary module 9 transition submodules 1–8; retain guards for unimplemented special/mosaic variants and actors.
- Decode transition camera tables from original $82:BD3B, BD4B, BE7B and signed area delta at $82:A66A. Preserve BG1 relative scroll offsets (except original screen $5B rule), original player-start threshold, DP scroll scratch, three-way camera-size calculation and shared sprite cleanup.
- Original destination terrain rebuild $82:E43F uses the blank tile at $82:E448 (validated against the existing original blank), event and bomb-door overlays without entrance restoration. Initial stripes and ease-off select the original map size. Shared overlay logic is reused instead of duplicated.
- Use configured original auxiliary and sprite tileset packs in the shared transition graphics loaders, preserving zero auxiliary skip and previous sprite-pack semantics. Original conversion routines $8E:8F9A and $8E:90B1 leave source pointers $7E:7800 and $7E:9000 at DP $03–05; reproduce these side effects because the off-screen portal draw consumes that scratch word.
- Original actor reload uses weather byte $04DB for fixed-color handling, original backdrop rules and original sprite-placement data. Original ease-off clears transition flag $1E8A and follower $F3CE only when type 10. Final entry does not write ALTTP music/ambient selections.
- ALTTP/restored paths preserved. No new engine, reference-state copying, comparison exclusions, NMI implementation changes or private assets.

## Direct routine verification

New original_overworld_scroll_transition_probe.c uses the four original Japanese ROMs (exact hashes checked by the common runner against tests/ast/input-hashes.json). No supplemental mapping in this probe. Synthetic caller setup supplies common initial state; native and CPU reference independently advance afterward. Reference returns to synthetic bank:8000 RTS, SP=1FF. Accumulate actual touched stack boundary within a chain. Compare WRAM outside existing AST83 direct-page/stack exclusions, SRAM, VRAM, CGRAM and OAM; compare the camera return low byte and graphics source pointer $03–05 explicitly.

| Stage | Reference entry | Total comparisons |
|---|---|---:|
| Rebuild, initial stripes, upload | $82:E43F, E488, $80:8F3B | 9408 |
| Auxiliary graphics, two uploads, finish | $82:A9CB, A9FF, $80:910F, 913E | 2048 |
| New map and graphics, stripe upload | $82:AA09, $80:8F3B | 784 |
| Actor reload | $82:AA30 | 3072 |
| Camera core | $82:BE8A | 57344 |
| Rebuild-to-scroll chains (including upload and ease) | $82:E43F, E488, AA67, AA1D, AA7A; $80:8F3B | 47468 |
| Independent start and ease | $82:AA67, AA7A | 29184 |
| Final entry | $82:C0D7 | 3920 |

Exact chain rows: rebuild 728; initial 728; initial upload 728; start 728; start upload 364; run 23296; run upload 11648; ease 6216; ease upload 3032. Total chain 47468. Overall 38307 comparisons per episode, 153228 total, 987451271 original CPU instructions.

Coverage: 49 in-grid map origins with four directions and four event combinations; actual graphics themes for all 64 ordinary indices and two prior pack states; original actor placement lists for 64 indices, four directions, three weather modes; all 224 directed adjacent in-grid cell pairs with two BG offsets and 32 camera steps; 182 destination-map scroll chains per episode including 32 full scroll-handler calls, NMI uploads when requested and complete ease-off. Chain explicitly supplies submodule-5 caller setup after initial rebuild/upload (intervening graphics and actor stages tested separately). No reseeding terrain or VRAM within that chain. Independent start/ease variants and final entry exercise follower and music states. These are routine/partial-chain comparisons, not continuous gameplay across every edge.

## Full-dispatch continuation

New original_overworld_screen_transition_frames_probe.c extends all seven Week 1 natural opening identities through a **synthetic** north boundary. After independent natural doorway walk-out, explicitly initialize both player and camera positions, velocity and current cell at the north edge of screen $1E. Previous VRAM is retained; this is not a controller-reached boundary or proof of a visually consistent preceding screen. Native OverworldHandleTransitions and original $82:A7F2 select screen $16; compare state. Then independently execute 18 consecutive logical frames (original main loop $80:808D–8088 and NMI $80:814A–8088 versus ZeldaRunFrameInternal, same CPU/APU stepping conventions as AST89). 7 edge comparisons + 126 frame comparisons, 3292016 original CPU instructions. All reach module 9/submodule 6 after completing the first five transition stages. In a longer exploratory identity-1 run, the nineteenth frame encounters unimplemented active sprite $0D in slot 13 and stops at its guard. No actor bypass or claim of complete full-frame traversal. The common runner also asserts equality of the earlier natural opening rows.

## Gate

All four final private commands passed (exit 0):
```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```
Common gate: 13723 room-exit frames, 1296 direct exits, 28 property prefixes, ten compatibility traces, 32328 map/spotlight comparisons, 201504 collision lookups, 64032 scroll stages, 84 load frames, 140 opening stages, 252 iris frames, 224 walk-out frames, 2002 movement frames, 38432 transition-selection/portal/rain comparisons, 34372 entrance lookups, 153228 new direct transition comparisons and 133 new boundary/frame comparisons. All 15 AST93 CSVs byte-identical. C1/C2 unchanged standalone commands pass. Six implementation/test blobs individually match locally tested files; reconstructed local HEAD 3292d31 is not remote history. No desktop build or physical video/audio timing parity claim.

## Remaining

Coordinate original active $0D and earlier actor variants with B. Complete transition frames through arrival, then naturally controller-reached screen crossings. Entrance activation and special/mosaic transitions remain separate unimplemented mechanics. Integrate the corrective A stack with B/C/D/E and rerun the combined private gate before merging. No private ROMs, extracted data or generated results committed.
