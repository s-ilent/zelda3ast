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
