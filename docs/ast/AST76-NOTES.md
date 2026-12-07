# AST76 — Original dungeon module return and live HUD
Parent AST75-original-elder-active.zip. Pinned snesrev 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. 32 cumulative patches. No ROMs, extracted binary asset packs or executables.

## Implementation
- Share existing dungeon frame processing, scroll restoration, and LinkOam_Main unchanged. Expose bounded player-OAM prefix for comparison.
- Original HUD refill, 24-bit score/target and carry/borrow, relocated magic/ammo/health and low-health warning, heart animation, bow-icon refresh and floor indicator. Separate existing original HUD drawing into hearts and counters so live updates do not replace the complete tilemap. Original score target limit 99,999 (actual can transiently reach 100,000). FF goal high-byte forced-decrement path remains guarded; other unusual score ranges not verified. Existing floor glyph and refill maximum tables shared.
- Original module 03 (canonical 07) initial landing-wipe submodule 0F/subsubmodule 00 now enabled in native Module_MainRouting. Other original gameplay dispatch paths remain guarded. Existing guards for unsupported actors/follower/bee still apply.

## Evidence
- 4096 isolated live refill comparisons (1024 per episode); 2048 floor indicator comparisons (512 per episode). Exact compared WRAM, CPU scratch $00–0F and touched stack only excluded. Valid synthetic health/upgrade/clock fields; eight score pairs including 16-bit rollover and target cap. Bow refresh, paused HUD, heart animation, warning timing and floor indicator included.
- 49 chained player-OAM and 49 actual main-module dispatcher return comparisons. Seven Week 1 and fourteen each Weeks 2–4. Actual original dispatcher at $80:8136 with synthetic long-call stack return $80:8000; actual RTL executed. Native Module_MainRouting completes. Exact SRAM, VRAM, CGRAM, OAM and compared WRAM; same two separately reported $74/$75 scratch differences and previous exclusions. Valid refill/upgrade and score-target fields explicitly set on both sides before world loading. No reference output copied into native state. 84 follower and seven bee-hook cases still excluded. First landing call only; subsubmodule 01 is not enabled.
- AST67 HUD regression 3328 cases rerun with final candidate. ALTTP 120 native and 10 differential traces and eight restored-ROM cold/carry smoke traces byte-identical to AST75 (retained pristine control from AST66). All 32 cumulative patches apply to fresh archive of pinned upstream; four modified files byte-match tested candidate. Full clean runner not run end-to-end.

## Next
NMI_PrepareSprites original entry $80:867C (main-loop JSR), then NMI graphics transfers, input, audio/clock and full frame boundary. Port remaining elder states and $CE/$73 active handlers for consecutive frames; original follower/bee/RNG, reset, supplemental data authentication, host and pixel comparison remain open. No full console frame, live controller movement, or independent boot claimed. Earlier limitations remain.

## Reproduce
python run_compare.py <corpus directory> <output directory>. New probes original_live_hud_probe.c takes original ROM, ALTTP asset pack, week; original_player_oam_probe.c and original_dungeon_return_probe.c additionally take supplemental ROM and link cart read/write wrappers. See CSVs for evidence and relocated routine provenance.
