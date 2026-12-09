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
parallel engine object compilation (default 2). See the parallel world
probe section below; validation and report ordering remain deterministic. Do not run with Python optimization (`-O`), which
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
| `--suite historical-A` | 27 | 83,820 | 108 |
| `--suite historical-B` | 25 | 102,407 | 100 |
| `--suite historical-C` | 2 | 9,472 | 8 |
| `--suite historical-D` | 10 | 11,288 | 42 |
| `--suite historical` | 64 | 206,987 | 258 |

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

All 68 retained C probe sources now have executable entry points: 64 through the
historical registry, three through the mandatory full gate, and one through the
reference-only suite below. The old Python audits and extra restored-stage
recipes are not yet integrated. Retain their original evidence and contracts.

## Earlier world construction boundaries

The expanded world suite and named selection include the five remaining
native probes. These use unchanged original probe sources:

| Probe suffix (original_…_probe) | Reference boundary | CSV rows, all episodes |
| --- | --- | ---: |
| world_player | $82:820C / $82:836D | 224 |
| room_exit | $82:83C3 | 13,723 |
| overworld_graphics | $82:846A | 13,723 |
| overworld_palette | $82:848F | 13,723 |
| overworld_actor | $82:84B2 | 13,723 |

The last four each also emit seven separately validated prefix records per
episode (112 total across the four probes). The runner checks exact identity
sequence, episode, and the historical compared memory-region differences;
it saves these records as separate `*-prefix.csv` files and counts them in
`historical_prefix_rows`. Frame rows still require matching coordinates,
PC $80:8088, terminal module 4/submodule 0, and 18 module-11 rows per identity.
These repeated frame paths reach different intermediate routine boundaries:
the counts are comparison rows, not unique gameplay frames.

## Reference-only emulator regression (AST52 contract)

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite reference --pristine-upstream /path/to/upstream/zelda3
```

Requires the pinned upstream Git object and validated US/restored ROMs only;
no asset extraction, native game execution, or original-ROM supplemental
inputs are used. Both executables compile the same retained
`reference_probe.c` against their own emulator and CPU infrastructure.
A test-only visibility wrapper (the original AST52 wrapper) is appended
to the temporary upstream CPU infrastructure translation unit to invoke its
existing static frame function. No gameplay or emulator algorithm changes.

The US 600-step trace must match pristine upstream exactly. Each restored
episode executes 600 steps twice in separate processes and must reproduce
its trace exactly, with 144 returns to $80:8088 and final PC $80:8088.
Other PCs are reported as other boundaries, not assumed to be physical
frames or polling boundaries. The historical probe's ROM integrity,
initialization/callback, SRAM alias and reset assertions remain active.
CSV schema and consecutive step indices are also checked. The report
retains both raw traces and the first differing line on failure; the
summary records the compared hashes, counts and final CPU/module state.

The restored comparison demonstrates determinism, not original SoundLink
behavior or native equivalence. Trace fields include CPU registers, memory
digests, PPU state and APU cycle count, not full byte-level memory/audio/pixel
equivalence. This diagnostic suite does not substitute for the mandatory
full gate or the independent native ALTTP comparison.

## Verification integrity and negative controls (E05)

The full gate now also rejects malformed/duplicate-header CSVs, incorrect
exit/episode/fixture identity sequences, nonconsecutive room frames and
incorrect outdoor-prefix identity order. The original counts, return
boundaries, comparison fields and historical trace hashes remain required.

Failed or timed-out probe processes retain a structured private diagnostic:
last emitted row, last prefix record, first explicitly reported memory
difference by region and the last emitted reference PC. For a failing
outdoor prefix, preceding allowed player-OAM scratch reports are excluded
from the diagnostic summary (not from comparison); the expected prefix
boundary is labeled separately from the previous observed frame PC.
Offsets/values come from probe output, not an instruction-level causality
trace. A region for which the probe emits only a mismatch flag may have no
address; raw stderr/stdout remain authoritative.

### Restored startup negative controls

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite restored-controls
```

Runs all seven historical startup recipes (sentinel, first-frame, boundary,
boundary-corrupt, post-logo, tilemap-corrupt, save-corrupt) and five
additional warm/other/mismatch/stale/carry save fixtures for each restored
episode, twice each. The 48 recipe traces (276 rows) must be deterministic;
the four negative-control recipes per episode must report the expected
pre-mismatch status. The sentinel verifies exact differing byte offsets in
WRAM, SRAM, VRAM, CGRAM and OAM; save-corrupt additionally checks high SRAM.
Original probe assertions also remain active. This is a restoration
compatibility/negative-control suite, not an original broadcast reference.

**Fixture discontinuity:** the restored compare probe explicitly attaches
native state from reference at the initial development seed and reattaches
after the reference-only presentation resume. The latter is a new fixture,
not a matched native interval. The trace must retain its
`reference-only-resume,not-compared` row. These comparisons establish
bounded native behavior after seeding, not independent cold boot or
continuous native startup. The original chained properties probe also
sets identical explicit valid equipment, inventory, route and pre-frame
inputs after the introductory routine; those intervening writes cannot
establish correctness of the overwritten intro outputs. No claim of
reset-to-gameplay parity follows from these fixtures.

### Isolated engine mutation checks

```sh
python3 tests/ast/run_mutations.py /path/to/private/corpus /path/to/private/mutation-results --workers 2 --jobs 2
```

This is an opt-in diagnostic, not a merge gate. The script copies tracked
source/test files into temporary local checkouts, requires passing full and
HUD controls, then makes one exact-anchored source edit per independent
checkout. No real checkout or reference inputs are modified. It classifies
an actual nonzero probe exit at the expected fixture/region/address as
DETECTED; an unrelated compilation, process or reporting failure is ERROR,
not detection. The report records original and mutated source hashes.
The deliberately excluded scratch-write case is expected to SURVIVE; the
overall mutation command succeeds only if the classifications match the
documented expectations. This is not a general mutation score.

| Fault | Suite | Expected |
| --- | --- | --- |
| Preserve indoor flag at ordinary dungeon exit | full | DETECTED, WRAM $7E:001B |
| Wrong outdoor BGMODE copy | full | DETECTED, WRAM $7E:0094 |
| Increment floor indicator timer by two | C | DETECTED, WRAM $7E:04A0 |
| Flip low WRAM scratch at floor-indicator entry | C | SURVIVED, existing $7E:0000 exclusion |

### Initial scratch-mask audit

