# AST differential verification

The original-ROM probes exercise native C and the existing 65816 emulator independently after fixture initialization. GNU-compatible C compiler/linker, Python 3.10+, Pillow and PyYAML are required. Headless probes do not require SDL. The focused AST83 gate compiles shared units once and links three probes.

From the repository root:

```
python3 -m pip install -r requirements.txt
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results
```

The private corpus directory must contain `AST-PC-Corpus.zip` and `ast1.zip` through `ast4.zip` (the same named archive layout as the historical checkpoints). The runner validates exact input hashes, extracts assets to a temporary checkout copy, then runs 28 chained outdoor-property fixtures, 1,296 isolated ordinary exit comparisons (992 AST + 304 ALTTP), and ten compatibility traces (120 ALTTP native frames, 10 ALTTP differential frames, eight restored cold/carry runs). By default the ALTTP traces are checked against retained hashes; use `--pristine-upstream` to also rebuild the pinned upstream executable and compare fresh traces. No ROMs are provided here. Do not put them or private output under source control.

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

The additional historical selections cover only the stated bounds. Independent reset and audio parity are not established here.

## Rebuild pristine upstream controls

For release verification, add `--pristine-upstream` to the full gate. This
accepts a local Git checkout containing the exact pinned snesrev commit
`45a149d8b4bb8098f53d1009f76e76e7d8b79bbf` (tree
`5520644a23c33999e37675cd03104eb777979448`). The private
`zelda3-disasm-code.zip` Library archive contains this Git checkout; extract
its `zelda3/` directory outside the candidate checkout. A normal upstream
Git clone containing that commit also works. No network access is needed
during verification.

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --pristine-upstream /path/to/upstream/zelda3
```

The same option with `--suite base` performs only the ALTTP checks. Both
commands require a fresh private results directory. The original default
full gate remains mandatory and unchanged; this additional control is
recommended for release checks and shared-engine changes. No retained
hash is replaced or waived.

The runner exports the pinned Git tree, ignoring the upstream checkout's
index and working files, and compiles the original C engine and emulator
in a separate temporary build directory. Its own asset extractor consumes
the same validated US ROM. A headless adapter lifts the asset loading and
array accessor logic verbatim from upstream's SDL entry point; no gameplay
or emulator patches are applied. The existing shared compare probe is
compiled with `BASELINE` only for the control executable. Native and
differential runs use independent processes with the same inputs and
compiler options. Exact trace bytes must agree, including diagnostic
lines, and both must match the existing retained hashes.

The report records the upstream commit/tree, loader shim and independent
asset pack hashes, candidate/upstream/retained trace hashes, and the first
differing emitted line (or missing line) on a trace mismatch. The CSV
trace contains per-frame WRAM, SRAM, VRAM, CGRAM and OAM digests plus module
state; this is not an additional byte-level memory comparison or proof of
rendered/audio parity. The 304 direct US ROM exit routine comparisons
remain part of both full and base suites.

ROM-free comparator tests:
```sh
python3 -m unittest discover -s tests/ast -p test_pristine_control.py
```
