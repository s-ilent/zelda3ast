# Windows development build and play

Ancient Stone Tablets uses the same `zelda3.exe`, SDL renderer, controls and
configuration as A Link to the Past. This is a development build with playable
integrated mechanics, **not yet a complete episode or public release**. The
original Japanese SoundLink ROM is the executable reference. The supplemental
ROM provides explicitly identified missing data, not replacement game code.

## 1. Build the application

Install Visual Studio 2022 (or its Build Tools), the Desktop development with
C++ workload and a Windows 10/11 SDK. Install Python 3.10 or newer for the
convenience launcher (and ALTTP asset extraction if needed). Clone this repository and open a
Developer Command Prompt in its root. Check out the development commit you
intend to run; do not mix binaries from different revisions.

Download the same [SDL2 2.28.2 Visual C++ SDK](https://github.com/libsdl-org/SDL/releases/download/release-2.28.2/SDL2-devel-2.28.2-VC.zip)
used by the existing upstream Windows instructions. Extract it to
`third_party\SDL2-2.28.2` so `include\SDL.h` and `lib\x64\SDL2.lib` are present.

```bat
build_windows.cmd
```

The command builds the existing `Zelda3.sln` `Debug|x64` configuration with an
explicit SDL SDK rather than restoring the old SDL 2.0.5 NuGet packages. It
keeps assertions enabled for development diagnostics. Output is
`bin\x64-Debug\zelda3.exe`, with the matching SDL2.dll next to it. If the SDK
is elsewhere, pass its directory: `build_windows.cmd "D:\SDKs\SDL2-2.28.2"`.
The build also checks that the MSVC project lists every shared `src/*.c` and
`snes/*.c` source exactly once, verifies the x64 executable and DLL headers,
and prints SHA-256 hashes of both outputs. The output SDL2.dll must exactly
match the selected SDK DLL. Run `python tools/ast/check_windows_build.py` for
the source-list check alone (no Windows toolchain or private inputs needed).
These checks do not establish that the executable runs or that gameplay passes.
No asset extraction, ROM download, or launch is hidden in the build command.
The Debug CRT is provided by Visual Studio; this is not a redistributable
public installer. The existing TCC/legacy MSVC and ALTTP paths are not removed.

## 2. Prepare private inputs once

Only the selected episode's original ROM and matching supplemental ROM are
required. The ALTTP asset pack is optional for original AST development play.
The complete research corpus and
other episodes are not runtime requirements. For maintainers who already
have the extracted corpus, the convenience launcher defaults to these names
in `ast-corpus\` (or the directory selected by `--data`):

- `BS Zelda no Densetsu - Inishie no Sekiban - Dai-N-wa (Japan) (SoundLink).bs`
  (1 MiB, N = 1–4)
- `BS Zelda - Kodai no Sekiban (Week N).sfc` (2 MiB)

For independently named files, specify `--rom` and `--supplement` directly:

```bat
python tools\ast\play.py --rom "D:\Games\AST\week1.bs" --supplement "D:\Games\AST\week1-data.sfc" --data "D:\Games\AST"
```

When `--rom` is supplied, the episode is inferred from its authenticated
payload identity; an explicitly selected episode must match. Inspect a file
without opening the game or touching saves:

```bat
bin\x64-Debug\zelda3.exe --rom-info "D:\Games\AST\week1.bs"
```

The native result is a source kind and episode number, e.g. `original 1`.
Known reconstruction and English restoration payloads (including their
512-byte copier headers) can be identified, but recognition does not enable
unsupported boot paths. Only headerless authenticated original + matching
supplement launches are currently supported.

`--data` also selects the parent directory for saves; explicit ROM paths can
be anywhere. No other episode files are opened or checked. The intended
public-release input is one supported ROM for the selected episode. The
current native loader still needs the separate supplemental data; original
SoundLink dumps lack required broadcast-delivered data.
Single-file launch support, including supported restoration revisions, needs
separate verified data-source work, not removal of ROM authentication.

Do not substitute a patched English executable or headered ROM. The native
loader checks the exact per-episode SHA-256 identities against the private
corpus contract and rejects a wrong revision, size or episode. No ALTTP ROM or
asset generation is needed for original AST startup. The verified routes include
all four openings, Week 1 sword acquisition and continuous episode carry;
other unfinished gameplay may stop at an unsupported base-asset access.
The optional explicit `--assets` argument retains the old authenticated
pack fallback for development comparison. For ALTTP play or that fallback,
generate the pack using the existing procedure:

```bat
python -m pip install -r requirements.txt
python assets\restool.py --extract-from-rom --rom "%CD%\ast-corpus\Legend of Zelda, The - A Link to the Past (U) [!].smc"
```

For the explicit AST fallback, `zelda3_assets.dat` must have SHA-256
`0fe2e4bd75d70f06fb9a74cd3a9cb336c838149b831b56e8792114a89292c793`.
Keep ROMs, generated assets, recordings and SRAM outside Git. The `ast-corpus`
folder is already ignored; do not commit private files from other paths either.
For now use paths representable by the Windows ANSI file APIs (ordinary ASCII
paths, including spaces, are fine). No ROM or audio files come with this build.

## 3. Play

From the repository root:

```bat
python tools\ast\play.py 1
```

Choose episode 1–4 by changing the number. Optional `--avatar 1` selects the
other hero; `--identity 1` through `--identity 7` selects the native identity.
The launcher runs the shared desktop with its existing `--opening-preview`
and `--modem offline` options and the normal `zelda3.ini`. The default
identity is 1 and avatar is 0. For a different executable, configuration or
optional legacy asset pack use `--exe`, `--config`, or `--assets`; use `--data` for a different
private input/save directory. There is no new configuration file format.

The original keyboard controls remain arrows, X (A), Z (B), S (X), A (Y),
Enter (Start), right Shift (Select), C (L), V (R). Controllers use the existing
SDL mapping. Shift+P pauses/resumes; Alt+Enter toggles fullscreen. The normal
`zelda3.ini` controls display, audio and mappings. Use `[Sound] EnableAudio=1`
for native SPC audio. ALTTP-only snapshots, cheats, reset and turbo are not
available in this experimental AST session.

### Saves and starting the next episode

The launcher explicitly requests native SRAM output at
`ast-corpus\saves\identity-1-avatar-0\week-1.sram` (adjusted for selection).
It creates a new save only when no selected save exists, or loads and updates
that exact save on subsequent launches. The engine writes only valid native
cartridge images at native commit boundaries; it does **not** snapshot your
current position, broadcast poll ordinal or arbitrary working RAM. Quit and
restart with the same command to load the last native cartridge save. Use
`--read-only` to play without creating or modifying a save.

When you intentionally want to begin episode 2 using episode 1's cartridge
save, run:

```bat
python tools\ast\play.py 2 --carry
```

The selected destination must not exist, and the prior episode save must
exist. The source remains untouched. This is explicit cartridge carry, not a
claim that the previous episode completed; native episode completion now
terminates the desktop session and flushes committed SRAM before printing
`AST episode completed.`. A successful ordinary quit is not that completion
signal. On a development build, do not treat an
opening-only save as a completed episode. Re-running `play.py 2` loads its own
existing save. Never delete an existing save to silence an error; use a
separate private corpus directory for a new session.

### SoundLink audio

The optional programme player reads private 16-bit PCM WAV or MSU-1 PCM.
Choose the correct episode recording and measured timing. Pass existing native
options after `--` (do not include `--` in the native command itself):

```bat
python tools\ast\play.py 1 -- --broadcast-audio "D:\Audio\week1.wav" --broadcast-kind japanese-recording --broadcast-map "D:\Audio\week1.map"
```

The English recreation uses `--broadcast-kind english-recreation`. For a
continuous file, replace `--broadcast-map FILE` with `--broadcast-offset-ms N`,
where N is the media position at broadcast minute six, measured from that
recording. See [SoundLink playback](SOUNDLINK-PLAYBACK.md) for the alignment
contract. Neither audio nor a packet schedule is inferred from the filename.
Native SPC and gameplay input still run. The original radio mute latch
suppresses only the external programme, without pausing its timeline. Missing
programme audio is not filled with invented audio. Real recording alignment remains private work.
For `--broadcast-packets FILE`, see [packet replay](BROADCAST-REPLAY.md).
Packet replay supports explicit native SRAM output; use `--read-only` if you
do not want to update the selected save. Do not label synthetic packets as
recovered historical data.

## 4. What to do if development gameplay stops

Start from a terminal, keep the output, and record the commit, episode,
avatar, identity, preceding action and last visible screen. The executable
fails closed for unimplemented operations. A nonzero exit is not episode
completion. Do not remove an assertion or use a patched executable to advance.
The launcher propagates the native exit status; the last valid cartridge save
is retained by the native save implementation. If a native assertion opens a
Windows debugger dialog, capture the function/line and stack before closing it.

The local Windows acceptance check is intentionally short: build x64, launch
an ordinary ALTTP window, launch AST episode 1, walk out of the starting room,
move, return, pause/resume, exit, reload the same SRAM, and exercise a controller
if available. Check that the native executable and matching SDL2.dll were built
and that the file was not modified by read-only launch. Use available authentic
or recreated programme audio only with measured timing. Record actual compiler,
SDK, SDL version, source commit, output hash and any failures. All private-ROM
full regression gates still run in the agent environment, not on the maintainer's
PC. Windows execution is not established merely by generating this procedure.

For private automated Linux SDL acceptance, pass `-` instead of the asset-pack
path to `tests/ast/run_desktop_save.py` and `tests/ast/run_desktop_routes.py`.
This omits `--assets` from every native invocation, including terminal carry.
The existing explicit pack-backed test commands are unchanged. With `--routes
--audio-samples 512 --pause-route`, add `--resume-stall` to delay the actual
SDL audio-device resume by 180 ms. The existing real-time pacing assertion
must still pass; the native AST host discards missed frame deadlines rather
than advancing the broadcast clock in a catch-up burst. The optional
warm-entrance differential dungeon replay also supports:

```sh
python3 tests/ast/run_basement_progression_compare.py PRIVATE_CORPUS PRIVATE_RESULTS --without-base-assets
```

It extracts only the original and supplemental Week 1 ROMs; its default
22,420 logical frames exercise earned keys, the large chest and basement lock
with no asset pack installed. Add `--progression helper` (25,966 frames) or
`--progression bow` (26,424 frames) for the existing extended controller
routes, with their unchanged milestone assertions. These are warm-entrance
differential routes, not full cold-start or desktop acceptance tests.

### Cold-start sword route (private Linux SDL test)

The existing native `original_episode_progression_probe` supports opt-in
`AST_SWORD_TRACE=1` together with `AST_PROGRESSION_ROUTE=sword`. The test
records input and selected gameplay state before each logical frame and
flushes valid cartridge SRAM at the final checkpoint. Its default test
behavior is unchanged. Compile it with the shared native probe objects as in
`run_broadcast_host_compare.py`. Compile `desktop_cold_replay_probe.c` as an
SDL2 preload observer (same compiler/include options as the route observer).
Then run:

```sh
python3 tests/ast/run_desktop_sword_replay.py BUILD HEADLESS_PROBE OBSERVER_SO PRIVATE_RESULTS
```

The actual SDL desktop runs all 14 identities/avatar profiles with keyboard
and a virtual SDL controller, without an ALTTP pack. It checks each recorded
state, samples actual rendered pixels, and compares native cartridge saves.
The external H-counter input is explicitly fixed to match the headless trace;
no gameplay or save state is seeded. Add `--audio` for paced identity-1 runs
with both avatars and real SDL callback observation. The dummy backend is
not physical hardware, and these are native-host/desktop comparisons, not
independent original-CPU differential comparisons. See
[Week 1 acceptance](WEEK1-ACCEPTANCE.md) for the distinct warm-entrance
Armos clear regression.