The original direct exit test excludes only reference-used stack bytes
above the minimum observed SP and through $01FF. The chained properties
test excludes low $00–$0F, $BD–$CD, route-dependent $7C–$7F and $B7–$B9,
reference-used stack bytes, and separately counts $74/$75 player-OAM
scratch. Its stack minimum accumulates across the fixture. The live HUD
test excludes low $00–$0F and reference-used stack bytes. These are
existing exclusions, not a proof that all such bytes are dead at subsequent
boundaries. In the fresh baseline all 13,723 room frames and 28 prefixes
had two separately reported OAM-scratch differences. The scratch mutation
increased raw WRAM differences by one in all 2,048 floor fixtures and was
not rejected by the HUD suite. Thus a concrete blind spot remains; no
mask has been widened or tightened based only on this experiment. A
future boundary-specific read-before-write audit is needed before removing
or justifying these allowances.

The original properties probe initializes shared fixture inputs and
then advances native/reference independently within the bounded frame and
prefix loops. This is a targeted source audit of the focused gate, HUD and
restored compare probe, not an independent audit of every historical fixture.
Legacy ALTTP differential normalization is upstream behavior; fresh
upstream trace matching remains an additional guard, not a raw unmasked
ALTTP equality claim.

## Reference scratch-memory lifetime observation (E06)

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite lifetime
```

This opt-in audit uses the original chained room-exit/overworld-properties
probe, with exact-anchor instrumentation in a temporary build copy only.
The tracked engine and C probes are unchanged. It observes physical reference
WRAM accesses at the actual memory-operation sites in `snes.c` (both WRAM
banks, mirrors and the $2180 B-bus port, including DMA); it restricts the
observer to the reference Snes instance. A bus self-test checks direct,
mirrored, high-bank non-aliasing, and B-bus accesses before fixture reset.
All original comparisons and assertions still execute. Missing anchors,
incorrect snapshots, unexpected high-WRAM mismatches and missing discard
proofs fail the audit. The run reports hashes of the original and generated
instrumented sources and the observer header.

Every frame boundary and each of the five chained outdoor prefixes is
snapshotted. For each differing byte in $7E:0000–01FF, the next bounded
interval records R (reference reads first), W (reference writes first),
H (fixture host write first), or U (unobserved before the next boundary).
U includes the last supported prefix, where there is no successor.
H is not an original bus overwrite. The bus PC is the CPU's PC at access;
the opcode PC is the most recent reference opcode entry, including when
DMA is drained afterward. It is not a general instruction-causality trace.
All raw differences at these boundaries were within the observed range
on this corpus. Repeated observations are byte/boundary pairs, not unique
addresses or independent executions.

The audit also follows the genuine long-call return paths of the original
floor-indicator routine, using its reference stack return address and
restored SP, then observes the first access to $7E:0000. It does not create
a successor to the isolated synthetic HUD fixtures.

At the frame boundary, the only observed read-first discrepancy was
$7E:0000 at $80:8A78. The original 16-bit long load at $7F:FFFF reads its
high byte via $80:0000 (WRAM mirror), then immediately masks it with
AND #$00FF. The audit validates the exact original instruction sequence
in each ROM and the executed accumulator width, PC, accumulator and flags
through both instructions. It separately records the next physical access
after this discarded high-byte read. No comparison exclusion is changed.

Fresh baseline: 13,723 frames, 140 outdoor boundary snapshots, 781,474
differing-byte observations (594,081 write first; 13,695 read first;
173,698 unobserved; zero host-write first). All 13,695 read-first cases
satisfy the dynamic discard check and are followed by a write before
another read. The 8,200 genuine HUD returns (8,172 to $80:80E6 and 28
to $82:9A43) are all followed by a write to $0000 before a read.
The OAM scratch bytes $0074/$0075 are overwritten first on every
successive logical frame, but not accessed on the 28 final-frame-to-exit
intervals or subsequent supported outdoor prefixes.

This is a bounded reference-side lifetime observation, not a proof of
native-side dead stores, all possible callers, interrupt timing, or
liveness after $82:852B. Untouched values must remain unresolved rather
than be treated as dead. A mutation surviving the isolated HUD mask is
not thereby proven harmless in arbitrary game paths. No comparison masks
or fixture semantics have changed. Keep the observation CSVs private.

## Native scratch perturbation (E07)

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite perturbation --jobs 4
```

This optional diagnostic compiles the unmodified engine once and instruments
a temporary copy of the existing chained original-ROM properties probe.
Each original episode executes in separate processes: one unmodified
control, two low-WRAM XOR patterns ($FF, alternating $55/$AA for $0000–000F),
one $0074/$0075 complement, and one complement of $00BD–00CD plus
route-specific $007C–007F and $00B7–00B9. The latter includes route-specific
bytes only where the existing fixture's comparison permits them. No stack
bytes are targeted. Only native WRAM changes, and the reference is never
used to seed or restore it. Every accepted frame boundary and each of the
first four outdoor prefixes receives the next intervention; the final
properties boundary has no injection. The first frame is not perturbed.
All original probe comparisons, fixture logic and assertions remain active.

The independent control and variant boundary snapshots include exact
$0000–01FF bytes, 64-bit FNV-1a digests of remaining native WRAM, SRAM,
VRAM, CGRAM and OAM, and reference memory-region digests. Validate
episode/identity/frame/stage, reference PC, stack minimum, route,
reference digests, input and emitted trace fields, and injection counts.
Original frame and final-prefix comparisons still compare actual memory
against the reference with their preexisting exclusions. Intermediate
prefix comparisons between native runs use the exact low-WRAM snapshot
and the region digests (not a new exact full-memory comparison).
Report target-only differences, propagation to other already-excluded
bytes, differences outside the existing mask and other region differences
separately. A genuine compared influence fails the suite; malformed
output, unrelated nonzero exit or changed reference path also cannot pass.
The private raw logs preserve the snapshots and injection events.

Fresh E07 result: all 16 episode/pattern variants complete, 55,452
control/variant boundary comparisons, 55,340 injection events, and
802,430 individual byte flips. 327,972 byte/boundary differences persisted
within the targeted scratch groups, none propagated into other excluded
bytes or compared regions. Each pattern covers 13,723 logical frames
and 140 outdoor prefixes across four episodes. In post-run evidence
validation, all 112 initial-frame variant snapshots matched the control
exactly, and both unperturbed control comparison CSVs were byte-identical
to the fresh AST83 baseline. The default full gate with pristine upstream
also passed. These are cumulative, finite-pattern perturbations, not
single-byte causal isolation, exhaustive proof of all scratch values,
native instruction-level access analysis, or verification past $82:852B.
The current comparison masks are deliberately unchanged.

