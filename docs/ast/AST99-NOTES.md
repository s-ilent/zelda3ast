# AST99 — Original custom event actor and weather-dependent NPC preparation

Parent AST98 draft #53, 2050b15f18ca1a403950b6f66c182c0220934e63. Issue #3. This is a **focused-tested draft, not a merge candidate**: the complete AST98 private build checkout was lost between turns. Direct cloning was unavailable (DNS failure), but the private source archives and ROMs remained available. Recovered AST83 and applied the exact AST98 revisions of the four changed sprite source/config/header files; ast_sprite_prep.inc was unchanged since AST83. The five edited source blobs and new direct probe match the locally tested files. Other translation units are from AST83, not an exact AST98 checkout. Do not infer full AST98 gate success from the focused and historical tests below.

## Implementation

Original type $11 prep wrapper $86:88A1 and active wrapper $86:9E47 call custom bank-$9F routines. Type $36 prep wrapper $86:8AF3 likewise redirects to original code.

| ROM | $11 prep | $11 active | $36 prep |
|---|---|---|---|
| 1 | $9F:C3D1 | $9F:C483 | $9F:9BD5 |
| 2 | $9F:C97F | $9F:CA31 | $9F:A183 |
| 3 | $9F:D0C3 | $9F:D175 | $9F:A8C7 |
| 4 | $9F:CB77 | $9F:CC29 | $9F:A37B |

Resolve actual JSL operands, validate address bounds/signatures and copy the four home indices, four masks, 32 location indices and 32 indoor flags from the original data. Extract both graphic values and initial active delay from original operands/data. No ROM data committed. Type $11 uses the original three-bit event selector ($F2E5 >> 5), wire episode selector $02B2, original wire main-module values for initialization, home/completion/event flags $F2D6/$F2DE/$F2DB and original bounding coordinates $1E76–1E7D. Active state zero publishes actor coordinates $1E6C–1E6F, waits for the event or validates the selected location and transitions to state one with original animation values. A set event bit with zero selector is explicitly unsupported; nonzero active states remain fail-closed. Type $36 initialization increments ignore-projectile, sets AI based on original weather byte $04DB, adjusts outdoor Y by -8, and chooses original direction 1/3. No active $36 handler enabled.

Use the existing native SpriteModule_Initialize, SpritePrep_LoadProperties and SpriteActive_Main. No fixture-specific room/slot/episode eligibility, no emulator fallback. ALTTP and restoration paths unchanged. Coordinate sprite changes with B and scheduler semantics with C.

## Focused verification (executed)

Original CPU prep entry $86:8667, active dispatcher $86:91B3; DB=$86, synthetic RTS to $86:8000 with SP restored to $1FF. Actual original instructions, not hand-translated expected results. Compare WRAM except existing DP $00–0F call scratch and actual touched stack, SRAM, VRAM, CGRAM, OAM; check DP $00 explicitly when event-active selector is consumed. Four original ROM hashes and US asset-source hash verified against input-hashes.json. No supplemental mapping in direct probe.

| Stage | Per ROM | Total |
|---|---:|---:|
| $36 prep | 4096 | 16384 |
| $11 prep | 32768 | 131072 |
| $11 dormant active | 7168 | 28672 |
| $11 prep/dormant/trigger chains | 2688 | 10752 |
| Total | 46720 | 186880 |

21,574,848 reference CPU instructions. Every ROM, every slot, all four wire episode values, selectors 0–7 in prep and 1–7 in triggered active cases, varying low selector bits, location/indoors/module/home/completion states, weather and coordinate carry/borrow. 448 chains per ROM, six calls each (prep, four idle calls and one explicit caller event flag update and trigger). No actor state reseeded. New direct probe original_custom_actor_probe.c registered in common runner, but **modified full runner has not been executed**.

Historical AST83 runner coverage reproduced on recovered checkout with the exact new sprite units: 13,723 logical room-exit rows, 1,296 direct exit rows and 28 outdoor property rows exactly equal archived AST83 results. Ten retained ALTTP/restored trace hashes match, including 120 native and ten differential ALTTP frames. This is explicitly the historical subset, not the 28 AST98 CSV regression outputs or seven current commands.

Additional exploratory historical Week 3 continuation after original $82:852B property boundary: all seven identities have slot 13 type $11 state 8, AI 0, wire episode 4, F2E5=08, F2DB=06, F2DE=0D. Reference and native explicitly set current-object index as Sprite_Main would, then run original initialization and 18 dormant actor calls independently, with no actor reseeding. All 133 routine comparisons match using the existing historical property comparison exclusions. No full main loop, time advancement, SPC or spotlight wrapper in this continuation. This confirms the observed actor's actual initial/dormant path but does **not** establish Week 3 iris or outdoor control. This exploratory observation is not part of the mandatory runner.

## Integration and next

Restore the exact AST99 source checkout and execute all seven AST98 private gates plus the registered probe. Continue natural W3 through the existing iris, then W1 synthetic edge past $36 prep (active $36 still unsupported). Week 4 reentry not attempted in this unit. Do not merge until complete current gate and reconciliation with other tracks. No private assets or result files uploaded.
