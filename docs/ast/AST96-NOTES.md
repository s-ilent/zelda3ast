# AST96 — Complete natural dungeon reentry and resumed indoor movement

Parent AST95 draft #47, 72a7e92a90f6c76eb67efff8d6a60637f605ce11. Issue #3. No new fixture-based production eligibility.

## Reference correction

The exploratory AST95 $82:829F–82B6 mismatch was a caller-context defect in the exploratory probe, not a native room construction defect. The synthetic reference call had DB=$82; the original main-loop caller uses DB=$00. The original chest-state mask load (including $81:B179, AND $9B05,X) therefore read unrelated bytes in the exploratory reference. Correcting the bank made the four isolated room-load stages match in all 14 W1/W2 fixtures. The accepted new gate instead runs the actual main-loop and asserts DB=0 on entry at $82:8259. The old accepted AST95 prefix ends before the affected read; its results remain unchanged.

## Implementation and dependency provenance

- Share existing original room graphics, tileset/lighting, player/follower and actor loaders between modules 5 and 6. Route original module 6 through ZeldaAstDungeonEntryPrefix and the shared body; call ZeldaAstLoadDungeonSpcIfNeeded at the original audio boundary. Replace the prior ad hoc audio-path guard with the actual original transfer rules.
- Bring in the exact four audio source blobs from Track C #37 (98deef84c1a02d2be5d478f0e0bd394a9e5930cf): src/audio.c, audio.h, spc_player.c, spc_player.h. These contain the already verified C34 startup, C35 SFX command and C37 bank-transfer code. Include their six exact test/runner blobs as well. This is a selected dependency snapshot, not a merge of the entire C branch; no duplicated implementation. Reconcile the remaining C changes and ancestry on combined integration.
- New roundtrip probe uses original native SPC initialization, independently started original reference IPL, actual controller and normal logical main/NMI dispatcher paths. No room-renderer changes or new eligibility allowlists. Existing unsupported operation guards and earlier indoor fixture restrictions remain debt until integration with B33 and successors.
- ALTTP and restoration paths retained. No reference state copying after initial fixture, emulator fallback, new comparison exclusions or private assets.

## Natural round trip

New original_overworld_roundtrip_probe extends the seven natural opening identities in each of Weeks 1/2, through the earlier controller-driven return and closing iris, without repositioning or reseeding after initial fixture. Existing supplemental PSRAM mapping and bounded reference APU stepping remain explicit. Original main $80:808D–8088 and NMI $80:814A–8088 vs ZeldaRunFrameInternal. Check existing WRAM outside scratch, SRAM, VRAM, CGRAM and OAM on every frame. Verify original $82:8259 caller bank, both CPU transfer flags, and both SPC payload blocks ($D000 length $2CBF and $2B00 length $050C) against original ROM and each other. No whole-SPC-state or PCM claim for these logical frames.

| Stage | Per episode | Total |
|---|---:|---:|
| Actual dungeon reload frame | 7 | 14 |
| Indoor opening iris | 126 | 252 |
| Ordinary indoor D-pad frames | 224 | 448 |
| Total | 357 | 714 |

17,947,496 original CPU instructions across the new frames. Every fixture reaches module 7/submodule 0 and executes 16 queued up inputs followed by 16 down inputs, with actual movement in both directions and consecutive coordinate continuity checked. Earlier return and iris traces identical to AST95 (the old direct dungeon-entry prefix is retained independently, not inserted into the roundtrip). This verifies return to the starting building and regained indoor control, not unrestricted dungeon exploration.

## Private gate

All seven commands passed on the candidate:

```sh
python3 tests/ast/run_overworld_compare.py PRIVATE_CORPUS PRIVATE_RESULTS
python3 tests/ast/run_broadcast_clock_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_boundary_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_transfer_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_startup_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_command_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_music_banks_compare.py PRIVATE_CORPUS
```

Common gate: 13,723 exit frames, 1,296 direct exits, 28 properties, ten compatibility traces, 32,328 map/spotlight comparisons, 201,504 collision lookups, 64,032 scroll comparisons, 84 load frames, 140 opening-chain stages, 252 outdoor opening iris frames, 224 walk-out frames, 2,002 movement frames, 38,432 transition-selection/portal/rain comparisons, 34,372 entrance lookups, 153,228 direct transition comparisons, 133 synthetic edge/frame comparisons, 95,840 entrance/door comparisons, 392 reentry rows, 714 roundtrip frames. All 19 previous AST95 CSVs byte-identical. Two new CSVs for roundtrip frames and positions. C34: 12 original driver startup comparisons. C35: 391,168 explicit timer-loop command comparisons. C37: 144 bank transfers (48 each dungeon/outdoor/auxiliary), 2,044 no-transfer cases; auxiliary wrapper is not a new gameplay hook. All four selected audio files, six selected test files and four A-specific implementation/test blobs match the exact locally tested Git blob hashes. Reconstructed private checkout HEAD 3292d31 is not the remote history. No private ROMs/data/results committed.

## Remaining

Week 3/4 natural gameplay extensions still require the relevant actor handlers; ordinary complete screen traversal remains blocked by active actor processing. No latest B/C/D/E combined gate, independent game reset, desktop build or physical pixel/audio timing claim. Earlier A-specific indoor gates are inherited; reconcile B33 mechanic-driven replacement on integration. Do not merge the earlier fixture-gated stack independently.
