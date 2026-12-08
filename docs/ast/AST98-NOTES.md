# AST98 — Original Week 4 natural outdoor control

Parent AST97 draft #52, 5752080a88f60d01f62c8ccf85c22ccbef62cac6. Issue #3. Mechanic-driven dispatch; no room, week, slot or fixture eligibility added.

## Implementation

- Original type $AC dispatcher $86:B521 calls the bank-$9E active dispatcher, whose original entry is $9E:F1CB for all four episodes. Reuse Sprite_AC_Apple for the real idle spawner branch (AI state zero, E nonzero). The original does no mutation in that state. Guard actual spawn (E zero) and moving apple behavior (nonzero AI), which require further original RNG, allocation, rendering and collision investigation. Do not skip the active handler or substitute a generic dummy actor.
- Admit ordinary exit big-door submodule 9 in shared Module09_Overworld. Original $82:AB8C uses the same door animation operation already verified by AST95 and advances to walk-out with countdown 36. Reuse native Module09_09_OpenBigDoorFromExiting, original ROM-backed animation tiles and existing walk-out implementation. No other transition variant enabled.
- ALTTP/restored behavior unchanged. No new comparison exclusions, no private data or new engine.

## Verification

New original_overworld_apple_idle_probe: four authenticated originals, 16 slots x 255 nonzero E values with AI zero, alternating submodule/paused variants. Explicit common fixture, independent original $86:91B3 (DB=$86, synthetic RTS to $86:8000) and native SpriteActive_Main. Compare WRAM outside previous AST83 DP/touched-stack exclusions, SRAM, VRAM, CGRAM and OAM. 16,320 comparisons, 571,200 original instructions. Not a spawned apple or bonk interaction test.

New original_overworld_week4_probe uses existing seven natural W4 identities and their original fixture startup/supplement mapping. Actual original main/NMI ($80:808D–8088, $80:814A–8088) versus native ZeldaRunFrameInternal, independently advancing from the initial fixture. No position or camera reseeding, no state copied from reference to native. Prior room-exit rows and 21 load rows exactly equal earlier gates.

| Stage | Per identity | Total |
|---|---:|---:|
| Opening iris | 18 | 126 |
| Big-door exit | 18 | 126 |
| Doorway walk-out | 36 | 252 |
| Ordinary outdoor input | 82 | 574 |
| Total | 154 | 1078 |

6,162,655 original CPU instructions in the new frames. Each identity regains module 9/submodule 0 and uses one idle lead-in followed by queued 20-frame down/right/up/left legs. Check actual D-pad directions, movement on both axes and uninterrupted position/camera coordinates; all full-state comparisons pass. 448 position-changing frames; zero stripe requests on this local path. Do not claim camera-driven stripe uploads for this route. No physical pixel/audio timing claim.

All seven private commands passed:
```sh
python3 tests/ast/run_overworld_compare.py PRIVATE_CORPUS PRIVATE_RESULTS
python3 tests/ast/run_broadcast_clock_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_boundary_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_transfer_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_startup_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_command_compare.py PRIVATE_CORPUS
python3 tests/ast/run_spc_music_banks_compare.py PRIVATE_CORPUS
```
All 25 AST97 CSVs byte-identical. Three new CSVs (16,320 apple idle comparisons, 1,078 Week 4 frames, 574 positions). All previous common gate counts and ten compatibility traces preserved. Six changed implementation/test blobs individually hash-match local final candidate. Reconstructed local HEAD 3292d31 differs from remote history. An initial gate launch was intentionally canceled before completing because the new runner asserted a stripe request for W4; observed focused trace had none. Final runner explicitly verifies zero requests for that particular test route, not a production condition. Final full run exit 0.

## Next boundaries

Week 3 $11 original custom initializer at $86:88A1 -> W3 $9F:D0C3; active $86:9E47 -> $9F:D175, not inherited ALTTP Hinox behavior. Week 1 north crossing next unsupported $36 original initializer. Active Buzzblob AI, Cukeman, apple spawning and pickup, unrestricted movement, complete screen traversal and W4 building reentry remain unverified. Coordinate shared files with Track B and combined B/C/D/E integration. No private ROMs, extracted assets or generated results committed. Desktop and combined multi-track gates remain outstanding.
