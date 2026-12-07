# AST74 — Original dungeon and sprite-frame preparation
Parent AST73-original-landing-wipe.zip. Pinned snesrev 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. 30 cumulative patches, no ROMs or extracted binary assets.

## Implementation
- Split the existing shared Module07_Dungeon into a preparation prefix and its existing sprite/player/HUD continuation. Reuse push-block processing, lantern orientation, temporary scrolling and push-block drawing. Original test boundary $82:88C9, just before Sprite_Main. No change to the ordinary ALTTP routing.
- Split Sprite_Main into its shared pre-dispatch prefix and slot loop/continuation. Original dark-world flag at $F3CC, follower identity at $F3CE. Original follower execution and the conditional bee spawn at $89:A215 remain guarded; do not use ALTTP's relocated inventory fields. The original bee branch can be observed in the Week 1 fixture 5; it is not implemented. Both new prefix APIs are probe boundaries, not whole-frame dispatch.
- Original blanket drawing uses tiles $86/$88 rather than ALTTP's $0A/$0C; existing Ancilla20_Blanket renderer preserved.
- Original actor $16 initializer at $86:8667 -> $86:B5D5 -> $85:E397 selects a state according to starting room and avatar, adjusts X, clears sprite C and increments projectile-ignore. All four original ROMs share these entry addresses. Prefix helper stops at $85:E3A0, before the BRL into active behaviour. It is intentionally not enabled in the initializer allowlist; the active path must also be ported first.

## Evidence
- 140 chained original dungeon-start comparisons, through $82:88C9, all four episodes. Exact SRAM, VRAM, CGRAM, OAM and WRAM outside existing scratch/stack exclusions and the two explicitly counted $74/$75 bytes. Reference stack still holds temporary scroll values; not a complete frame.
- 49 chained sprite-frame preparation comparisons through $86:83B4, before the first sprite-slot loop. Only no-follower and no-bee fixtures: 7 Week 1 and 14 each Weeks 2–4. Of 140 dungeon fixtures, 84 have a nonzero original follower field and 7 more enter the Week 1 bee branch. These 91 are not passed by this probe. Exact compared memory under the same exclusions. No reference output copied into native state.
- 2048 isolated $16 initializer-prefix comparisons: 4 weeks x 16 slots x 4 room selectors x 2 avatar flags x 4 memory/coordinate/episode marker patterns. Exact WRAM outside first 16 bytes and actually used stack. Does not execute or claim equivalence of the active fall-through.
- Final candidate ALTTP 120 native and 10 differential frames exactly match retained controls; eight restoration cold/carry smoke scenarios match AST73 byte-for-byte. All 30 cumulative patches applied cleanly to a fresh archive of the pinned source and modified source files matched the candidate. Full clean runner updated but not executed end-to-end; earlier exhaustive room matrices not rerun.

## Next
Implement original $16 active fall-through ($85:E42D family), $CE active handler, actual follower and bee/RNG paths as needed by real startup, then finish player OAM, HUD, module return, NMI, input and visual comparison. Full original gameplay dispatcher stays guarded. Prior limitations remain: synthetic intro/valid equipment fixtures, independent native boot, original supplemental floor-data authentication, nonzero armor, SPC, host integration, no full gameplay frame.

## Reproduce
python run_compare.py <corpus directory> <output directory>. New probes: original_landing_prefix_probe.c and original_sprite_frame_prefix_probe.c take original ROM, ALTTP asset pack, week, supplemental ROM and link cart-read/write wrappers. original_elder_prefix_probe.c takes original ROM, ALTTP asset pack, week. All new CSVs contain successful comparison records only; excluded fixtures and unimplemented branches explicitly documented above.
