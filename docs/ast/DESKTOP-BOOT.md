# Desktop boot verification (Track D12)

This is an original-ROM read-only boot check, not playable AST. Keep the
production frame guard and the indoor SPC upload boundary intact.

## Private gates

Use the normal upstream build dependencies (SDL2 development headers/library,
`sdl2-config`, C compiler, make and Python dependencies). No ROMs, generated
assets, saves, private results or binaries belong in the public repository.

```
python3 tests/ast/run_overworld_compare.py PRIVATE_CORPUS PRIVATE_RESULTS
python3 tests/ast/run_reset_compare.py PRIVATE_CORPUS PRIVATE_RESULTS --desktop
```

`--desktop` builds the actual shared `zelda3` executable in the temporary
source staging directory using the repository Makefile. It runs the same 44
fresh/reload/carry host CLI cases and 13 rejection cases as the headless gate,
through `main.c` and the real SDL audio lock. No SDL stub is linked into that
executable. All original CPU/native differential probes still run separately.
Without `--desktop`, the host checks explicitly use the headless probe;
that is not desktop build evidence. Missing build prerequisites are a hard
failure in desktop mode, not a fallback. Do not run with Python `-O`.

This mode stops before the first required indoor SPC upload, never opens a
window or audio device, and must not modify an input save or generate a save
file. It does not demonstrate rendered pixels, PCM output, ALTTP desktop
window startup, or independent playable gameplay. Windows/MSVC needs a
separate actual build; registering source files in the project is not proof.

## SPC integration boundary

C's PR #34 validates the original driver startup routine `$80:894D` in
isolation. D's continuous original cartridge path stops at `$82:8392`, just
before `JSR $82:9BFC`. The cold-reset probe checks that it has not entered
`$80:894D`, `$80:895F`, `$80:8971` or the upload core `$80:88D4` before that
boundary. This does not establish the pre-cartridge BS-X BIOS/APU state.
Do not place a synthetic CPU call or fake a loaded-bank flag to cross it.

In all four manifest-authenticated originals the indoor selection calls
`$80:8971` with a stream at `$9B:8000`: two blocks (11455 bytes to `$D000`,
1292 bytes to `$2B00`), zero-size terminator with entry `$0800`, 12759 bytes
including block headers and terminator. The four streams have identical
SHA-256 `0434d332844e945a1f5627ea3b58986199cd5ba4351a165de5f46fe78b6fcf8a`.
This is a structural read-only audit, not upload/driver or PCM parity.
C owns the real transfer and platform initialization contract; D owns
connecting it to the independently booted native runtime.

## Integration snapshot, not a merged candidate

At audit time master was `b19abac`, with D #7 `91ae2c7`, A #31 `946d533`,
B #33 `4e4d353`, C #34 `029ba0e`, E #6 `e152fd0`, and the architecture
rule #32 `a637eda`. Inspect live heads again before reconciliation.

- `src/misc.c`: D's shared pre-audio world-load prefix and original Week 4
  bed lookup must coexist with A/B's world and mechanic changes.
- `src/zelda_rtl.c`: retain D's boot wrappers/shared loop preparation,
  C's clock, event and audio configuration, B's mechanic configuration,
  and A's original dispatcher changes. Do not replace one branch wholesale.
- `zelda3.vcxproj` and `.filters`: union C's `ast_broadcast` and D's
  `ast_boot`, `ast_host`, `ast_rom`, `ast_save` registrations.
- A already includes C2's outdoor transfer history; reconcile the later
  C branch and B actor/ancilla changes, not duplicated copies.
- E and A both edit the common runner/docs; retain all prior coverage,
  and add the separate cold-reset/desktop and C suites. Apply the architecture
  rule; room-scoped fixture predicates are not a production design.

These are actual overlapping changed paths, not a claim that every path
has a textual merge conflict. Do not merge to master until the resulting
source, not each component in isolation, passes the private combined gate.

## Experimental desktop opening (D25; proposed, not verified)

