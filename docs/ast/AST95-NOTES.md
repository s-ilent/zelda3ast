# AST95 — Original entrance activation, ordinary door edits and natural reentry

Parent AST94 draft #41, 42ac51323c87074b8aaae147156f001653ede599. Issue #3. No fixture-based production eligibility added.

## Implementation

- Original entrance activation $9B:B693–B84D consumes 87 destination IDs at $9B:B634, refusal messages at B68B, and small-door tile operands B704/B70B. Use the original progress byte $F3C7, follower $F3CE and dropped flag $F3D5. Preserve original follower 0/5/9/14 allowances, 7/8 record-index rule, and original episode-four follower-1 exception (area 10 and $F37C rule). Pose refusal and message latch, recoil prevention, destination selection and module 15/saved module 6 transition use original behavior. Message rendering remains subject to existing supported-handler boundaries.
- Ordinary small doors use the original tile operands and shared persistent terrain writes and stripe upload. Ordinary big-door submodule 12 uses the original 56-word animation table $82:AB1C and validates tile/position/list bounds.
- Outdoor closing iris uses original entrance-specific direction selection (0x30 rather than ALTTP 0x43), omits ALTTP-only ripple write and publishes original dispatch scratch pointer $82:99E7. Route the actual closing-iris module, not individual outdoor fixtures.
- Share the original pre-dungeon initialization prologue with world loading; expose ZeldaAstDungeonEntryPrefix for the independently verified $82:8259–829F prefix. Full ordinary dungeon module 6 dispatch is not enabled.
- ALTTP/restored behavior preserved. No new engine, emulator fallback, comparison mask expansion or private assets.

## Routine verification

New original_overworld_entrance_probe.c uses the exact original Japanese ROMs validated by tests/ast/input-hashes.json. No supplemental mapping. Original entrance routine $9B:B693 returns to synthetic RTL, map construction $82:E9A1 and big-door animation $82:ABAE return to synthetic RTS. NMI stripe consumer $80:8D91–8DB5 compared with native HandleStripes14 plus upload flag reset. Native and reference independently advance from explicit fixture state. Compare WRAM outside existing AST83 direct-page/touched-stack exclusions, SRAM, VRAM, CGRAM and OAM.

| Stage | Per episode | Total |
|---|---:|---:|
| Full activation (87 records x 256 variants) | 22272 | 89088 |
| Real terrain construction | 300 | 1200 |
| Real terrain entrance check | 300 | 1200 |
| Door activation | 96 | 384 |
| Door upload | 32 | 128 |
| Animation | 816 | 3264 |
| Animation upload | 144 | 576 |
| Total | 23960 | 95840 |

221,346,265 original CPU instructions. Activation fixtures use a valid synthetic entrance tile and varied follower identities, dropped state, pose, recoil/message-latch and progress variants. Actual terrain cases independently build original maps for 75 in-grid/mask-valid records, four facing directions each; actual activation counts 60/70/74/75 across episodes (279 activation cases, not unique entrances). Door fixtures cover three actual tile patterns, both halves, 16 variants, full animation and actual stripe uploads. No production eligibility based on these fixtures.

## Natural integration

New original_overworld_reentry_probe.c extends all seven natural opening identities each in Weeks 1/2. No coordinate, camera or gameplay RAM reseeding after the original opening fixture. Queue ordinary up input through the normal native and original dispatcher/NMI paths. Week 1 reaches original entrance 31 after 16 frames; Week 2 reaches entrance 7 after two frames. Then execute all 18 closing-iris logical frames per identity, reaching canonical module 6/submodule 0. Independently execute the shared dungeon-entry initialization prefix at $82:8259–829F. Existing separate supplemental PSRAM mapping and APU stepping convention unchanged.

112+14 return-walk frames, 252 closing-iris frames and 14 direct prefix comparisons = 392 new rows, 3,677,422 reference CPU instructions. 378 of those rows are complete logical gameplay frames ($80:808D–8088 + NMI $80:814A–8088); the 14 prefixes are not complete frames. Assert preceding rows exactly match earlier natural probes.

Exploratory Week 1 identity 1 continues to $82:82B6 after room drawing: 1,505 compared WRAM bytes and VRAM differ (first reported tile buffer mismatches around $1100). Stop at $82:829F in accepted coverage. No claim of completed regular dungeon loading, room drawing or resumed indoor gameplay. Track B's newer inter-room work and Track C's indoor SPC transfer API remain separate until combined integration.

## Gate

All four final private commands exited 0:

```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```

Common gate totals: 13723 room-exit frames, 1296 direct exits, 28 property prefixes, ten compatibility traces, 32328 map/spotlight comparisons, 201504 collision lookups, 64032 scroll stages, 84 load frames, 140 opening stages, 252 opening iris frames, 224 walk-out frames, 2002 movement frames, 38432 transition-selection/portal/rain comparisons, 34372 entrance lookups, 153228 direct transition comparisons, 133 synthetic edge/frame comparisons, 95840 new entrance/door comparisons, 392 new reentry rows. All 17 AST94 CSVs byte-identical. Seven implementation/test blobs individually match the final tested local files. Reconstructed private checkout HEAD 3292d31 is not the remote history. No desktop build or physical pixel/audio timing claim.

## Remaining integration

Coordinate regular dungeon drawing/loading with B/C, continue unsupported actor paths ($0D/$1D/$11/$AC), and verify complete controller-driven crossings. The latest B/C/D/E branches were not combined in this gate. Integrate the corrective A stack and rerun the combined mandatory private gate before merging. No private ROMs, extracted assets or generated results committed.
