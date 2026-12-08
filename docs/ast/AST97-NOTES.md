# AST97 — Original flute quest and inactive Buzzblob mechanics

Parent AST96 draft #49, 73f9dd75086830e6232a44dea18e435927e208c1. Issue #3. Coordinate shared sprite files with B; no fixture-based production eligibility.

## Implementation

- Original active dispatcher $86:91B3 selects $86:B830 for type $1D. Reuse native Sprite_1D_FluteQuest with relocated flute state $7E:F344, preserving original screen $18 equality-to-3 and elsewhere bit-2 rules. Original off-screen coordinate behavior consumes the prior DP $04 word, as previously verified for $6C. Extend the audited behavior to $1D and $0D without slot, coordinate, screen or episode eligibility.
- Original type $0D dispatcher entry $86:C9CD draws/updates priority and graphics before inactive check. Reuse native BuzzBlob_Draw; original tile indices are extracted at configuration from the validated $86:CAC8 absolute indexed operand ($86:CA5F, 18 bytes). Guard invalid graphics and actual unported Cukeman interaction and active AI; no bypass of these operations. No ROM-derived table bytes committed.
- ALTTP/restored behavior unchanged. No change to original RNG, player, NMI, dispatcher or WRAM layout.

## Verification

New original_overworld_actor_probe uses exact original Japanese ROMs (input-hashes.json), no supplemental mapping. Run original $86:91B3 with DB=$86 and synthetic RTS at $86:8000, versus SpriteActive_Main; independently advance from explicit common fixture. Compare WRAM/SRAM/VRAM/CGRAM/OAM using existing AST83 direct-page and touched-stack exclusions. Every episode, 16 slots, 256 variants each for $1D and $0D. Flute inventory states 0–3 with opposite ALTTP inventory values, both screen branches, paused and active, onscreen and both horizontal offscreen directions plus vertical out-of-range. Buzzblob valid graphics 0–5, varied flash timer, subtype, same coordinate variants and two inactive mechanisms (transition or global pause), head dir zero. No active Buzzblob AI or Cukeman evidence. 16,384 comparisons per mechanic, 32,768 total; 3,741,184 original instructions.

New extended movement probe keeps the entire previous natural W2 opening and free0–123 identical, then completes free124–161 (266 extra matching logical frames across seven identities, 1,966,272 original instructions). 14 additional stripe requests with subsequent full-state comparisons. Both W1 and W2 now have 162 verified ordinary frames per identity. Existing controller schedule and separate supplemental PSRAM mapping unchanged.

Extended transition probe retains prior W1 natural opening and explicit synthetic north-edge fixture; 5 additional frames per identity, trans18–22 (35 total, 205,604 original instructions). All 23 transition frames pass for each identity, ending module 9/submodule 6. Exploratory trans23 aborts on unsupported type $36 initializer, slot 12. Not a complete crossing or controller-reached edge. Original $36 init dispatcher $86:8AF3 calls relocated $9F:9BD5/A183/A8C7/A37B per episode, unlike inherited ALTTP behavior; coordinate with B.

## Gate

All seven AST96 private commands pass on AST97:
- run_overworld_compare.py PRIVATE_CORPUS PRIVATE_RESULTS: all previous 21 CSVs byte-identical; 32,768 new actor rows, 266 extra movement frames/position rows, 35 extra transition frames.
- run_broadcast_clock_compare.py, run_spc_boundary_compare.py, run_spc_transfer_compare.py, run_spc_startup_compare.py, run_spc_command_compare.py, run_spc_music_banks_compare.py: all exit 0, unchanged.
- Nine source/test blobs individually match the tested candidate; reconstructed local HEAD 3292d31 differs from remote history. No comparison exclusions expanded, no desktop or physical pixel/audio timing claim.

Week 3/4 natural actor dependencies and full screen crossing remain outstanding in this commit. Reconcile B/C/D/E on integration; no earlier fixture-gated stack should land independently. No private inputs, extracted assets or results committed.