The D24 integration candidate (#73) already compares fresh offline native reset
through ordinary controller-driven opening control in all four episodes. The
host previously stopped at the pre-SPC boundary even on that candidate. The
explicit offline service profile can now be selected with `--boot-check
--modem offline` (same required ROM, supplement, asset, identity, avatar and
fresh/read-only SRAM arguments). It stops at the first landing NMI after the
real native indoor SPC transfer. The existing idle and unavailable diagnostics
retain their pre-SPC contract.

For an experimental desktop session, replace `--boot-check` with
`--opening-preview` and explicitly select `--modem offline`. This enters the
existing SDL window, renderer, event loop and controller mappings, using one
independent NMI/main pair per host iteration. It starts at the first landing
NMI, not the reset presentation. It is muted, read-only and uses ordinary
256x224 geometry; ALTTP asset overrides, features, reset, replay, cheats and
save-state commands are disabled. No SRAM write or save-directory creation.
Existing unsupported-mechanic guards remain; this is not a general playable
campaign. No independent engine or emulator fallback.

`run_reset_compare.py` adds 56 offline CLI boots, two invalid preview argument
checks and (headless only) 56 controller-only opening adapter checks. These
new checks complement, not replace, the full offline original-ROM comparison
and the legacy/full merge gate. In `--desktop` mode the offline diagnostics
use the real executable, but the interactive preview is not automated. SDL
rendered pixels, HDMA effects, actual window/device initialization, timing and
continuous SPC/PCM remain unverified. Run the actual desktop build and private
combined gates before merging; do not advertise this draft as playable.

ROM-free host adapter contract (GNU-compatible linker; mock phase API only):

```sh
cc -std=c11 -Wall -Wextra -Wno-unused-parameter -Werror \\
  -ffunction-sections -fdata-sections -I. -iquote src \\
  tests/ast/ast_host_frame_test.c src/ast_host.c \\
  -Wl,--gc-sections -o /tmp/ast-host-frame-test
/tmp/ast-host-frame-test
```

This checks all 4,096 ordinary controller bit patterns, opposite-direction
filtering, wrong phases, seeded-runtime rejection and both failed phase calls.
It is deliberately not a ROM comparison or SDL build.

## Explicit cartridge SRAM output (D26; draft)

The opening preview remains read-only unless the caller explicitly supplies
`--save-out FILE`. This option is rejected for either kind of boot check.
A different output must be absent at launch; updating an existing file
requires the exact same path as `--sram FILE`. The input is never overwritten
implicitly. Selecting a later episode with a loaded earlier save permits
original native carry logic; the host does not edit episode or identity bytes.
A newly committed image must have the selected episode, identity and avatar.

After each successful native frame and at clean exit, the host may persist
the complete checksum-valid cartridge image. It never creates a save from
working WRAM or repairs a checksum. Unchanged images cause no disk writes.
An intermediate invalid image is skipped; an invalid image at clean exit
reports failure and retains the last valid disk save. Sequential external
changes, removal or appearance of the destination are rejected. A write or
durability error terminates the preview with nonzero status; a successful
replacement whose directory flush failed is reported distinctly. The
underlying API is single-writer, not an interprocess locking protocol.
No implicit file naming, directories or ALTTP save-state commands are added.

ROM-free POSIX storage contract test (independently constructed valid
cartridge-format fixtures, real disk I/O; no SDL or native boot claim):

```sh
mkdir -p /tmp/ast-save-session-empty
cc -std=c11 -Wall -Wextra -Werror -I. -iquote src \
  tests/ast/ast_save_session_test.c src/ast_save.c \
  -Wl,--wrap=rename,--wrap=fsync -o /tmp/ast-save-session-test
/tmp/ast-save-session-test /tmp/ast-save-session-empty
```

The test covers all 56 episode/identity/avatar combinations, carry, exact
readback including high SRAM, no-op writes, invalid destination, external
replacement/removal/appearance and pre/post-rename fsync failures. The host
frame-loop integration and Windows file-I/O implementation still require
actual desktop and private combined gates.

### Private original-save compatibility test

```sh
python3 tests/ast/run_save_original_compare.py PRIVATE_CORPUS
```

Authenticates all four original ROMs and independently executes the original
terminal-save routine from $9C:D18D through the WRAM jump $7F:C000 (no BIOS
continuation). Two controlled save fixtures per episode/identity/avatar,
56 disk sessions and 112 original commits. Four shutdown writes, return SP,
cartridge copy, checksum, identity fields and exact 16 KiB disk readback are
checked, including opaque high SRAM. The shared 65816 reference and host
storage are exercised; neither native gameplay nor native carry, physical
mapper behavior or the SDL host loop is tested by this probe. The original
ROM and temporary saves remain private and are deleted with the test directory.
