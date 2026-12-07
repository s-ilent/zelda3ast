# AST93 — Original transition selection and mechanic-driven outdoor dispatch

Parent AST92 draft #31, 946d5335cfc3d97f84c2d934c628eb7ab5e0d4c5. Issue #3. Implements the outdoor correction required by maintainer directive #32. Earlier outdoor fixture-gated drafts must not land independently of this correction.

## Implementation

- Remove original outdoor room, screen, episode, coordinate, portal slot and fixture countdown allowlists from module 8/9/15/16 routing. Route by actual module and indoor/outdoor state. Module 9 guards unimplemented submodules and player action/state variants at their respective operation boundaries. Module 8 validates submodule range. The actual screen-zero special actor setup remains unimplemented and fails closed. A zero doorway countdown is invalid.
- Generalize the off-screen mirror portal mechanic to every slot. Original DP scratch behavior is retained; visible rendering and actual warp activation remain explicitly unsupported. Do not bypass unsupported sprite handlers, follower behavior or player actions.
- Original ordinary edge selection uses the area head at $82:A41A, masks $82:A45A, stripe offsets $82:A462, area deltas $82:A662, and existing original coordinate bases at $82:A6F2/A772. Preserve original recoil behavior, area/palette update and screen-specific music selection ($82:A8AC–A8EF). Validate area indices. Special world variants remain unsupported where their actual loaders require unported behavior.
- Original special switch routine address is obtained from the long-call operand at $82:A85D (W1 $8F:F611, W2 F549, W3 F551, W4 F4F9); extract its four tile/screen/direction/destination records relative to that address. Reuse the native matching mechanism.
- Original entrance lookup uses 32 tile pairs ($9B:B458/B498), 87 destination position/area records ($9B:B586/B4D8), with original lookup precedence. Guard actual entrance activation and unported small/big door modifications; matching alone does not authorize dungeon entry.
- Original rain tail $82:A302–A35A uses weather mode byte $04DB==2 and event bit $F2F0 & 0x20 clear. Reuse the shared animation with the original condition.
- Existing ALTTP and restored paths retained; no expanded comparison exclusions, no emulator fallback, no new engine. Remaining indoor fixture restrictions are separate debt, not claimed removed.

## Differential verification

New original_overworld_transition_probe.c runs the original CPU routines against native mechanics in every original episode. ROM inputs validated by the common runner against tests/ast/input-hashes.json; original routines only, no supplemental ROM mapped by this new probe. Ordinary area-edge fixtures begin from a shared initialized state (including native original-data GFX/screen-size initialization); from that boundary both executions are independent. Fixture coordinates/indices are test inputs, not production eligibility conditions.

| Stage | Reference boundary | Cases per week | Total |
|---|---|---:|---:|
| Ordinary edge selection | $82:A7F2 to synthetic RTS | 896 | 3584 |
| Special switch | relocated $8F entry to synthetic RTL | 520 | 2080 |
| Mirror portal | $85:AD37 to synthetic RTS | 2048 | 8192 |
| Rain tail | $82:A302 to synthetic RTL | 6144 | 24576 |
| Entrance tile matching | $9B:B772 to B7AA/B789 | 1024 | 4096 |
| Entrance area/position lookup | $9B:B7AA to B7C5/B7A7 | 7569 | 30276 |

Edge cases cover 224 directed in-grid neighboring cell pairs, four variants each (including recoil). Special cases use four original records, all ordinary indices plus the record's target and two tile variants. Portal tests cover all 16 slots, varied coordinates, both horizontal and vertical off-screen directions, hidden/busy/dark/special-world and state branches; no visible draw or activation test. Rain covers all 256 frame counters, three modes, two event flags, four animation phases. Reference routine calls return to bank:8000 with SP 1FF; compare WRAM/SRAM/VRAM/CGRAM/OAM for first four stages under unchanged AST83 DP/stack exclusions. Entrance probes compare only boolean/index results of the inlined original searches, not whole-memory parity. 38,432 full-state comparisons, 4,825,300 reference instructions; 34,372 entrance lookup comparisons, 13,942,560 reference instructions.

Full private gate and C1/C2 regressions exit 0:
```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```
13,723 room-exit frames, 1,296 direct exits, 28 property prefixes, ten compatibility traces, 32,328 map/spotlight comparisons, 201,504 collision lookups, 64,032 scroll stages, 84 load frames, 140 opening-chain stages, 252 iris frames, 224 walk-out frames, 2,002 natural movement frames, 38,432 new full-state comparisons and 34,372 new lookup comparisons. All 13 AST92 CSVs byte-identical. Clock and SPC stand-alone gates pass. Candidate tracked edits and new probe present in reconstructed sandbox checkout (base HEAD 3292d31); all six uploaded code/test blobs individually match the tested files. No desktop build or physical pixel/audio parity claim.

## Next boundaries

Natural screen-boundary transition submodules are not yet implemented end-to-end; destination selection and stripe builders do not by themselves establish traversal. Original entrance activation, visible portal rendering and warp, screen-zero special actor setup, unsupported player states/actions and dark/special world variants remain guarded at their operation boundaries. The outstanding W2 $1D, W3 $11 and W4 $AC actor paths remain actual unsupported sprite handlers, not episode eligibility rules. Generalize the remaining indoor and player/sprite mechanisms with Track B. Integrate this correction with earlier A drafts, reconcile B/C/D/E and rerun the combined private gate before merge. No private ROMs, extracted data or generated verification output committed.
