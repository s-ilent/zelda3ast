# AST73 — Original landing wipe and opening actor preparation
Parent AST72-original-gameplay-entry.zip. Pinned snesrev 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. 29 cumulative patches, no ROMs or extracted binary assets.

## Implementation
Original AST uses a 224-word live HDMA window table at $7E:1B00 and a construction buffer at $7F:7000. Its descriptor is $80:DB27, instead of ALTTP's relocated table. Reuse the existing native iris geometry calculation, but select the original table and copy exactly 224 words, preserve trailing memory, and retain the original completion/music policy. SimpleHdma_GetPtr handles the original descriptor and live table. No new engine. Original sprite $CE initialization is ported into the existing AST sprite preparation dispatcher, including coordinate offset, projectile-ignore state and event-dependent AI state. It is original-profile only. This is not the active actor handler. $16 remains guarded because its initializer falls through to active behaviour; the incomplete attempt is not retained.

## Evidence
- 3,600 step comparisons (4 weeks x 2 queued music fixtures x 5 x positions x 5 y positions x 18 steps), 200 complete isolated opening sequences; exact non-scratch WRAM, configured DMA registers tested, VRAM, CGRAM, OAM. CPU scratch and stack excluded as specified by probe. Reference V-counter synthetic. Not physical scanline timing, rendered pixels or full NMI.
- 2,048 isolated $CE initializer comparisons (4 weeks x 16 slots x 4 episode markers x 2 event flags x 4 memory/coordinate fixtures), exact WRAM outside first 16 bytes and actually used stack.
- 140 chained dungeon-entry prefix tests (4 weeks x 7 identities x 5 dungeon fixtures), starting from synthetic intro entry through module 01 return, then native layer-effect/landing-wipe handlers vs reference $82:883A. All persistent and graphics buffers exact. Two additional direct-page bytes $74/$75 differ and are counted separately, with zero other differences outside earlier probe scratch exclusions; liveness not established. No reference output copied into native state. No global comparison-mask changes. Not a full module 03 frame or real input test.
- Final candidate 120 native and 10 differential ALTTP frames identical to retained pristine traces; 8 restored smoke scenarios (64 records) identical to AST72. New patch applies to previously clean AST72 cumulative source; updated full clean runner not executed end-to-end. Previous broad original-room regression matrices not rerun.

## Next
Complete module 03 after $82:883A: push-block update, lamp orientation, sprite dispatch including $CE active and $16 initialization/active fall-through, player OAM, live HUD and floor indicator. Enable complete frame dispatch only after validation. Then consecutive actual native frames, input, NMI and pixel comparison. Prior limitations remain: synthetic entry fixtures, original boot, nonzero armor, SPC uploads, dynamic follower, host integration and authentication of supplemental floor data.

## Reproduce
python run_compare.py <corpus directory> <output directory>. New spotlight and actor probes take original ROM, ALTTP asset pack, week. Gameplay prefix probe additionally takes matching supplemental ROM and wraps cart_read/cart_write. Each comparison CSV contains the final candidate's records.
