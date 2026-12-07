# AST83 — Original outdoor property initialization
Parent AST82-original-room-exits.zip; pinned upstream 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf; 39 cumulative patches. No ROMs, extracted assets or executables.

## Implementation and evidence
- Extend original main graphics theme table from 24 to 37 entries and auxiliary themes from 22 to 49; reuse native decompression and bitplane conversion. Original animated outdoor packs selected by screen. Original music calculation here has no queued-music store.
- Reuse shared palette loading for original avatar, weapon, HUD and sprite palettes. Extract relocated outdoor palette directories. Regular outdoor background and auxiliary palette paths now supported.
- Original fixed colour, scroll, follower initialization and actor reload; shared mirror portal and indoor-to-outdoor state reset; ambient sound selection, BGMODE and HUD update. Stop at $82:852B before SPC bank handling, with submodule incremented. Ordinary nonzero light-world screens only, bunny path guarded. Not a complete outdoor frame or production module dispatch.
- Final candidate: 28 complete chained fixtures, seven identities per episode, with 13,723 consecutive exit frames and matching compared WRAM/SRAM/VRAM/CGRAM/OAM through the outdoor property boundary. No new scratch exclusions. Reference and native independently advance after fixtures; outdoor continuation is called as a prefix, not a whole frame.
- Final ALTTP 120 native/10 differential and eight restored cold/carry smoke traces match AST82 retained controls. Incremental reverse patch check passes; full clean reconstruction and earlier isolated exit tests not rerun here.

## Reproduce
`python run_overworld_compare.py <corpus directory> <output directory>` reconstructs source and builds focused probes; adapted from AST82 runner, not run end-to-end in this checkpoint. The final property probe and compatibility probe were built and executed separately. The corpus must contain the original project archives listed in AST82 notes. Supplementary floor data provenance remains unchanged. Next: SPC branch, map construction and outdoor gameplay dispatch. No claim of visible rendering or independent boot.
