# AST100 — Original weather-dependent NPC drawing and hidden positioning

Parent AST99 draft #55, 81a56b7b4f4620be55c57da4db68219df77d678b. **Focused-tested draft; do not merge before exact full integration gate.** The recovered local checkout still consists of AST83 with exact AST99 sprite units plus these changes; the full current AST99 checkout could not be retrieved (direct clone DNS failure, source archive unavailable). No claim of current full runner execution.

## Implementation

Original active type $36 wrapper $86:B576 calls relocated bank-$9F routine at $9C10/A1BE/A902/A3B6 in the four episodes. The original weather transition precedes rendering and pause detection; state 0 becomes 1 in rain mode 2, state 4 becomes 5 in weather mode 1 unless original wire module $0A. Outdoor states 0/1 and indoor states 4/5 use the original six-piece renderer. Hidden outdoor state 4 and indoor state 0 have original fixed positioning on active calls. Other drawing variants, active visible interaction/cutscenes and ending module $17 remain guarded.

Validate original JSL and draw table operands, extract packed body (128 bytes), extra (24), accessory (16) and hidden coordinate immediates. No ROM data embedded in source. Reuse existing native OAM prep, player-deferred allocation and correction, preserving original offscreen scratch calculation and the final reconstructed X at DP $04, which subsequent actors consume. All changes only apply to original mode, not ALTTP/restored. No room/episode/slot-specific dispatch conditions or comparison exclusions.

## Focused verification (executed)

New original_weather_npc_probe.c invokes actual original $86:91B3 active dispatcher with DB=$86, synthetic RTS to $86:8000; compare independently advanced native SpriteActive_Main. Four original ROMs and US asset input hashes verified. Compare WRAM except DP $00–0F and actual touched CPU stack; SRAM, VRAM, CGRAM, OAM. Compare DP $04 explicitly on every call. Use memcmp on identical included ranges with detailed mismatch reporting.

- 98,304 weather36 cases per ROM: 16 slots, six indoor/outdoor states, 1,024 variations of graphic index, facing, screen-relative coordinates, weather, Z, player proximity, same/different floor, transition or global pause. Cover near/far OAM allocation and weather-driven 0->1 / 4->5. 
- 8,192 hidden36 cases per ROM: 16 slots, two hidden states, 256 fixture variants (some equivalent), actual active positioning, stable weather conditions.
- 425,984 total comparisons, 124,071,936 reference CPU instructions. All four final probes exited 0. These are direct caller tests, not full transition frames or rendered pixels.
- Reran AST99's 186,880 direct/chain cases; all passed. Reran historical AST83 room-exit/properties/direct exit tests: all 13,723 + 28 + 1,296 rows exactly equal archived AST83 rows. All ten retained historical compatibility hashes match (120 ALTTP native frames, ten differential frames, eight restored cold/carry traces). These are the historical gates, not the seven current AST99 commands.
- Four implementation blobs and new probe hash-match final local tested files. New probe registered in common runner with two summary rows per episode. Modified full current runner unexecuted.

## Remaining

Need exact current checkout and all mandatory gates, then continue W1 screen crossing and W3 natural iris and W4 reentry. Visible NPC active interactions, alternate renderer, and special ending path unverified. Reconcile B/C/D/E before merge. No desktop/physical pixel/audio claim. No private ROMs, extracted data or results committed.

## AST101 follow-up — visible weather departure initialization (same draft)

Original active dispatch $86:91B3 -> $86:B576 -> relocated bank $9F wrapper. Outdoor state 1 handlers $9F:9C62/A210/A954/A408; indoor state 5 handlers $9F:A595/AB43/B287/AD3B. Actual instruction bodies are identical across four originals. The indoor state 5 dispatch is not the state 1 alternate path. Preserve player immobilization, signed velocity, route counter, timer, graphics reset and state advance. States 2/6 still fail closed at the unsupported alternate drawing/movement operation; dialogue unchanged. No new fixture-dependent production conditions.

Focused test: 32,768 cases per episode, 131,072 total, 60,796,928 reference CPU instructions, all four exit zero. Both automatic weather entry and already-entered state; 16 slots, varied OAM positions, graphics, flags, initial velocities, counters and timers. Same comparison scope as AST100 including explicit DP $04, actual touched stack only, independent evolution after initialization. Original and US asset ROM SHA-256 checked against AST83 manifest. Local test was compiled on recovered AST83 plus the relevant AST100 weather renderer/config/dispatch subset; NOT the exact full AST100 checkout. Current complete gate, historical regressions on this new change, combined-master gate and full logical frames NOT run. Added standalone probe and registered it in the common runner without removing any cases. Do not merge until full gate passes.