## Controller recording and replay (E08)

Record the existing original-ROM chained room-exit fixtures and independently
replay them in fresh processes:

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/record-results --suite replay --jobs 4
```

This creates `record-results/recording/` only in the private results area.
A complete, passing recording includes a version-1 manifest and four files
per episode: controller inputs, frame comparison trace, checkpoint trace
and final outdoor-prefix comparison trace. Input files have no header:
each line is `episode,identity,frame,input_hex` (1-based logical frames,
four hexadecimal digits for the native controller bitfield). The same
input is passed to native and to the original emulator's existing reversed
controller-bit mapping. Replay overrides the original adaptive input choice
but does not remove fixture state guards, frame limits or terminal assertions.

Rebuild and replay a saved recording against another checkout:

```sh
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/replay-results --suite replay --replay-from /path/to/private/record-results/recording --jobs 4
```

The versioned manifest records fixture/observer source hashes, original and
supplemental ROM hashes, generated asset-pack hash, recording source
fingerprint and SHA-256 of every recording file. Replay validates file hashes,
fixture and input provenance, exact input/trace agreement, checkpoint order,
and existing frame/prefix contracts. The recorded engine source fingerprint
is reported but is deliberately not required to equal the candidate: that
would preclude regression testing across engine changes. If fixture/observer
code or input assets change, this version requires a new recording. File
hashes detect accidental changes, not maliciously re-authored recordings.

Every fixture has an initial checkpoint before the first controller input,
one per logical frame, and five outdoor prefix checkpoints (exit, graphics,
palette, actors, properties). Checkpoints compare exact native low 512 bytes
(including scratch) and FNV64 digests of remaining native WRAM, SRAM, VRAM,
CGRAM, OAM and reference memory regions, plus boundary identity, reference PC,
stack minimum and route. This is strict **record/replay reproducibility**;
the original native-versus-reference mask is not changed. The existing
unmasked memory-region comparisons and historical assertions still execute
during both record and replay. Checkpoints are observations, never restoration
or seeding data. Missing/extra controller rows fail in both the Python
validator and the temporary C consumer. The runner preserves raw output
and reports the earliest observed differing checkpoint (including first
differing low WRAM byte where available) and the first changed frame/prefix
trace row. An observed mismatch is not an instruction-level cause.
A successful recording is published with its manifest only after all four
episodes pass.

The initial E08 positive run replayed 13,723 input frames and 13,891
checkpoints (28 initial + 13,723 frame + 140 prefix) in 28 independent
synthetic-start fixtures. A separate rebuild using the saved recording
passed. A negative control changed one movement input in episode 1,
identity 1, frame 576 from $0040 to $0080, updated the input/trace file hashes
but retained the original checkpoints. The native/reference probe itself
completed successfully; replay rejected the change at frame 576, first
low WRAM difference $00F0 (02 vs 01) and reference WRAM digest change.
Frame 577 then differed in player X ($0277 vs $0279) on both engines.
Thus identical native/reference behavior under changed input cannot hide
a replay regression. Keep this private evidence out of Git.

This is a first reusable format for the original synthetic room-exit
fixtures, not a general save-state format, an arbitrary new gameplay
scenario runner, independent reset verification, physical frame timing or
audio/pixel parity. Further supported gameplay/reset paths need their own
fixture implementations and provenance. The existing full gate remains
mandatory; replay is an optional additional diagnostic.

## Scenario-based replay (E09)

The replay coordinator is no longer restricted to the chained room-exit
fixture. `replay_scenarios.py` defines the registered scenario contracts;
`controller_replay.py` owns input serialization, ordered checkpoint
validation, recording integrity/provenance, subprocess execution and
first-divergence reporting.

```sh
python3 tests/ast/run_overworld_compare.py --list-scenarios
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/movement-results --suite replay --scenario movement
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/replay-results --suite replay --scenario movement --replay-from /path/to/private/movement-results/recording
```

| Scenario | Original episodes | Fixtures | Input frames | Checkpoints |
| --- | --- | ---: | ---: | ---: |
| room-exit (default) | 1–4 | 28 | 13,723 | 13,891 |
| movement | 2–4 | 28 | 1,120 | 1,148 |

The movement adapter retains the historical `original_movement_probe.c`
contract: weeks 2 and 3 use save fixture 5, week 4 uses fixtures 2 and 5,
each across all seven identities for 40 frames. Week 1 has no supported
movement fixture and is not part of this replay scenario; its historical
zero-row execution remains in the historical suite. This adapter has no
outdoor prefixes. The original movement assertions, exact memory comparisons,
coordinates, return PC and directional movement checks remain active.

Version-1 input and checkpoint identity fields are scenario-defined case
keys. Room-exit uses the original identity directly; movement uses the
stable bijection `(identity-1)*8 + save_fixture + 1`. The original probe
frame trace still contains the two original fields separately. New manifests
include the explicit case map and generated instrumented source SHA-256;
movement requires both. Failure reports decode the case into its original
identity and save fixture. A scenario without prefix records has an empty
prefix file, which must be validated as empty. Recordings cannot be replayed
under a different fixture contract. Existing E08 room-exit manifests without
the two new provenance fields remain accepted under the unchanged room-exit
contract; the generated room-exit C source is byte-identical to E08.
Select the matching scenario explicitly for a non-default recording.

### Adding another supported scenario

Register a bounded `Scenario` in `replay_scenarios.py`: specify a versioned
fixture name, probe, supported episodes, ordered unique numeric case keys,
case-key encoder/decoder, frame cap, observed stage/PC sequence,
instrumentation function, differential trace validator, required source
dependencies, link flags and optional prefix codec. The original-ROM
command method supplies the current probe argument convention; a new
scenario with different startup/input requirements must provide the
appropriate execution adapter. Instrument controller selection before
either implementation receives input and emit initial/frame/prefix
observations without loading any checkpoint into game state. Preserve
all original comparison and fixture guards. Validate the new scenario
against an independently captured trace, repeat it from a saved recording,
and test rejection of an actual behavioral change.

This is a reusable adapter for bounded original-ROM logical-frame probes,
not an arbitrary scenario scripting system or a general independent-reset
runner. A Track D reset fixture still needs its own independent startup
implementation and appropriate input/build adapter. The common input and
checkpoint schema currently assumes logical frames and the shared native
and reference memory regions; adding new observability may require an
explicit schema extension.

E09 positive results: movement 1,120 inputs / 1,148 checkpoints, all 28
fixtures PASS; two recording runs' CSVs identical and original frame
traces byte-identical to E03. Saved movement replay PASS; legacy E08
room-exit recording PASS unchanged. A changed week 2 identity 1 fixture 5
frame 26 input ($0020 to $0080), with original expected checkpoints and
updated input/trace file hashes, produced a successful original probe exit
but replay rejected at frame 26, PC $80:8088, native low WRAM $00F0
($04 vs $01). The next frame diverged in position on both implementations.
No engine, existing probe, or comparison exclusion changes.

## Historical ROM-data audits (E10)

```sh
python3 tests/ast/run_overworld_compare.py --list-audits
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite audits
python3 tests/ast/run_overworld_compare.py /path/to/private/corpus /path/to/private/results --suite audits --audit original_room_objects --audit original_hud
```

The optional, compiler-free audit suite runs all 11 retained Python audit
scripts (or a named subset) unchanged. All nine required ROM inputs (US,
four original and four restored) are independently hash-validated first,
even for a subset. Unambiguous archive membership is required. Only
validated members are copied to private temporary archives; supplemental
images are not needed. Each audit executes in an isolated Python process
with assertions enabled. The runner preserves private stdout/stderr and
requires the exact expected output filenames, row counts, column structure
and canonical SHA-256 of each CSV's ordered fields (JSON array of rows
including header, compact UTF-8 JSON serialization). CRLF/LF differences
are intentionally normalized. The controls were independently reproduced
from the 13 corresponding CSVs in the verified AST83 recovery manifest;
only aggregate digests and row counts are retained in Git. No ROM bytes,
extracted data or per-record provenance are committed.

All 11 audits reproduce 1,000 provenance rows in 13 tables: room objects
and doors (576); HUD (100); module identity/routing (100); world loading
(68); entrance (60); item graphics (56); glyphs, intro damage, intro
tilemap clear, original/restored finalization, and text index (8 each).
A selected room/HUD run reproduces 676 rows. The full suite rejects a
single altered original-ROM byte before invoking an audit and rejects
a modified glyph audit output with the same row count. These are source
ROM structure, identity and historical provenance checks, not a test that
the current native engine consumes each audited record correctly. In
particular historical status labels and candidate module correspondences
are not present-day implementation or parity claims. Runtime differential,
replay and mandatory ALTTP gates remain separate.

The original 11 audit files and engine sources are unchanged. Fresh E10
full+pristine gate passed and all four legacy CSVs are byte-identical.
Private audit output, including addresses and per-record hashes, stays
outside Git. Do not upload ROMs or generated asset tables to GitHub.

## Primary snesrev matching and upstream StateRecorder replays (E11)

Native/reference matching is the primary correctness method. Prefer the
existing snesrev CPU infrastructure, snapshot comparisons, engine frame
dispatch and StateRecorder over developing a separate gameplay matcher
or recording engine. Original AST routine/logical-frame probes are bounded
development tests until the original broadcast reference is supported
through the shared matcher. Replay fingerprints, data audits and memory
diagnostics supplement matching; they never substitute for it.

The existing full/base gate's ten ALTTP differential frames now require
one successful invocation of the original frame matcher per frame.
The temporary-build adapter counts successful post-comparisons and aborts
immediately on the first pre/post mismatch, rather than taking the
upstream interactive debugging retry/restore path. The normalization
policy, WRAM/SRAM/VRAM comparator and native/reference advance operations
are untouched. No tracked engine source is changed.

```sh
# First 600 recorded frames of all 13 upstream ALTTP chapters.
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results> --suite matching --pristine-upstream <pinned-upstream-checkout>
# Entire chapter 1; omit --chapter to run all complete chapters.
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results> --suite matching --pristine-upstream <pinned-upstream-checkout> --chapter 1 --matching-frames 0
```

The matching suite obtains the 13 existing saves/ref recordings from the
pinned upstream Git object, validates their headers, and hashes their
contents. It uses the original SaveLoadSlot(kSaveLoad_Replay, ...) and
ZeldaRunFrame path in both separately compiled engines. The headless
adapter initializes the reference CPU to the standard ALTTP main-loop
boundary $00:8034 after loading a non-reset chapter's base snapshot.
Without this, a freshly initialized headless upstream emulator starts
from reset and overwrites the loaded state (observed chapter 2 failure).
This is explicit common-fixture initialization, not reference output
synchronization after matching begins. Chapter 1 uses the existing reset
path. StateRecorder's existing recorded host-input patches and ALTTP
scheduler synchronization are retained; they are not original ROM outputs.
The upstream ALTTP ROM adaptations and normalization remain in effect.

A frame only counts if the callback actually completed its pre/post
matching; feature-based bypass, premature replay termination, a mismatch
or an incomplete sequence fails. The existing comparator checks normalized
WRAM, SRAM and VRAM. The additional chapter trace compares frame count,
observed reference PC, module/submodule and native WRAM digest against
fresh upstream. It is not full raw-memory, CGRAM/OAM, pixel or audio parity.
Do not generalize ALTTP's ROM patch set to original AST.

### Private release verification

```sh
python3 tests/ast/run_release_verify.py <private-corpus> <private-results> --pristine-upstream <pinned-upstream-checkout> --jobs 4
```

The default runs the mandatory full gate with fresh pristine controls,
then all 13 upstream matching chapter prefixes, then the restored AST host
matching suite. All three must pass before the release report can pass. Add `--complete-chapters` for entire upstream
chapter recordings (much longer). Add `--extended` to subsequently execute
the complete historical registry, reference emulator, restored controls,
data audits and both replay scenarios. Lifetime, perturbation and mutation
experiments remain explicitly optional. Each stage has separate private
logs/results; incomplete or failed stages cannot produce a successful
release report. Source and test fingerprints are checked between compiled
stages, not a guarantee against concurrent file edits; run on an isolated
checkout. The audit stage is ROM-only. The full gate remains the required
minimum integration check for every track.

### Direction for original AST

The existing engine's EmuInitializeAstReference currently accepts restored
4 MiB ROMs, not the authoritative raw original broadcasts. Do not present
its restored startup attachment as original AST matching. The next shared
engine work should coordinate original-ROM reference initialization,
supplemental PSRAM provenance and logical scheduling with A/C/D, then route
supported original frames through the existing CPU infrastructure and
native dispatcher. Preserve independent advancement and use original
reference behavior, not restored executable convenience changes.

## Restored AST host matching and upstream input codec (E12)

Original Japanese SoundLink ROMs are authoritative for original AST;
the corresponding restoration ROM is authoritative for restoration
behavior. Restoration is a separate supported game version, not just
supplemental data. ALTTP, original AST and restored AST share the native
engine and verification infrastructure. Intentional version differences
must not be normalized into each other.

```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results> --suite restored-matching
```

This verifies the four pinned restored ROMs through ZeldaRunFrame and
the existing EmuRunFrameWithCompare callback. EmuStartAstFrameMatching
checks an exact common initial WRAM/SRAM/VRAM/CGRAM/OAM snapshot at the
normal restored wait PC $80:8088 with empty stack, matching configured
restoration week, and no pending presentation. It copies no game state,
registers no emulator-memory or whole-state sync callback, and refuses
repeat attachment during a host matching session. The reference and
native execution paths advance separately. The existing restored intro
scratch policy is unchanged; all other compared bytes must match. A
partial presentation boundary or mismatch aborts the host matcher
without incrementing its matched-frame counter or retrying.

The legacy explicit EmuAttachAstComparison development seed is retained.
For the two current test fixtures (one pre-logo frame, four post-logo
frames), each fresh process first runs the restored reference to the
selected fixture boundary and explicitly seeds the native fixture once.
No copies/reattachment occur after matching starts. These are two
separate bounded segments, not continuous native boot through the logo.
The post-logo reference-only preparation is reported as such.

AST host dispatch now avoids ALTTP-only APUI00/feature/bug-fix WRAM
patches and polyhedral scheduling. A registered matching callback is
never bypassed by ALTTP feature flags; unregistered AST execution follows
the native frame path, subject to its existing startup guards.
The existing StateRecorder input-command codec is reused directly by
ZeldaAstGetInputRecording and ZeldaAstStartInputReplay. The input stream
is copied as data, not interpreted as a game snapshot. Replay starts
only from a caller-recreated fresh fixture; host memory-patch commands,
malformed variable-length delays and events beyond the declared frame
count are rejected. AST snapshot save slots remain unsupported and are
explicitly rejected. No new persistent save-state format is introduced.

Nonzero input exposed an omitted joypad-byte store in the restoration
handler at $80:8459, independently checked in all four pinned restoration
ROMs. The native NMI handler now writes $7E:0000/$0001 from its own
controller input for configured restoration campaigns only. Original
AST and ALTTP input paths are unchanged. The pinned restored ROM debug
second-controller flag is zero; this does not implement debug controller
behavior or all possible restoration revisions.

Coverage: all four weeks, pre-logo 1 frame and post-logo 4 frames per
week, twice with zero input, once recording nonzero input and once
replaying it in a new process. Each frame invokes the actual shared
matcher and checks the known scratch count and five regions; record/replay
also compares per-frame native region digests and controller bytes.
The probe tests initial mismatch rejection without copying the differing
byte, three malformed input-stream cases, and two fail-closed negative
controls per fixture: high WRAM corruption and the next unsupported
presentation boundary ($A8:8000 or $A4:8371). All 16 negative controls
must abort at the expected matcher PC/status; the preceding matched
frames are still required. The runner records eight unique fixtures,
20 zero-input matched frames and 20 nonzero-input replay frames, with
repeat/record runs additional. No expanded comparison masks.
The release command runs this suite as its third required stage.

The API is bounded restoration matching, not independent cold startup,
full restoration gameplay, pixel/audio/timing parity or original
broadcast attachment. Track D owns independent reset/presentation
integration, Track C owns broadcast/audio; review shared host and NMI
changes with them before integration.

## Bounded native restoration presentation (E13)

```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results> --suite restored-presentation --jobs 4
```

The restoration's first logo ($A8:8000–8138) and save-screen fade
($A4:8371–8398) now have native presentation-step implementations.
The first logo extracts its tile, map and palette blocks from the
validated restoration ROM, writes them using the existing PPU interface,
reveals at brightness 15, and holds for 192 completed beam-poll pairs.
The save-screen fade issues the original $0B audio-port command and
advances brightness from 0 to 15. Common mode-1 setup is shared with the
existing save-screen preparation. ROM code signatures validate the
specific restoration paths; original AST configuration is unchanged.
The functions reject wrong profiles, wrong pending presentation state,
and attempts to advance beyond their supported boundary.

The reference-only step helpers reuse the shared CPU/DMA/APU execution
loop, stop at explicit semantic PCs and verify the original loop count.
They cannot advance during an attached host matching session. The native
presentation steps do not run game logic, NMI, clock ticks or reference
instructions. They are not yet scheduled by the ordinary host dispatcher;
that integration and physical timing remain to be implemented. The
existing host matcher still fails closed on an unsupported presentation.

Eight separate fixtures cover all four restored episodes. Each uses a
single explicit initial attachment, then the existing comparator through
the relevant pre-presentation frame(s) and partial entry boundary. No
reference output is copied afterward. The save-fade fixture separately
uses reference-only title preparation before its initial attachment;
it is not a continuation of the first-logo fixture. 776 logo checkpoints
(4 x 194) and 64 fade checkpoints (4 x 16) compare exact VRAM, CGRAM,
OAM and SRAM, display brightness/blanking, PPU access state, screen
enables and active layer state. Native WRAM remains unchanged in both
segments; reference WRAM changes only at six stack offsets $01F7–01FC
during logo setup, and remains unchanged during save fade. The raw WRAM
differences are retained: logo 10 (8 stack), save fade 23 (8 stack)
for week 1 or 26 (10 stack) in weeks 2–4. Save fade inherits a BG3
tile-base difference (native $7000, reference $0000) from earlier
save-screen setup; both inactive BG3/BG4 bases must remain unchanged,
not be treated as newly equal. The actual native audio call is observed
through a link wrapper and the reference APU input byte is checked;
this is command parity, not audio synthesis parity.

These 840 checkpoints are bounded presentation comparisons, not matched
gameplay frames, independent boot, rendered-pixel parity or physical
display timing. No existing matcher masks were changed. The remaining
title sequence starts at $C1:F000 after the first logo; the save menu
begins after $A4:8398. Both remain unsupported. The default three-stage
release gate remains unchanged and passes; this new suite is optional
until continuous presentation dispatch is supported.

## Restoration title graphics continuation (E14)

The existing restored-presentation suite now continues directly from
the final first-logo poll at $A8:8138 to the title routine at $C1:F000,
without another attachment. Three native steps reset and configure the
PPU for mode 3 ($C1:F125), upload the $C1:E100 tilemap (3072 bytes) and
$C1:EA00 palette (512 bytes; $C1:F16B), then upload the $C0:8000 graphics
block (32768 bytes; $C1:F190). Data is extracted from the selected
restoration ROM after operand-signature checks. The PPU implementation
handles VRAM wrap at the map's $8000 word address. No new renderer,
emulator or embedded asset data is introduced.

All four episodes pass exact VRAM/CGRAM/OAM/SRAM comparison, the existing
PPU field checks and additional object, window, mosaic, mode-7 matrix and
color-math field checks. Native WRAM is unchanged; the reference's changes
relative to the end of the logo are confined to its stack. The ten existing
raw differences (eight stack bytes) remain at every title checkpoint.
No existing matcher masks are changed. New tests reject premature title
steps, extra calls, missing or reordered title checkpoints and altered
raw difference counts or forced-blank state. Eight fixtures now produce
852 checkpoints (12 new title graphics checkpoints). These are still
bounded presentation steps, not matched logical gameplay frames or a
claim about physical display timing.

The next boundary is the title SPC upload ($C1:F190 onward). Its call
to $80:8971 loads the encoded bank at $9B:8000 (12759 bytes); the later
alternate path calls $80:895F for $9A:9EFC (13378 bytes). Both encoded
streams were independently found byte-identical across the four original
SoundLink and four restored ROMs. This is an opportunity to reuse Track C's
shared SPC bank implementation, not evidence of audio parity. The title
audio, display reveal, input-dependent progression, further presentation
and save-screen entry remain unported in this continuation. The separate
save-fade fixture still uses the previously documented reference-only
preparation. Ordinary host scheduling and original reset integration
remain outstanding. The presentation suite is optional and the three-stage
release gate is unchanged.

## First two interactive restoration title pages (E15)

```sh
python3 tests/ast/run_overworld_compare.py <private-corpus> <private-results> --suite restored-title-pages --jobs 4
```

The first two Mode 3 title pages ($C1:F000 and $C3:F000) share
native graphics setup, map/palette and 32 KiB upload, a further
24 KiB upload at the live VRAM pointer, reveal 1..15, up to 48
controller polls, fade 15..1, and skip/timeout progression. The
original mask $F0F0 maps to $0F0F in ZeldaRunFrame's input bitfield.
Directions do not skip; an accepted button on poll 48 takes
precedence over timeout. Native code owns the two-byte skip flag at
$7F:FFF0 and clears it after the common bank reload. ROM-derived
graphics are extracted only from the selected restoration ROM.
A second timeout is an unsupported third-page boundary. No host
scheduler or additional pages are implemented here.

The probe starts from the same explicit intro fixture as E14 and
executes the native first logo before both pages, with no further
state attachment. It observes real reference opcode entries using
the existing CPU/reference frame loop. Each fixture uses independent
host input, checking the reference auto-read bits. The 16 policies
per episode cover early skip, timeout then skip, held direction,
last-poll skip, and each individual controller bit. At 7,544 title
checkpoints (88 pages, 1,464 polls) it compares VRAM, CGRAM, OAM,
SRAM, tested PPU fields and the native skip flag. Native WRAM outside
that flag is unchanged; raw WRAM differences (10..17) are reported,
not normalized or asserted equal. The probe stops at $A8:8690 before
executing the next intro opcode.

**Audio boundary:** the two SPC transfers execute on the reference
side only. The native AfterAudio APIs require a caller to complete
the common SPC transfer; the test invokes them at explicit reference
completion boundaries solely to compare graphics and input semantics.
There are 128 such reference-only checkpoints. Native audio commands,
transfer timing and associated WRAM changes are not implemented or
verified. This is not a continuous fully matched native startup, nor
physical display timing or additional matched gameplay frames. Normal
host dispatch must still stop rather than silently skip these boundaries.
Reuse Track C's common audio bank implementation.

The integrated probe passed all 64 cases, and its Python execute
and ordered checkpoint validator passed a fresh repeat, with eight
new ROM-free unit tests. A native-only widened input mask ($0F0F to
$0FFF) was rejected by actual flag comparison on the first direction
poll. The recovered AST83 mandatory underlying gate (with E11 strict
ALTTP callback instrumentation) passed all 13,723 frames, 1,296 exits,
28 prefixes and ten regression traces; the four CSVs equal E14
byte-for-byte. The local E14 engine was reconstructed from the
pinned upstream and AST83 patch archive, then the five E14 source
blobs were recovered and checked against Git. The current complete
release wrapper and its fresh pristine/chapter controls were not
rerun in E15; the newly registered common CLI entry point has not
been executed end-to-end. Re-run those on the actual combined
checkout before integration.

## Integrated AST84 map construction

The mandatory full gate now also compiles the original_overworld_map_probe
and runs all 422 ordered map-construction, tilemap and VRAM upload cases per
episode (1,688 total). The base suite remains ALTTP-only. Release verification
requires map_cases=1688 alongside the previous counts. All prior comparisons,
strict matching callbacks and control traces are retained. This is isolated
map construction, not continuous overworld dispatch. See
[AST84 notes](../../docs/ast/AST84-NOTES.md) for the reference boundaries and
fixture scope.

## Integrated AST85 world loading

The mandatory full gate expands the AST84 map probe from 422 to 2,562
ordered cases per original episode (10,248 total): 8,560 new screen,
ambient-overlay and upload/chain cases, with the original 1,688 retained.
The release validator requires map_cases=10248. See
[AST85 notes](../../docs/ast/AST85-NOTES.md). The previously described
AST84 count is historical. No comparison exclusions or ALTTP coverage
are changed.

## Integrated AST86 event overlays and spotlight

The mandatory map gate now requires 8,082 ordered stage records per
original episode, 32,328 total (22,080 new). The original AST84 and AST85
cases are retained. The release verifier requires map_cases=32328;
earlier counts are historical. See [AST86 notes](../../docs/ast/AST86-NOTES.md).
No changes to existing masks or ALTTP coverage.

## Integrated AST87 passive collision attributes

The full gate now also checks 201,504 passive fine/coarse collision lookups
in the original four episodes and US ALTTP (40,960 per original, 37,664 US).
The base suite retains the US collision cases; the full release validator
requires collision_cases=201504 in addition to map_cases=32328 and all
prior counts. Fixture order, episode, operation, layout and case counts
are checked; the probe compares the actual accumulator, WRAM outside its
two-byte lookup temporary, and unchanged SRAM/PPU memory. This is passive
collision lookup verification, not continuous overworld movement.
See [AST87 notes](../../docs/ast/AST87-NOTES.md).

## Integrated AST88 incremental overworld scrolling

The full mandatory gate also requires 64,032 stripe construction and
upload comparisons (16,008 per original episode). The validator checks
stage counts, episode identity, unique stage/screen/fixture records,
and all existing comparison fields. Prior map and collision suites
remain mandatory, with map_cases=32328 and collision_cases=201504;
the release validator additionally requires scroll_cases=64032.
See [AST88 notes](../../docs/ast/AST88-NOTES.md).
These are routine/chain tests, not player-driven full-frame parity.

## Check evidence against a merge candidate (Track E)

After committing the candidate and running the mandatory full gate, check the private results against the exact candidate commit:

```sh
python3 tests/ast/verify_gate_report.py /path/to/private/results --candidate HEAD
python3 -m unittest discover -s tests/ast -p test_verify_gate_report.py
```

The checker reads Git blobs from the specified commit, not the index or the working tree. It rejects stale or dirty-input fingerprints, incomplete or focused runs, wrong ROM manifests, reduced case counts, missing strict matching metadata, and altered raw compatibility traces. It intentionally fails closed if the full gate contract changes; update the checker and its tests alongside such changes. Results stay private. This is a consistency check, not an attestation, a fresh differential run, or permission to merge without the mandatory gate. It does not replay or independently validate every differential comparison row.

### Full gate from an authenticated source export

When Git transport is unavailable in an agent environment, the documented
equivalent of the mandatory full gate is:

```sh
python3 tests/ast/run_export_gate.py PRIVATE_CORPUS PRIVATE_RESULTS CANDIDATE_MANIFEST.json
```

The normal checkout command remains supported. Both entrypoints use the
same `full_gate_cases.py` comparison and validation code. The export runner
also supports `--suite base`, `--jobs N`, and `--pristine-upstream PATH`.
The base-only selection is diagnostic, not the mandatory full gate.

Recover the five source directories (`assets`, `other`, `snes`, `src`,
`third_party`) and the thirteen mandatory test files listed by
`run_export_gate.TEST_FILES`, retaining their repository-relative paths.
The JSON manifest is **obtained from independently queried Git metadata for
the exact candidate**, not constructed by hashing an arbitrary local export:

- `commit`: candidate's full commit SHA.
- `tree`: root tree SHA returned for that commit.
- `source_trees`: map of the five directory names to their Git tree SHAs.
- `files`: map of repository-relative paths to Git blob SHAs, including
  every file under the five source directories and every mandatory test.
- `executables`: list of those paths whose Git mode is 100755 (omit or use
  an empty list if none). Regular modes 100644 and 100755 are supported;
  do not export symlinks or submodules as regular files.

Use Git's commit/tree objects or the repository connector's Git commit and
recursive tree metadata; reject a truncated listing. A verified previous
source snapshot can be reused when its directory tree hashes match the new
candidate, retrieving changed blobs as needed. The runner reconstructs
all five engine trees and verifies every blob before copying only the
authenticated paths into a private temporary build. Optional test modules,
untracked files and generated assets are not inputs. The same strict
snesrev instrumentation, ROM hashes, compile flags, probe link wrappers,
fixture identities, row counts, comparison fields and retained hashes apply.

Reports mark `source_kind: verified-export` and
`test_files_scope: mandatory-inputs`, distinguish the declared commit from a
local checkout HEAD, and retain the manifest and raw outputs privately.
Before merging, independently bind these identities to the exact candidate
using `verify_gate_report.py --repo CHECKOUT --candidate COMMIT` when a Git
checkout is available; otherwise cross-check the manifest and report
against a fresh authoritative Git tree query. A self-generated manifest
or a claimed source HEAD alone is not candidate verification. An export
run is not a substitute for track-specific tests. Keep both entrypoints
in sync when adding mandatory build inputs or coverage; add the new
comparison to the shared module and update the evidence checker.

ROM-free controls:
```sh
python3 -m unittest discover -s tests/ast -p 'test_export_gate.py'
```

### Player OAM parity after #86

The mandatory full gate now requires zero `player_oam_scratch` differences at all 13,723 original room-exit logical frames and 28 property prefixes, in addition to every existing comparison. The original probe still emits the separate diagnostic count for WRAM $74/$75; it is no longer an allowed discrepancy in the full gate. Other historical probes and their masks remain unchanged until individually revalidated. This is not a claim of complete player rendering parity or physical video output.

### Historical AST89–98 coverage reconciliation

The current mandatory gate retains the original world route, movement, transition,
entrance and room round-trip comparisons from the earlier stacked reviews, using
the reconciled shared probes. Historical notes, source and review records remain
available in PRs [#23](https://github.com/s-ilent/zelda3ast/pull/23),
[#26](https://github.com/s-ilent/zelda3ast/pull/26),
[#29](https://github.com/s-ilent/zelda3ast/pull/29),
[#31](https://github.com/s-ilent/zelda3ast/pull/31),
[#36](https://github.com/s-ilent/zelda3ast/pull/36),
[#41](https://github.com/s-ilent/zelda3ast/pull/41),
[#47](https://github.com/s-ilent/zelda3ast/pull/47),
and [#49](https://github.com/s-ilent/zelda3ast/pull/49).
The direct AST89 opening-stage checks are separately required, not inferred
from successful full loading frames: five boundaries per seven identities
per four original episodes, 140 total. The existing loading-reconcile probe
has a `direct-opening` mode; after an independently advanced natural room exit,
it compares original SPC transfer, overlay construction, overlay upload,
screen setup and screen upload boundaries, including the exact 45-byte
SPC payload. No reference-state copy or new exclusions. All existing mandatory
checks remain required, including zero player OAM scratch differences.
Both full entrypoints execute the new four processes through `track_a_gate.py`;
the aggregate report is `original-overworld-opening-stages.csv`.

## Mandatory starting-room sword regression

The full checkout and verified-export gates now also execute the original
starting-room sword regression from #113 using the existing room/property
probe executable (no additional engine compilation). All four original
weeks, seven identities and three sword levels are required: 84 fixtures,
45,201 logical frames and 364,644,060 reference CPU steps. The original
two-swing, sparkle, natural-exit and memory checks remain; ordered fixture
and frame identities, positive step counts and final free-frame summaries
are also checked. The reference returns at $80:8088; these are synthetic
startup fixtures with logical NMI, not independent reset or physical parity.

The evidence checker and release wrapper require the additional
`sword_fixtures=84`, `sword_frames=45201` counts and all 12 execution labels.
The existing ALTTP-only base selection and all previous full checks are
unchanged. Private aggregate outputs are
`starting-room-sword-frames.csv` and `starting-room-sword-summary.csv`;
the standalone `run_starting_room_sword_compare.py` command remains available
and now uses the same validator.

## Parallel mandatory world probes

The full checkout and authenticated-export gates execute the 68 independent
Track A world-route probe processes with a bounded worker pool (default 2).
All per-process ROM and asset inputs are unchanged and read-only. Each
process has its own native/reference state and private working directory.
The original validators, exact command arguments, timeout limits, required
case labels, aggregate counts and comparison fields are retained. Only
the subprocess executions overlap; raw output recording, comparison
validation and aggregate CSV assembly follow the original serial order.
There is no pass on an incomplete batch. A failing or timed-out process
is reported in fixture order; speculative later results are not validated
or presented as passes. Pending work is cancelled and active workers
drained before temporary inputs are removed.

```sh
python3 tests/ast/run_overworld_compare.py PRIVATE_CORPUS PRIVATE_RESULTS --probe-jobs 4
python3 tests/ast/run_export_gate.py PRIVATE_CORPUS PRIVATE_RESULTS MANIFEST.json --probe-jobs 4
python3 tests/ast/run_release_verify.py PRIVATE_CORPUS PRIVATE_RESULTS --pristine-upstream UPSTREAM_CHECKOUT --probe-jobs 4
```

Use `--probe-jobs 1` for serial diagnosis, or a higher positive value
within the available CPU/memory budget. `--jobs` continues to control
compilation separately. Other probe families and focused suites are
unchanged; this is not a reduced or cached merge gate. Reports retain
`probe_jobs` and actual process wall times (which can overlap; do not sum
them as elapsed time). Run ROM-free scheduler controls with
`python3 -m unittest discover -s tests/ast -p test_ordered_capture.py`.

## Active Buzzblob differential gate (#119)

The full gate includes four additional original-ROM probe processes for the
active Buzzblob dispatcher: 65,536 active movement cases, 16,384 hit-timer
cases, 262,144 combat cases and 131,072 recoil cases. All four original
weeks, every sprite slot and every recoil timer byte are required, with
ordered fixture identity and existing memory comparisons retained. These
bring the parallel world batch to 40 processes before AST108. Base ALTTP and the separate
starting-room sword gate retain all prior coverage.

## AST108 integrated weather and ledge routes

Mandatory world verification adds the continuous weather routes, full north-edge crossing, original witch idle and boundary fixtures, and diagonal ledge hop/landing plus the extended crossing. The shared runner retains all prior counts and the sword gate. The world batch now has 54 processes; full gate has 98 processes. All original references remain independent. See #124 and #126 for fixture boundaries and restrictions.

## AST109–110 integrated exploration and crab comparisons

The full gate now requires 112 processes (68 parallel world tasks), preserving all 98 previous cases. Additional checks cover 65,536 OAM preparation/removal calls, 65,536 active crab dispatcher calls and 32,768 palette row operations, as well as the existing seven Week 1 initial edge identities advanced through separate 1,100- and 2,200-frame continuous controller routes. The new 6,475 and 7,700 incremental frame records require matching compared memory, ordered movement and route transitions. Earlier crossing and sword coverage remains mandatory. No additional comparison exclusions; no unrestricted traversal or physical timing claim.


### Verify authenticated-export evidence without a Git clone

When direct Git access is unavailable, use the same evidence checks against
a source export and a separately acquired Git object manifest:

```sh
python3 tests/ast/verify_gate_report.py /path/to/private/results \
    --repo /path/to/source-export \
    --export-manifest /path/to/authenticated-source-manifest.json \
    --candidate <exact-40-character-commit-id>
