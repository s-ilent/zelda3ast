# AST85 — Original ordinary overworld loading (Track A)

Parent AST84 PR #9, e549a8c746ac4b86f3a700dc11777521ad6e2b1f; integration base b19abac. Issue #3. Original Japanese ROM identities original_w1..w4 in tests/ast/input-hashes.json; no supplemental ROM mapped by the map/loading probe.

## Native implementation

- Ordinary light-world module 08 submodule 1: original ambient overlay selection at $82:AD7E–AF37, reading the original $04DB word (0, 1, 2); original overlay compressed quadrant streams $95/$96/$9D/$9E/$9F from the existing original directory. Save/restore map offsets and 16-bit transition state, set original PPU shadows and ambient-sound state, reuse shared overlay decoder and tilemap transfer.
- Submodule 2: original $82:E219–E224 calls $82:E1B9, which selects map dimensions from $82:ECE4, calls $82:E325 for Map32 expansion, blank BG1 initialization, ordinary entrance and bomb-door restoration, then builds the tilemap. The original main-module wire value advances to $0C (canonical 16), submodules cleared.
- Extract episode-specific blank, doorway and screen $33 adjustment tile IDs from original immediates at $82:E32E, E358, E363, E36D, E378, E38A. Bomb-door positions at $82:E225. Validate ranges. Reuse native memorized tile list, map decoder, stripe generation and upload. ALTTP/restored paths unchanged.
- Original event overlay bit $20 (original $9C:C348) and special screen/submodule callers not yet implemented; fail closed. Four-quadrant origin remains restricted to the 49 in-grid origins. No shared header, dispatcher, NMI implementation or WRAM layout changes.

## Evidence

Existing map probe extended, using the same scratch and active stack exclusions as AST84. Reference and native run independently after each initial fixture. Each upload consumes the corresponding generated native/reference tilemap; the chained cases continue from submodule 1 through upload, submodule 2 and upload without reseeding. The reference stops at the outer RTS before executing it.

| Stage | Entry / stop | Total cases |
|---|---|---:|
| Ambient overlay caller | $82:AD7E / AF37 | 1536 |
| Ambient overlay upload | $80:8F8A / 9030 | 1536 |
| Isolated screen-build/advance | $82:E219 / E224 | 1568 |
| Isolated screen upload | $80:8F8A / 9030 | 1568 |
| Chained screen-build/advance | $82:E219 / E224 | 1176 |
| Chained screen upload | $80:8F8A / 9030 | 1176 |
| New stage total | | 8560 |

All 8560 new and 1688 AST84 comparisons pass in WRAM, SRAM, VRAM, CGRAM and OAM (10248 total, 755051730 original instructions). Overlay fixtures: all 64 screen indices x 3 original modes x two WRAM patterns per episode; legal existing BG1 tiles, varied offsets. Isolated screen fixtures: 49 in-grid origins x 8 fixtures per episode (zero, FFFF, positive, negative entrance with bomb-door bit and two patterns). 49 x 6 x 4 = 1176 chained fixtures. No reference-state copy after fixture initialization; no expanded masks.

Full mandatory private command:
```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results>
```
Exit 0. 13723 logical room-exit frames, 28 property prefixes, 1296 direct exit cases (992 AST + 304 ALTTP), 10 regression traces (120 ALTTP native frames, 10 ALTTP differential frames, 8 restored cold/carry); all four legacy output CSVs byte-identical to AST84. Exact original, US, restored and supplemental SHA-256 checks run by the gate. Reconstructed checkout inherited from AST84; local verification commit c83eee6 differs from GitHub history, the three changed source/test blobs were individually matched after transfer.

## Integration boundary

This is native caller-chain parity, not complete logical frames. The natural opening fixtures still stop at $82:852B; Track C owns the nonzero $0136 SPC transfer and handshake. No forced flag, bypass, or dispatcher enablement. Next: event overlays and the SPC-independent next module logic, followed by full logical-frame comparisons once the SPC dependency is verified. No physical pixel/audio parity claimed. Track E's runner changes in PR #6 overlap the two count assertions; reconcile on integration and retain every suite. No ROMs, extracted data, or private results committed.
