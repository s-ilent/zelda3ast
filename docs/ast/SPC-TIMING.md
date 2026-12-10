# Original SPC timing and PCM verification

The original Japanese ROM remains authoritative. The existing snesrev native
SPC player and DSP renderer remain the production path; no runtime SPC700
interpreter, replacement audio engine or SoundLink recording is introduced here.

## Reproduce privately

Run from the repository root using the authenticated private AST-PC-Corpus.zip:

    python3 tests/ast/run_spc_bank_sequence_compare.py PRIVATE_CORPUS
    python3 tests/ast/run_spc_pcm_compare.py PRIVATE_CORPUS
    python3 tests/ast/run_spc_music_compare.py PRIVATE_CORPUS

All four original revisions are checked against tests/ast/input-hashes.json.
The existing startup, transfer, command and mandatory overworld runners remain
required regression checks. No PCM, bank data or ROM payload is committed.

## Separate three kinds of comparison

* Consecutive bank sequence: independently initialize native and original driver
  state from ROM-backed data, then run five 512-iteration playback phases and
  actual $82:9BFC CPU/APU handshakes between them. The reference CPU returns to
  synthetic $82:8000; SPC loops return to $0873. The original's short outdoor
  transfer does not restore the startup song table. Use populated song IDs in
  the currently installed bank. Cover 3 synthetic bus cadences and 4 activity
  fixtures per ROM; repeated same-bank and $FF no-transfer routes included.
  The native synchronous call is placed at the original command boundary;
  actual host call timing and the duration of the serial upload are not modeled.
  Both sides render 64 DSP samples per logical iteration, with no DSP time
  elapsed inside the transfer. The reference executes all actual SPC opcodes.
  No snapshots are copied between the two systems.
* Common-cadence PCM: start from independently initialized sequencers at the
  first timer-wait boundary ($0873). Startup or dungeon bank preinstalled;
  28 populated song/bank entries, two command fixtures, 64 output blocks of
  534 stereo sample frames. Native calls SpcPlayer_GenerateSamples; reference
  executes the original loop with one timer increment per 64 samples. Compare
  all signed 16-bit PCM values and DSP register mirrors. Both use the same
  snesrev DSP implementation, not two independent hardware models.
* Free-running reference: start at the same driver boundary but advance the
  reference via apu_cycle, allowing SPC instructions, timer counters and DSP
  samples to progress concurrently. Native retains its existing 64-sample
  cadence. Inputs change at the same output-block boundaries. Count sample
  differences, first audible sample offset and timer values read at $0873.
  These are characterization results, not an equality assertion or physical
  SNES measurement. No resampling, lag compensation or masking of differences.

## Results

All four original revisions give identical aggregate results. Across four ROMs:

- 48 consecutive sequences, 192 actual transfers, 384 no-transfer checks,
  125,340 compared logical iterations and 1,562,484 ordered DSP writes;
  16,043,520 matching interleaved PCM values (15,683,616 nonzero).
- 224 common-cadence sequences and 15,310,848 exactly matching interleaved PCM
  values (13,310,120 nonzero).
- 224 free-running sequences, 220 divergent; 13,317,928 of 15,310,848 PCM
  values differ. Among sequences audible on both sides, original minus native
  onset ranges from -34 to +650 stereo sample frames. These are not aligned
  perceptual error measurements.
- Original timer reads per ROM: 16,719 single-count reads and 4,523 multiple
  count reads, ranging from two through ten. The existing native player
  normally consumes one count every 64 sample frames. Actual driver workload
  and intra-loop DSP write timing therefore both need investigation before
  claiming cycle-accurate PCM. Do not tune a global delay to one song.
- Existing music probe now also covers all 15 nonzero timer counter values
  through deterministic batched inputs: 344,064 extra loop comparisons and
  5,109,480 ordered DSP writes, all matching. Single-count coverage retained.

The only production change here extracts the existing accumulator logic into
Spc_Loop_AdvanceTimers, reused by the normal loop and the boundary probe. It
changes no host timing policy. The current native synthesis is validated at
common cadence; exact free-running waveform equality is not established.

## Next integration boundary

Track D owns host reset/save and real device timing. Do not change ALTTP's
native timing policy, infer SoundLink packet timing from audio sample offsets,
or serialize a new driver mode without coordination. Original-only timing
adaptation, if needed, should be based on measured instruction-workload and
write-boundary semantics and tested with original references, not a per-song
lookup table or emulation fallback. The original recording acquisition and
alignment remain a separate outstanding requirement.

## Original driver workload and timer phase

The free-running PCM probe now classifies completed original driver loops
by their executed branches: timer read at $0873, SFX accumulator carry at
$0883, music accumulator at $08B7, music tick at $08C2 or pan/sweep at $08D1,
and common DSP flush at $0844. It records cycle costs and DSP writes for
each phase, waiting cycles before the next nonzero timer read, and the
distribution of that next read. No interpreter is added to production;
the native synthesis and original reference remain independently advanced.

All four authenticated original ROMs produced byte-identical aggregate
reports, with the same 224 common-cadence and 224 free-running sequences
as above. Per-ROM results (multiply counts by four for corpus totals):

| Executed workload | Completed loops | Busy cycles min–max | >=2048 cycles | Next read >1 |
| --- | ---: | ---: | ---: | ---: |
| No SFX/music/pan branch | 1,344 | 404–539 | 0 | 0 |
| SFX only | 336 | 765–1,789 | 0 | 0 |
| Music tick | 2,398 | 510–21,118 | 2,006 | 690 |
| SFX + music tick | 999 | 1,043–19,407 | 918 | 703 |
| Pan/sweep | 11,417 | 678–17,556 | 1,557 | 834 |
| SFX + pan/sweep | 4,692 | 1,039–17,904 | 2,826 | 2,296 |

Timer 0 target is 16 increments of 128 APU cycles, or 2,048 cycles
(64 DSP sample frames). Across all four ROMs, 84,744 completed iterations
have an independently observed following nonzero timer read; 224 final
in-flight iterations are excluded from workload statistics. Of those
completed iterations, 29,228 take at least one nominal timer period,
and 18,092 are followed by a multi-count read. The timer phase at the
prior read independently predicts all 84,744 following nonzero counts:
given the countdown and divider, the first new tick is at offset
countdown + (15 - divider) * 128 cycles. The read occurs before the
current APU cycle's timer increment; count increments within the
half-open interval from the prior read to the next read. Zero polling
reads consume no ticks. The probe asserts no wrap in these fixtures.

The longest measured music iteration spans 21,118 APU cycles (over ten
timer periods); the latest DSP write in that class occurs at offset
20,973. These timings are instruction-boundary measurements of the
existing APU emulator, not physical SPC700 bus traces. Existing exact PCM
and DSP-mirror assertions remain unchanged; free-running output still
differs and is not an equality test. No audio assets, raw driver code or
per-song delay tables are committed.

This rules out correcting the native 64-sample cadence by adding one
fixed delay or simply advancing the native loop on every timer overflow.
A timing-aware native implementation needs both a workload-dependent
cost model and ordered DSP/port access scheduling, including timer
phase across iterations and bank transfers. Preserve ALTTP's current
path. Coordinate any future production timing or save-state changes
with D/E; do not treat the observed aggregate min/max values as an
implementation specification.
