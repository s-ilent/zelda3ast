# AST92 — Natural original ordinary outdoor movement, Weeks 1 and 2 (Track A)

Parent AST91 draft #29, aa4759cc080f92e4443436feb8887dc18e502501, including the original A/C2 merge history. Issue #3. Master untouched.

## Implementation

- Extend the verified original module 9 dispatch to submodule 0 for ordinary D-pad-only ground movement in the two existing starting room/screen pairs. Require the observed off-screen mirror portal, outdoor/no-follower state, no transition countdown, auxiliary state, running, spell, cape, item-use, damage or immobilization, and no action-button input. Retain the existing scripted submodule 10 path. Existing unsupported sprite guards remain in force. This is a bounded dispatch entry predicate, not certification of every possible trajectory or entrance/screen-boundary behavior within those screens.
- The original movement collision probes leave their second coordinate in direct-page $04 (W1/2 stores $87:CDF3, CE4F, CEAB, CEEC, CF2E; W3/4 relocated by -5). Publish these original scratch inputs in the shared movement/nearby tile-detection helpers only for original outdoor AST. This fixes the stationary collision-boundary divergence from AST91.
- Original stripe builders $82:E830 and $82:E8FA initialize a word counter at $03, clearing $04; the preceding pointer store clears $05. Preserve the combined scratch word in the existing native X/Y stripe builders. The off-screen mirror portal reads that word. No output-state masking or fixture-specific coordinates, and no modification to ALTTP/restored behavior.
- No new emulator fallback, engine, NMI, player WRAM layout, sprite behavior, or ROM-derived assets committed.

## Verification

New original_overworld_movement_probe reuses the AST91 natural fixtures and original APU startup, with the documented separate supplemental PSRAM mapping and exact input hashes. Native and reference advance independently after the established initial fixture. Original main $80:808D–8088 and NMI $80:814A–8088 vs ZeldaRunFrameInternal(input,1). The controller word is bit-reversed to the original auto-read convention; queued input becomes the next main-loop input.

Seven identities per episode. One zero-input lead-in, 20 queued frames each down/right/up/left, then diagonal legs (up-right, down-right, down-left, up-left). Week 1 runs the whole schedule through 162 ordinary frames; Week 2 stops after 124, before the unsupported actor's next active call. Both preceding opening chains reproduce earlier rows exactly. Compare WRAM/SRAM/VRAM/CGRAM/OAM with unchanged AST89 exclusions. Positions and camera offsets recorded separately, with actual applied direction, queued input and original NMI-3 stripe request. The runner checks all four cardinal inputs, movement on both axes, stripe requests and continuity for each identity.

| Episode | New ordinary frames | Frames with position changes | Directional frames without position changes | Stripe requests |
|---|---:|---:|---:|---:|
| 1 | 1134 | 1064 | 56 | 42 |
| 2 | 868 | 665 | 189 | 35 |
| Total | 2002 | 1729 | 245 | 77 |

All 2,002 new logical gameplay comparisons pass, 13,033,573 original CPU instructions. Week 1 identity 1 X range 3312–3367, Y 1861–1888; Week 2 X 616–646, Y 1706–1747. These are local movement paths, not whole-map exploration. Directional frames without position changes are descriptive counts, not a classification of every cause of immobility. Reference NMI requests are logged before upload; subsequent compared VRAM/OAM/WRAM state matches.

Full private commands all exit 0:
```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```
Overworld: 13723 room-exit frames, 1296 direct exits (992 original/304 ALTTP), 28 property prefixes, ten compatibility traces, 32328 map/spotlight stages, 201504 passive collision lookups, 64032 scroll stages, 84 natural load frames, 140 direct opening stages, 252 iris frames, 224 doorway walk-out frames, 2002 new ordinary movement frames. All eleven prior AST91 CSVs byte-identical. An intermediate candidate had two redundant identical scratch assignments; removed them and corrected source-address comments before rerunning the final complete gate. All thirteen outputs were byte-identical between intermediate and final gates. C1/C2: 2579968 clock calls, 2048 SPC entry audits, 48 complete transfers + 48 zero-flag skips. Six code/probe/runner blobs individually match the final tested local files. Reconstructed local HEAD 3292d31 does not equal GitHub history; the runner copied the candidate tracked files, including edits, and the new probe was registered. Exact source/test blob identities are in the GitHub commit. No desktop build or physical pixel/audio timing claim.

## Remaining boundaries

The exploratory Week 2 identity-1 longer diagonal schedule aborts on the next frame after free123 with slot 13 type $1D (ALTTP table names it FluteQuest; original behavior not yet verified). Existing unsupported sprite guard remains. W3/4 natural iris still blocked at $11 initialization/$AC active actor respectively. Coordinate with Track B for these actor paths. New entrances, special terrain interactions, menus/items/combat, transitions across actual overworld screen boundaries and general unrestricted exploration are not verified. In particular the bounded module-entry predicate does not by itself establish correct in-frame handling of every possible transition trigger; the inherited entrance and transition selection tables must be audited before broader dispatch. Keep this as a draft integration candidate. Preserve Track E's suites; reconcile B/C/D/E before merging and rerun the combined private gate. No private ROMs or results uploaded.
