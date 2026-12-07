# AST91 — Natural original doorway walk-out, Weeks 1 and 2 (Track A)

Parent AST90 draft #26, b033f03f5406ddd3b4eb78fbf1dc464a15e70477, including A88+C2 history. Issue #3. Original, US, supplemental and restored SHA-256 identities checked by the common runner.

## Implementation

- Original $82:AAD2 scripted downward walk increments Y and writes velocity $30=1 before decrementing the transition counter. On its last step it adds 3 to Y and adds 3 to the velocity (4 total), then invokes camera/stripe logic. Preserve these original semantics in the existing Module09_0A_WalkFromExiting_FacingDown; retain ALTTP/restored behavior.
- Guard Module09_Overworld routing to the two original Week 1/2 room/screen pairs, submodule 10, countdown 1..16, outdoor/no-follower state and the observed slot-15 active off-screen portal. Publish the actual module dispatch pointer $82:A2AA in DP $03–05. Extend the existing bounded portal active/draw path to the walk-out, including the last call after submodule becomes zero. Ordinary submodule 0 dispatch is not enabled on the subsequent frame.
- Original camera code $82:BA43/$82:BC03 accumulates displacement in DP $04. Original sprite-proximity routine $89:C92D constructs its long pointer $7F:DF80+block at $05–07, overlapping the high byte of $04. When a cell is occupied it also constructs $7F:EF80+(block>>3) at $02–04. Publish these scratch inputs in the corresponding shared original-mode helpers. The off-screen portal reads the combined word, as established in AST90. Do not mask the resulting $0FA9 or substitute fixture-specific coordinates. No new player or NMI implementation, headers, WRAM layout, emulator fallback, or restored reference executable.

## Differential evidence

New original_overworld_walkout_probe extends the seven natural AST90 fixtures per episode through the 16 consecutive doorway frames. The initial fixture, separate supplemental PSRAM mapping and original APU startup are unchanged. Reference original main-loop $80:808D–8088 + NMI $80:814A–8088 vs ZeldaRunFrameInternal(0,1), no reseeding after initial fixture. Compare WRAM/SRAM/VRAM/CGRAM/OAM using existing AST89 exclusions only.

224 logical walk-out frames (112 per episode, 815367 reference CPU instructions). All pass. The final frame of each of the 14 fixtures ends canonical module 9, submodule 0 with countdown zero. All preceding room-exit, load and iris rows are checked for exact equality with earlier probes. This establishes arrival at the ordinary player-control module, not permission to execute unverified subsequent module 9 frames.

Full mandatory private commands passed (exit 0):
```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
python3 tests/ast/run_broadcast_clock_compare.py <private-corpus>
python3 tests/ast/run_spc_boundary_compare.py <private-corpus>
python3 tests/ast/run_spc_transfer_compare.py <private-corpus>
```
Common runner: 13,723 logical room-exit frames, 1,296 direct exits (992 AST/304 ALTTP), 28 property prefixes, ten compatibility traces, 32,328 map/spotlight stages, 201,504 passive collision lookups, 64,032 scrolling stages, 84 natural load frames, 140 direct load-chain stages, 252 complete iris frames and 224 new walk-out frames. All ten AST90 CSV files byte-identical. Clock 2,579,968 calls; SPC boundary 2,048; full transfer 48 + 48 zero-flag skips. Reconstructed local checkout (HEAD 3292d31) had tested edits present before the runner copied sources. All seven modified/new implementation and test blobs individually matched the GitHub uploads. No private data or results committed; no desktop build.

## Exploratory ordinary movement (not committed/enabled)

In a separate temporary candidate, allow ordinary module 9 and publish the rightmost X probe from Player_TileDetectNearby in DP $04 (original $87:CF2E). Week 1 identity 1: the first idle frame, followed by 13 D-pad-down input frames, matches existing full logical-frame comparisons, with player X $0CF0 and Y advancing from $074E to $0760. The next frame hits terrain, velocity zero and position unchanged; only $0FA9 differs (native $79 vs reference $7C), with SRAM/VRAM/CGRAM/OAM equal. This is an exploratory single-fixture result, not an accepted regression gate or general movement support. Continue original collision scratch tracing and test directional input schedules across all identities before enabling normal control. No exploration edits included in AST91.

Week 3/4 natural iris remains blocked by original $11 initializer and $AC active actor respectively; B coordination in #2. Reconcile overlapping B/C/E changes before integration, preserve every suite, rerun combined gate. No physical audio/pixel or independent reset parity claimed.