```

The manifest must be derived from the candidate's Git object metadata through
an independent trusted source, not taken from the results being checked.
The verifier recomputes all required source/test blob fingerprints and five
engine directory tree IDs; requires exact manifest, candidate, ROM identities,
case labels, comparison counts and successful process statuses; and hashes
the actual retained compatibility traces (including pristine traces when
present). It does not execute the ROMs or establish independent emulator
agreement by itself. The full mandatory gate must still have been executed.

ROM-free negative controls:
```sh
python3 -m unittest discover -s tests/ast -p test_export_report.py
```


### Replay mandatory evidence validators

After a completed authenticated-export gate, replay every mandatory
validator against its original captured stdout/stderr:

```sh
python3 tests/ast/replay_gate_evidence.py /path/to/private/results \
    /path/to/independently-authenticated-manifest.json \
    /path/to/private/corpus --candidate <exact-commit-id>
```

Run from the exact source export used for the original report. The replay
authenticates source and report using verify_gate_report.py, consumes
captured outputs in their recorded order, reruns the same full-gate
comparison/count/fixture/trace validators, and regenerates aggregate CSVs
in a temporary directory. Each aggregate must be byte-identical; missing
or unexpected CSVs, missing captures, reordered cases and divergences
fail closed. The private corpus is used to recheck restored ROM identity.

No native or reference process is launched and no new verification report
is written. Replay cannot establish independent ROM execution, replace the
mandatory gate, or authenticate intentionally fabricated matching
observations. It is a consistency and transport check for private evidence.

```sh
python3 -m unittest discover -s tests/ast -p test_replay_gate_evidence.py
```


### Complete original four-quadrant map directory coverage

The mandatory map probe covers all valid linear directory origins for the
four entries at offsets 0, 1, 8 and 9 (origins 0–54). The six previously
excluded east-edge origins add 300 stage comparisons per original episode,
for 8,382 per episode and 33,528 total. All 32,328 earlier fixture identities
remain required. The validator checks exact ordered identities, zero
differences in the existing memory regions and positive reference step
counts. No comparison exclusions change.

The focused rental roundtrip runner now links the same permanent map
probe directly; it no longer rewrites map-probe source to exercise these
origins. The report verifier requires the expanded map count. To verify
historical evidence, use the verifier from the exact historical candidate.
