# AST90 — Natural original opening iris, Weeks 1 and 2 (Track A)

Parent AST89 draft #23, bf69c68fc48e02de0af7859fa087fb3ecd1a1b24, with A88+C2 history preserved. Issue #3. Original/US/supplemental/restored SHA-256 identities checked against tests/ast/input-hashes.json by the common runner.

## Implementation

- Reuse Module10_SpotlightOpen, Sprite_Main, LinkOam_Main and the normal game-loop/NMI dispatcher in the observed ordinary starting-room iris paths (room $61/screen $1E and room $4E/screen $18). Require outdoor state, submodules 0/1, no follower, and the observed slot-15 active mirror portal at (0,8). No ordinary module 9 gameplay routing enabled.
- Original mirror portal routine $85:AD37 uses dark-world byte $7E:F3CC, not the ALTTP savegame_is_darkworld address. Reuse the shared native portal code with original flag selection only for original AST. Allow only the observed off-screen active portal during module 16, not portal interaction or arbitrary active overworld sprites.
- Original OAM prep $86:D560 tests horizontal bounds before loading sprite Z into $04. On the X-out-of-bounds path $86:D5B7 subtracts the prior 16-bit scratch word from Y. Native normally uses sprite Z. The original main dispatcher ($80:8136 onward; stores $8140/$8145) loads the module's long address $82:9B1A at $03-05; upper word $829B is consumed by the off-screen portal draw, including the published $0FA8/9 coordinates. Preserve that actual scratch input for this narrow opening path, rather than mask $0FA8/9 or fabricate a sprite coordinate. All four original ROM dispatcher table entries and the two routine signatures agree.
- ALTTP and restored paths unchanged. No new engine, emulator fallback, NMI implementation, audio, header or WRAM layout changes. Localized changes to misc.c, sprite.c, sprite_main.c coordinated via issue #2; reconcile B's overlapping files on integration.

## Differential evidence

New original_overworld_iris_probe repeats the seven natural AST89 fixtures each for Weeks 1 and 2, with original APU initialized from IPL as before and the same documented supplemental PSRAM mapping. Independently execute 3 load frames followed by all 18 original spotlight wrapper frames (including Sprite_Main and LinkOam_Main) through original main-loop $80:808D–8088 plus NMI $80:814A–8088, versus ZeldaRunFrameInternal(0,1). No reseeding after the original initial fixture, no additional scratch exclusions.

126 consecutive iris frames per episode, 252 total, 2,535,379 reference CPU instructions across the iris segment. All pass existing AST89 WRAM/SRAM/VRAM/CGRAM/OAM comparisons. Every frame through iris16 ends canonical module 16/submodule 1; iris17 ends canonical module 9/submodule 10 with radius 126. The preceding 8,603 room-exit rows and 42 loading rows are checked for exact equality with the standard gate. This is logical frame parity including the active sprite wrapper, not rendered pixels or physical timing.

Full mandatory private commands (exit 0):
```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```
Overworld gate: 13,723 prior logical room-exit frames, 28 property prefixes, 1,296 direct exit comparisons (992 AST/304 ALTTP), ten compatibility traces, 32,328 map/spotlight stages, 201,504 passive collision lookups, 64,032 scroll stages, 84 loading frames, 140 direct opening stages, and 252 new full iris frames. All nine AST89 CSVs byte-identical. Clock 2,579,968 calls; SPC entry audit 2,048; full transfer 48 + 48 zero-flag skips. Reconstructed AST89 local checkout inherited from preceding run; recorded local HEAD 3292d31, with candidate sources/tests staged and present when runner copied them. Six changed implementation/test blobs individually hash-matched against GitHub. No desktop build or private assets committed.

## Remaining boundaries and exploratory work (not enabled)

- Week 3 identity 1: exploratory first actual iris wrapper aborts on original unsupported sprite initializer slot 13 type $11 (Hinox); Week 4 identity 1: first iris frame matches, second aborts on active slot 13 type $AC (apple). Production iris routing remains disabled for those episodes. The prior AST89 loading gates still pass in all four.
- Week 1 identity 1: an exploratory extra frame in module 9/submodule 10 ($82:A2AA wrapper, original walk-out handler $82:AAD2) initially differed only in WRAM $30 (native 0, reference 1). Original handler sets vertical velocity 1 after moving and adds 3 on the final step. In a separate uncommitted candidate setting the ordinary step velocity to 1 and enabling the corresponding portal scratch route, the first 15 scripted walk-out frames matched. The 16th advances to submodule 0 but differs at $30 (native 3/reference 4), camera/scroll and OAM (13 WRAM bytes outside exclusions, OAM differs). No module 9 dispatch or walk-out code in AST90; continue with the original camera and final velocity semantics, then controller-driven movement.
- No portal interaction, general outdoor actor behavior, actual free overworld control, physical audio/pixel parity or independent reset claimed. Retain Track E suites and reconcile B/C/D before integration. No private ROMs, extracted data or generated results committed.
