# AST89 — Natural original overworld loading (Track A + C2)

Integration branch combines AST88 (#18, 7f0cdb51f01777b7374ce61b92a0cfa5eea87ac0) and Track C2 (#15, 99df759c13a883bef8a9e69c6f2e711039888cd2), preserving both histories in merge e322f3211be6d1dbd70e41e38877fd38f45caf54. Master unchanged. Issue #3. Original, US, supplemental and restored input SHA-256 identities are checked against tests/ast/input-hashes.json.

## Implementation

- Original canonical module 08 submodule 0 now calls the verified AST83 exit/graphics/palette/actor/property routines and the C2 ZeldaAstFinishOverworldSpc API, in original order. Do not substitute ALTTP song bank data, force $0136, or bypass the transfer.
- Guard original module 08 submodules 0–2 in Module_MainRouting to the four original starting-room exits, expected indoors/outdoors state, ordinary in-grid screen and supported overlay-mode inputs, with no active special state. The existing shared loading submodules 1/2 handle original ambient and terrain construction and NMI uploads.
- No change to ALTTP/restored routing, NMI implementation, player/sprite logic or shared WRAM layout. No production spotlight or ordinary outdoor gameplay dispatch enabled.
- This branch includes exact upstream C1/C2 code, test and project-file blobs, not copies of their implementation under new identities. The A-specific changes are in overworld.c, misc.c, focused tests and documentation only.

## Natural continuation verification

Use the same 28 starting-room fixtures as AST83 (seven identities per episode). Explicit synthetic initial inventory/save state, original reference ROM with the same separately identified supplemental PSRAM mapping as AST83; no restored executable logic. Original APU initialized independently before the fixture by running original $80:894D–895E from IPL boot; step three APU cycles per reference CPU opcode during upload and the new main-loop continuation. Native SpcPlayer independently initialized with original startup stream at $99:8000. The preexisting fixture sets indoor bank flag $0136=1 during initialization; neither side forces it or skips required transfer on exit. No reference state copied to native after fixture initialization.

The two new probe modes share the earlier fixture and retain the original property probe unchanged in its default mode. Each new mode reproduces the preceding 13,723 logical room-exit rows exactly, then continues without WRAM/PPU reseeding.

| New stage | Original reference | Cases |
|---|---|---:|
| Loading submodule 0, including SPC | main $80:808D–8088 + NMI $80:814A–8088 | 28 |
| Loading submodule 1 | same | 28 |
| Loading submodule 2 | same | 28 |
| Direct SPC continuation | $82:852B–8548 | 28 |
| Direct ambient overlay caller | $82:AD7E–AF37 | 28 |
| Direct overlay VRAM upload | $80:8F8A–9030 | 28 |
| Direct terrain screen caller | $82:E219–E224 | 28 |
| Direct terrain VRAM upload | $80:8F8A–9030 | 28 |

84 consecutive logical loading frames (20,453,369 reference CPU instructions) and 140 additional routine-chain stage comparisons (7,525,385 reference CPU instructions). All pass WRAM/SRAM/VRAM/CGRAM/OAM comparisons with existing AST83 room-exit/property scratch and actual touched CPU stack exclusions; $74–75 separately reported as before. Verify transfer flag cleared on both sides and 45 bytes at SPC $36D0 agree with each other and the original ROM stream. No whole-driver/sample parity or physical timing claim; synthetic APU stepping and logical NMI timing are not console clocks. All final states reach canonical module 16, wire $0C, submodule 0.

## Full private gate

```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```

All four commands passed. Overworld: 13,723 prior logical exit frames, 28 property prefixes, 1,296 direct exits (992 original + 304 ALTTP), 32,328 map/spotlight stages, 201,504 passive collision lookups, 64,032 incremental scroll stages, 84 new logical loading frames and 140 new chain stages, ten retained compatibility traces (120 ALTTP native frames, 10 ALTTP differential frames, eight restored cold/carry runs). All seven AST88 CSVs byte-identical. C1: 2,579,968 packet/clock calls; C2: 2,048 original upload-entry audit cases and 48 full CPU/SPC transfers plus 48 zero-flag skips. Exact unchanged C1/C2 probe and runner blobs verified locally. The gate used the reconstructed AST88 checkout, with candidate tracked edits and new staged source files; logged local HEAD 3292d31 differs from GitHub history. Six A-specific source/probe/runner blob hashes and all seven C2 source blob hashes individually matched GitHub. The Windows project files are carried unchanged from C2, not desktop-built in this headless test.

## Next blocker

Exploratory continuation into the actual first spotlight wrapper frame, identity 1 of all four episodes, aborts at existing native fail-closed active sprite guard for slot 15 type $6C (mirror portal). This is a natural loaded actor state, unlike AST87's synthetic $B2 spawn. No native sprite behavior was skipped or altered. Kept the production spotlight dispatch disabled; coordinate with Track B via #2. Inner spotlight control remains independently verified in AST86. No claim of complete outdoor gameplay, controller-driven outdoor movement, rendered pixels, physical audio, or independent console reset. Track E runner restructuring and B/D/C3 changes remain separate; rerun combined private gate on eventual integration. No private ROMs, extracted assets or generated result files committed.
