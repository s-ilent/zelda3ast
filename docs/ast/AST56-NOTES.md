# AST56 — Sparse glyph graphics and first post-presentation native frame

Parent AST55-native-intro-text-index.zip, upstream commit 45a149d8b4bb8098f53d1009f76e76e7d8b79bbf. Cumulative 12 patches applied by run_compare.py. All changes are within existing snesrev startup and differential frame paths.

## Correction of AST55 semantics
The cumulative index at $7F:5B00 indexes sparse glyph graphics, not a table of message addresses. The decoder at $8E:9FF3 reads the index, uses the payload at $8E:B1D7 and the presence directory at $8E:E9F8. The directory comprises 512 records of five bytes, and its popcount equals the payload length 14369. The unpacked records are 44 bytes, with leading four bytes zero and 40 presence-controlled bytes. The 16929-byte payload plus directory is smaller than the 22528-byte expanded intermediate representation by 24.85%, but larger than the 16384-byte startup output. The decoder is also called from the glyph path at $8E:9E07. Motive is inferred; not a claim of documented Nintendo intent. All eight original/restored code and asset hashes are identical (glyph-graphics-provenance.csv). Actual dialogue stream decoding remains unimplemented.

## Native startup changes
- Configuration unpacks the indexed payload; existing AST index builder renamed ZeldaAstBuildGlyphIndex. ALTTP pointer generation unchanged.
- Module00_Intro submodule 1 subsubmodule 2 calls native ZeldaAstBuildIntroTiles, based on $8E:A06A. 512 input records, 1024 16-byte output tiles interleaved in $7E:2000–5FFF. Each half has 16 bytes plus 6 packed bytes; the original shift/rotate reconstruction produces the two-plane tile bytes. Record 0xCC clears both tiles. Input record ordinal is independent of destination X stride; a first implementation erroneously used X as the input index, and was corrected from the ROM branch target. Preserves observable graphics scratch buffers at $7F:0000 and $7E:BFC0 and final loop state at $7F:1200 / $1CD9. No copied reference output, no shared renderer changes.
- Post-presentation comparison starts from AST55's explicit reference-only seed. Executes the actual native and ROM frame, both advance subsubmodule 02 to 03 at $80:8088. Exact comparison of full 16 KiB generated tile buffer, 50-byte expanded-record buffer, 64-byte conversion buffer, all SRAM/VRAM/CGRAM/OAM. Strict comparison still reports divergence (7 bytes at $02,$03,$05,$09,$0A,$0E,$0F). These are direct-page pointers/temporaries from assembly. No new masks or reference state resynchronization; no claim of fully continuous native startup.
- Exploratory Week 1 no-op frame: 11760 WRAM differences; corrected implementation: 7. Do not treat the no-op as a shipped implementation. An initial fresh patch failed due to line endings; regenerated with original CRLF preserved.

## Reproduce
`python run_compare.py /path/to/corpus /path/to/output` fresh source extraction, cumulative patches, local US asset extraction, pristine/patched headless builds, 120 native and 10 differential ALTTP control frames, AST five test stages twice per restored episode. `python audit_glyph_graphics.py /path/to/corpus /path/to/output/glyph-graphics-provenance.csv` verifies hashes for all eight reference ROMs. No ROMs, extracted assets or binaries included. Historical AST55 notes retained, but their index semantics superseded by this analysis.

## Next
Investigate subsubmodule 03 in existing intro dispatcher. Classify scratch liveness before permitting continued comparison past the seven direct-page bytes; no automatic sync. Keep restoration presentation unimplemented for now, use explicit development seed only. Native reset, standalone asset extraction, general text rendering, save/replay, desktop execution and gameplay still outstanding. This is one post-presentation frame, not an independently booted AST game.

## Executed results
Fresh cumulative build passed after the CRLF fix. All four restored variants, all five stages repeated byte-identically. 120 native and 10 differential US control frames match pristine.
