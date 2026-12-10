# Original SPC native timing model: fixed regions

This is an original-AST timing foundation, not an enabled replacement for
`SpcPlayer_GenerateSamples`. It does not change the production 64-sample
cadence, ALTTP, save state, bank-transfer policy or host audio pacing.

`src/ast_spc_timing.h` contains reusable pure native cycle-count components:

- Timer 0 increments every 2048 APU cycles (128 x 16); reads clear the
  modulo-16 counter. A zero read retries after eight cycles. The phase
  contract follows `apu_cycle`: read at instruction start, then tick.
  Overrun and wrap are modeled, not approximated by a saturated count.
- The $0844 footer takes 331, 354 or 466 cycles according to echo state.
  It yields exact ordered DSP-write offsets, including skipped slots,
  the short final loop branch and the feedback-register update.
- Entry prefixes and fixed SFX/music/pan dispatch overhead include calls,
  channel scans and echo maintenance. Stable port reads cost 53 or 55
  cycles including RTS, excluding CALL. Changing input between the two
  hardware reads can retry and is not modeled by this stable-input cost.

Run `python3 tests/ast/run_spc_timing_compare.py PRIVATE_CORPUS`. The probe
uses the existing original startup and dungeon-bank fixtures. It checks
all four authenticated ROMs, exact native/reference DSP traces, direct
footer and port inputs, and actual free-running timer-read pairs. The
full body duration in the free-running check is measured by the original
interpreter; the next wait, count and phase are predicted independently.
The dispatch check subtracts measured variable handler bodies to isolate
fixed native overhead. Neither check establishes a complete native
workload model. Times are instruction-start timestamps in the existing
APU reference, not cycle-exact physical SPC700 bus writes.

Next: model each variable handler body and its ordered DSP writes, then
compose the full native loop, test interleaved rendering across output
blocks and bank transfers, and agree on scheduler state persistence with
Track D. Do not fit per-song timing tables or introduce a runtime SPC
interpreter. Keep the common-cadence and pristine ALTTP controls.
