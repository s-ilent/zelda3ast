# AST77 — First original logical gameplay frame and avatar DMA
Parent AST76-original-dungeon-return.zip. Pinned snesrev 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. 33 cumulative patches. No ROMs, extracted binary asset packs or executables.

## Implementation
- Original avatar graphics are extracted from ROM banks $90 and $98 at configuration. NMI selects the correct bank by original WRAM $1E7E. ALTTP and restored profiles unchanged.
- Existing NMI_PrepareSprites and NMI_DoUpdates shared implementation, with original HUD transfer already ported. All ten lookup tables byte-identical across original episodes and upstream native values.
- No extension to gameplay guard beyond AST76's initial landing-wipe call. No new comparison masks.

## Evidence
- 4848 isolated sprite preparation + DMA comparisons: 303 pose indices, two avatars, two timer/transfer conditions, four episodes. Exact non-stack WRAM, VRAM, CGRAM, OAM. Valid bounded table inputs; not exhaustive Cartesian product or arbitrary invalid indices.
- 49 chained tests each at sprite preparation, NMI_DoUpdates return, NMI interrupt RTI, and full logical frame. Original main-loop body starts $80:808D (after CLI), returns to wait at $80:8088, then synthetic interrupt entry $80:814A and RTI back to $80:8088. Native calls ZeldaRunFrameInternal(input,1), test only sets reference attachment flag to allow independently initialized synthetic fixture. No reference state copied. Previous scratch exclusions remain including $74–75. Exact compared WRAM, SRAM, VRAM, CGRAM and OAM. Actual CPU timing, all PPU register state, audio output and rendered pixels NOT compared. Controller input latched during NMI, not yet consumed by active player movement.
- Synthetic intro skips reset: valid animated DMA sources/timers explicitly assigned on both sides; otherwise zero animated source would upload CPU scratch. No packet modem assumption using reference emulator flag, clock tick seeded at 3600; unchanged-minute pre-frame state, ordinary non-rollover countdown. No new audio bank upload. Earlier 91 follower/bee-containing cases excluded.
- Final candidate rebuilt and ALTTP 120 native/10 differential and 8 restored-ROM cold/carry smoke traces matched AST76 byte-for-byte. 33rd patch applies to retained fresh AST76 cumulative source; all three changed files match tested candidate. Full clean runner not executed end-to-end.

## Next
Second landing-wipe frame (subsubmodule 01), active $CE/$73 and elder states, NMI-to-main continuous input, reset, physical frame/pixel comparison, supplemental asset authentication and desktop host. No independent boot or actual playable movement claimed.

## Reproduce
python run_compare.py <corpus directory> <output directory>. original_sprite_dma_probe takes original ROM, ALTTP assets, week. Other four new probes also take supplemental ROM and link cart wrappers. See CSVs for data and table hashes.
