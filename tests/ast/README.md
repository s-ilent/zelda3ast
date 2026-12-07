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

## Expanded historical probe registry

`probe_registry.py` transcribes the original-ROM execution contracts from the
private AST83 `run_compare.py`. Each probe records expected row counts for
all episodes (and US ALTTP where applicable), required supplemental or
restoration configuration inputs, linker wrapping, compared memory fields,
reference PC constraints where historically checked, timeout and semantic
assertions. A zero-row fixture is executed and must emit no data rows;
`-1` indicates not applicable. All probes share one compiled engine.

| Selection | Probes | Expected comparison rows | Fixture executions |
| --- | ---: | ---: | ---: |
| `--suite historical-A` | 22 | 28,704 | 88 |
| `--suite historical-B` | 25 | 102,407 | 100 |
| `--suite historical-C` | 2 | 9,472 | 8 |
| `--suite historical-D` | 10 | 11,288 | 42 |
| `--suite historical` | 59 | 151,871 | 238 |

Counts are CSV comparison rows, not necessarily full frames; suites are
diagnostic, never a replacement for the mandatory full gate. The short
`A`–`D` selections retain their existing probe coverage, with additional
historical semantic checks now enforced (including the empty movement
fixture). All C probe files remain unchanged.

```sh
# Discover names without a ROM corpus.
python3 tests/ast/run_overworld_compare.py --list-probes
# Run a larger track-specific regression suite.
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite historical-B
# Select any registered probes; compile the engine only once.
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite probes --probe original_movement_probe --probe original_nmi_channel_probe
# ROM-free validation and pristine-control comparator tests.
python3 -m unittest discover -s tests/ast -p 'test_*.py'
```

Each command requires a new private results directory except discovery and
unit tests. A failing fixture leaves its private stdout/stderr and failure
description; successful fixture rows are aggregated by probe. The runner
continues collecting other fixture results after a comparison or process
failure, but the selected suite exits nonzero if any fixture failed.
The aggregate CSV includes only validated fixtures, so consult the overall
report and case counts before interpreting it. Missing fields, incorrect
weeks, invalid reference PCs, and incorrect row counts fail validation.
The existing historical state/coordinate/sequence/terminal checks are retained.
Track D includes two extra US routine fixture groups (module identity and NMI
entrance); these do not replace the 304 direct exit checks in the base/full gate.

The finalization probe uses the original executable reference with separately
identified original/restored native configuration fixtures. Original code,
reconstructed supplemental data and restoration configuration remain distinct.
Neither the HUD nor the dispatch suites verifies SoundLink audio, broadcast
packet processing or independent reset. These are the historical probe
contracts as written, not an independent audit of every fixture's setup.

Of the 68 retained C probes, 59 are registered here and three are run by the
mandatory full gate (`compare_probe`, `original_overworld_exit_probe`,
`original_overworld_properties_probe`). The six remaining sources
(`reference_probe`, `original_world_player_probe`, `original_room_exit_probe`,
`original_overworld_graphics_probe`, `original_overworld_palette_probe`,
`original_overworld_actor_probe`) are retained but not separately exercised
by this registry. Earlier chained prefixes overlap the current gate, but
are not claimed equivalent without separate verification. The old Python
audit tools and additional restored-stage recipes are likewise not included
in this historical selection. Keep their original evidence and contracts.
