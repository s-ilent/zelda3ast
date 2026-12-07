# AST differential verification

The original-ROM probes exercise native C and the existing 65816 emulator independently after fixture initialization. GNU-compatible C compiler/linker, Python 3.10+, Pillow and PyYAML are required. Headless probes do not require SDL. The focused AST83 gate compiles shared units once and links six probes.

From the repository root:

```
python3 -m pip install -r requirements.txt
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results
```

The private corpus directory must contain `AST-PC-Corpus.zip` and `ast1.zip` through `ast4.zip` (the same named archive layout as the historical checkpoints). The runner validates exact input hashes, extracts assets to a temporary checkout copy, then runs 28 chained outdoor-property fixtures, 1,296 isolated ordinary exit comparisons (992 AST + 304 ALTTP), 32,328 original overworld map/loading/tilemap/upload, event overlay and spotlight-control stage comparisons, 201,504 passive overworld collision lookup comparisons (163,840 original AST + 37,664 US ALTTP), 64,032 original incremental scrolling and transition stripe/upload stage comparisons, and ten compatibility traces (120 ALTTP native frames, 10 ALTTP differential frames, eight restored cold/carry runs). The historical ALTTP control is a retained trace hash, not a newly rebuilt pristine executable. No ROMs are provided here. Do not put them or private output under source control.

This focused runner (or a documented successor preserving its coverage) is a mandatory private merge gate for all development tracks. Maintain base snesrev/ALTTP compatibility, including the native and differential traces and direct routine comparisons, in addition to AST and restoration regressions. Do not merge failing or unexecuted gates. Hosted GitHub CI is not planned: run with private corpus inputs in the agent environment, not on the maintainer's PC.

Other historical probe and audit sources are retained here for reuse. They may need updated fixtures or compile/link flags; not all are part of the focused gate. The full old recovery runners and detailed CSV evidence remain in the private AST83 checkpoint. For new probes, follow the existing fixture setup, drain DMA after CPU opcodes where necessary, compare independently advanced memory/PPU state, and document exact routine boundaries and exclusions. The reference mapping of missing broadcast PSRAM uses the separate reconstructed supplemental image and is not independently authenticated.

Known limits: synthetic startup fixture (not reset), logical NMI timing, bounded dispatch paths, no verified audio or rendered-pixel parity. The chained outdoor property boundary is `$82:852B`, before SPC and map initialization. The AST86 map probe additionally verifies original ordinary quadrant construction, tilemap generation, ambient and event overlays, terrain screen-build callers and VRAM uploads, and the outdoor spotlight-control routine chain (not the full module). The AST87 collision probe independently tests original and US fine/coarse attribute lookups (not full movement). The AST88 scrolling probe additionally verifies ordinary and transition stripe generation and chained VRAM updates on independently constructed original terrain (not camera-driven movement). See [AST88 notes](../../docs/ast/AST88-NOTES.md), [AST87 notes](../../docs/ast/AST87-NOTES.md), [AST84 notes](../../docs/ast/AST84-NOTES.md), [AST85 notes](../../docs/ast/AST85-NOTES.md) and [AST86 notes](../../docs/ast/AST86-NOTES.md) for scope and exact boundaries.
