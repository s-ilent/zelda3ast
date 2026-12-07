# AST75 — Original opening elder and first sprite-frame return
Parent AST74-original-landing-actors.zip. Pinned snesrev 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. 31 cumulative patches. No ROMs or extracted binary asset packs.

## Implementation
- Original actor $16 drawing table: 12 pairs of sprite pieces, identical across four ROMs despite relocated addresses. Reuse Sprite_DrawMultiplePlayerDeferred and SpriteDraw_Shadow. Original animation and pause/barrier path. Integrated original-only initializer fall-through and active dispatcher; unsupported states abort rather than fall back to ALTTP.
- Bounded original elder states 0,2,3,4,6,7,8,9,11,14,17,19: automatic dialogue, inventory/progress-dependent message selection, episode flags, paused rendering. Remaining dialogue states not implemented. The test matrix is not exhaustive over combinations of all inventory flags or player-contact states.
- Original actor $73 initializer at $85:FC01: episode 4 AI state, palette/direction and X adjustment; original indoor/outdoor branches. Active handler remains unsupported, as does $CE active behaviour.
- First opening sprite frame: native Sprite_Main completes in all 49 eligible chained fixtures, including all sixteen slots and sprite-frame tail. Reference stops at $86:83E0 before RTL. This is not the complete dungeon module or a full gameplay frame. Global original dispatcher guard unchanged.

## Evidence
- 6144 elder drawing comparisons (4 ROMs x 16 slots x 12 frames x 8 fixtures).
- 8192 elder active comparisons (4 x 16 x 8 states x 16 fixtures).
- 8192 elder dialogue comparisons (4 x 16 x 4 states x 32 fixtures).
- 2048 extra actor initializer comparisons (4 x 16 x 4 episode selectors x 2 flags x 4 fixtures).
- 49 chained sprite-frame return comparisons (7 Week 1, 14 each Weeks 2–4). Exact SRAM, VRAM, CGRAM, OAM and compared WRAM; same two separately counted $74/$75 player scratch differences and prior stack/scratch exclusions. No reference output copied into native state. 84 follower and 7 bee fixtures remain excluded, as in AST74.
- Final candidate ALTTP 120 native and 10 differential frame traces identical to AST74 traces (pristine control retained from AST66); eight restored-ROM cold/carry smoke traces identical to AST74. All 31 patches apply to fresh archive of pinned upstream, and three modified files byte-match candidate. Updated clean runner not executed end-to-end. Individual new probes compiled/run against incremental implementation; final changes after each earlier isolated probe do not change its exercised path.

## Next
Complete the dungeon handler after Sprite_Main: restore scroll state, player OAM, original live HUD, caller return, NMI. Then port remaining elder wake/advance states and $CE/$73 active handlers to continue subsequent frames. Need dynamic follower, bee/RNG, independent boot, input, pixel comparison, host integration and actual audio. Prior limitations (synthetic inventory/intro, zero armor, supplemental floor data authentication) remain. No full gameplay frame or player control claimed.

## Reproduce
python run_compare.py <corpus directory> <output directory>. New isolated probes original_elder_draw_probe.c, original_elder_active_probe.c, original_elder_dialogue_probe.c, original_extra_actor_probe.c take original ROM, ALTTP asset pack, week. original_sprite_frame_return_probe.c additionally takes supplemental ROM and links cart-read/write wrappers. Successful comparison records included. See provenance CSV for relocated drawing table addresses and hashes.
