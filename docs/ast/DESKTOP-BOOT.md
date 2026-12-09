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

## Integration candidate (D27)

Reconcile D25 with integrated AST96/SPC master `79510f1`. Keep master audio and player OAM implementations verbatim. The existing ordinary dungeon loader and boot prefix share one room/actor loader, split only at the synchronous SPC call. Preserve the world dispatcher, existing ending actors, and all current mandatory test coverage. Replace the old starting-room and specific-dialogue guards with D24's operation/state checks. The inherited guards for unsupported player operations are still bounded; coordinate further changes with the Track B integration. This branch intentionally excludes D26, pending real desktop execution. No new production save policy. This is a source reconciliation, not a verified merge: compile and execute the exact candidate with the current expanded private gate, the full independent reset/opening suite, and the real SDL executable before declaring it playable. No reference-state seeding or emulator fallback.

## D28 desktop integration

D27's real SDL build and render/input evidence supersede the historical
D25 unverified/muted-only status above. Reconcile with master 3ae26ee,
retaining the general dungeon dispatcher, event actors, SPC and OAM code,
and share the single movement helper with ending actors. AST previews now
respect EnableAudio, queue native APU state on each successful frame and
keep pacing enabled while audio is active. Still read-only; no D26 save
policy. The complete SDK-independent verification route, private kit names,
commands and measured SDL video/input/audio results are documented in
[SDL runtime verification](SDL-RUNTIME-VERIFICATION.md). The native
original differential and current combined gates remain mandatory.

## D32: explicit cartridge SRAM persistence (PR #93 reconciliation)

On the integrated native desktop boot from #103, `--opening-preview --modem offline`
remains read-only unless the caller explicitly supplies `--save-out FILE`.
Use `--fresh --save-out NEWFILE` for a fresh session, or
`--sram INPUT --save-out INPUT` to explicitly update the exact loaded path.
A different output must not already exist; `--sram INPUT --save-out NEWFILE`
can preserve the previous episode image when carrying forward. The boot check
never writes. No implicit save naming, save directory, ALTTP save-state
operations, new UI or broadcast policy. The host persists only valid cartridge
SRAM produced by native game routines, never repairs a checksum or copies
working WRAM. Atomic replacement uses the existing storage implementation;
sequential conflicting modifications are rejected on changed checkpoints.
Single-writer contract, not concurrent-writer locking.

Linux desktop persistence test (run from repository root, using real SDL2):
```sh
cc -std=gnu11 -O2 -shared -fPIC -I. $(sdl2-config --cflags) \
  tests/ast/desktop_save_probe.c -ldl -o /tmp/ast-save-observer.so
python3 tests/ast/run_desktop_save.py /path/to/zelda3 \
  /tmp/ast-save-observer.so PRIVATE_CORPUS PRIVATE_ASSET_PACK
```
Use a desktop linked with `-rdynamic` so the observer can read native SRAM.
The observer forwards real SDL calls and queues SDL_QUIT after 32 presented
frames. It only reads native memory; no reference state is injected. The
runner uses separate temporary saves and validates authenticated original and
supplemental ROM revisions. The runtime-only verification kit documented
above also builds the observer against the installed SDL runtime.

Reconciliation tested with SDL2 2.32.4, software/dummy video: 56 fresh,
56 same-path reload, 56 read-only reload, 56 existing-output rejection,
56 boot-check-output rejection and 42 next-episode carry runs (322 process
executions). The 154 writing runs matched the native cartridge image exactly;
the 56 read-only reloads preserved the input and carry preserved the source.
No temporary files remained. These tests cover initialization and disk I/O,
not unrestricted gameplay or terminal in-game save triggers. Windows and
physical display/audio are untested here. The exact pre-change master
1c0f610 passed its verified-export full private gate (98 executions).
The full candidate gate remains required before merging this PR.
