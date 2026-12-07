# AST68 — Original dungeon entrance and HUD DMA
Parent AST67-original-hud.zip. Pinned snesrev 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. 24 cumulative patches; no ROMs, binaries or extracted asset payloads included.

## Implementation
- NMI_UploadHud, called by NMI_DoUpdates, selects original HUD source C780 and 398 bytes versus upstream C700 and 330 bytes. Handles 15-bit VRAM word address wrap (including previously unchecked ALTTP out-of-range transfers). Original code block 808D29–808D49; ALTTP 808B67–808B87. Does not clear the flag itself; existing NMI dispatcher owns flags.
- Extract shared Dungeon_SaveOverworldEntranceState from Dungeon_LoadEntrance. Original CF15–CFE9 and ALTTP D8B3–D987 match, including resume path and 16-bit offset clears.
- Original branch of Dungeon_LoadEntrance now selects 93 regular entrance records and four episode-indexed starts, extracts seven relocated 128-byte object tables, resets room-related state. Raw AST save field F3CE (16-bit) or death_var4 selects start. Episode room marker comparison updates word F406+2*episode except week 4 with low byte 2. Reference writes word 04BC, not just byte. Original floors clear for room >= 0x60, normal facing down for entrances 0/31, no upstream music-override heuristic. Data decoded from original ROM configuration, not packaged.
- ZeldaAstWorldLoadDungeonEntrance advances 828285 through entrance helper return, restores original per-dungeon key count F371 from F37E+palace/2 (or FF), rebuilds HUD and clears two torch flags. Ends before room-drawing JSR C1B9 at 82829F. Module 01 whole-frame dispatcher remains guarded.

## Evidence (this checkpoint)
- 160 HUD DMA block comparisons (128 original + 32 ALTTP), exact full VRAM and WRAM, disabled and enabled flags, eight destinations including wrap. Production NMI_DoUpdates additionally exercised with other DMA paths disabled; same HUD VRAM as isolated reference block, flags cleared and OAM copied as expected. Not a whole reference NMI comparison.
- 320 entrance-backup comparisons (256 original, 64 ALTTP), no non-stack WRAM differences. 4464 full entrance helper comparisons (4 ROMs * 4 campaign episode values * 93 entrances * 3 route conditions); stops before original RTS at 82D1DF, 2–3 stack differences only. Resume and marker fixtures included. Synthetic inputs, not all arbitrary save states. Includes start-by-follower and start-by-death branches.
- 224 chained original intro/world/entrance cases, 84 overworld return boundaries 82820C and 140 dungeon boundaries 82829F (84 ordinary, 56 temporary). Exact WRAM outside earlier scratch/stack policy, SRAM, VRAM, CGRAM, OAM. Legal equipment, inventory, entrance and key state assigned to both executions independently before world-load prefix. Zero armor. No copied reference result.
- Eight restored cold/carry smoke executions byte-identical to AST67. ALTTP 120 native and 10 differential frames byte-identical to retained AST67 controls (pristine rebuilt AST66). Earlier detached test suites remain historical in this bundle, not all rerun here.
- All 24 cumulative patches checked and applied to a full clean pinned git archive; six changed source files byte-identical to tested candidate. Initial check used only src/snes and was corrected to include upstream project files needed by existing patches. Updated clean runner syntax checked; not executed end-to-end.

## Reproduce
python run_compare.py <corpus directory> <output directory>. New original_nmi_entrance_probe.c and original_world_entrance_probe.c use original ROM, ALTTP asset pack, and ROM week (0 for ALTTP on former probe). audit_original_entrance.py hashes sources and tables.

## Next
Original dungeon drawing JSR $82:C1B9, following tile attributes/animated tiles/palettes, remainder of module 01 and restoration of temporary entrance. Independent boot, actual caller return from module 01, full NMI, nonzero armor, original world asset pack, live HUD, inventory/global save-field reconciliation, disk persistence and gameplay remain unresolved. Original persistent memory mapping remains test-only.
