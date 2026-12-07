# AST differential verification

The original-ROM probes exercise native C and the existing 65816 emulator independently after fixture initialization. GNU-compatible C compiler/linker, Python 3.10+, Pillow and PyYAML are required. Headless probes do not require SDL. The focused AST83 gate compiles shared units once and links three probes.

From the repository root:

```
python3 -m pip install -r requirements.txt
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results
```

The private corpus directory must contain `AST-PC-Corpus.zip` and `ast1.zip` through `ast4.zip` (the same named archive layout as the historical checkpoints). The runner validates exact input hashes, extracts assets to a temporary checkout copy, then runs 28 chained outdoor-property fixtures, 1,296 isolated ordinary exit comparisons (992 AST + 304 ALTTP), and ten compatibility traces (120 ALTTP native frames, 10 ALTTP differential frames, eight restored cold/carry runs). The historical ALTTP control is a retained trace hash, not a newly rebuilt pristine executable. No ROMs are provided here. Do not put them or private output under source control.

This focused runner (or a documented successor preserving its coverage) is a mandatory private merge gate for all development tracks. Maintain base snesrev/ALTTP compatibility, including the native and differential traces and direct routine comparisons, in addition to AST and restoration regressions. Do not merge failing or unexecuted gates. Hosted GitHub CI is not planned: run with private corpus inputs in the agent environment, not on the maintainer's PC.

Other historical probe and audit sources are retained here for reuse. They may need updated fixtures or compile/link flags; not all are part of the focused gate. The full old recovery runners and detailed CSV evidence remain in the private AST83 checkpoint. For new probes, follow the existing fixture setup, drain DMA after CPU opcodes where necessary, compare independently advanced memory/PPU state, and document exact routine boundaries and exclusions. The reference mapping of missing broadcast PSRAM uses the separate reconstructed supplemental image and is not independently authenticated.

Known limits: synthetic startup fixture (not reset), logical NMI timing, bounded dispatch paths, no verified audio or rendered-pixel parity. The outdoor property boundary is `$82:852B`, before SPC and map initialization. See the checkpoint notes.

## Diagnostic suites and private run reports

The default command (or `--suite full`) remains the mandatory merge gate. The
following optional selections are **not** substitutes for it:

| Selection | Scope | Expected coverage |
| --- | --- | --- |
| `--suite base` | US ALTTP only | 304 direct exit cases, 120 native and 10 differential frames |
| `--suite A` | Original world routing | 576 routine comparisons, all four weeks |
| `--suite B` | Original controller movement | 1,120 frames in weeks 2–4; no week 1 movement fixture in this historical probe |
| `--suite C` | Original live HUD refill/score and floor indicator | 6,144 routine comparisons, all four weeks; not a broadcast packet or SPC test |
| `--suite D` | Original logical frame boundary | 49 frames, all four weeks; synthetic fixtures, not independent reset |

Example:
```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/base-results --suite base
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/gameplay-results --suite B
```

Use a fresh, empty results directory outside the checkout. `--jobs N` controls
parallel engine object compilation (default 2); probes still execute in
deterministic sequence. Do not run with Python optimization (`-O`), which
disables the existing assertions. The base selection uses only the US ROM
from the corpus archive. Other selections retain the original/supplemental
ROM distinction. No comparison masks or probe fixtures have changed.

Each run writes `verification-report.json` with selected scope, checkout HEAD,
source/test fingerprints, compiler, validated ROM hashes, timing, case
execution statuses, and overall PASS/FAIL. Probe stdout and stderr are kept
separately where the trace format allows, including on nonzero exit and timeout.
Use the final emitted CSV row and existing memory diagnostics to locate a
divergence; a case marked EXECUTED only indicates a zero process exit, not
that subsequent Python validation passed. Keep these outputs private; report
only aggregate counts, test scope and sanitized failure descriptions to GitHub.
A RUNNING report left by interruption is not a pass.

The additional historical selections cover only the stated bounds. The
retained ALTTP hash controls still need a separately rebuilt pristine
comparison; independent reset and audio parity are not established here.
