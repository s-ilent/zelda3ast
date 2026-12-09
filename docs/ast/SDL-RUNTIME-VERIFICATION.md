# SDL desktop verification without an installed development SDK

Production builds continue to use the official SDL2 SDK and existing
Makefile/Visual Studio project. This document records an alternate private
verification route for Linux x86-64 sandboxes where direct Git/codeload and
package installation are unavailable but the SDL2 runtime is installed.

## Dependency route

1. Inspect the installed runtime (e.g. `ldconfig -p | grep SDL2` and the
   distribution package version). The tested sandbox has Debian
   libsdl2-2.0-0 2.32.4+dfsg-1, GCC, and Xvfb.
2. Prefer the complete matching SDK. If unavailable, retrieve the
   necessary declarations from the official tagged source:
   https://github.com/libsdl-org/SDL/tree/release-2.32.4/include .
   The GitHub repository connector can read the upstream files even when
   direct HTTPS clone/download is blocked.
3. Reuse the private project Library artifact
   `AST-SDL2-runtime-verification-kit.zip`. It contains the matching
   Linux x86-64 declaration subset, SDL license, static ABI layout
   assertions, compiler script, SDL event/renderer observer and runner.
   The subset is not an official full SDK. Do not install it globally,
   use it for a different runtime ABI, or ship it as a production
   dependency. Real functions are resolved from libSDL2-2.0.so.0;
   no SDL implementation is stubbed.
4. Authenticate the candidate export against Git blob and directory
   identities. Generate the base asset pack locally using the original
   Zelda3 tooling and authenticated US ROM. Authenticate the four
   original Japanese and supplemental inputs against input-hashes.json.
   Never upload ROMs, generated assets, saves, private reports or binaries
   to the repository.

## Executing the desktop tests

Extract the kit into a private directory. Its build script compiles every
normal src/snes translation unit and GL/Opus source, including main.c,
config.c and the shared renderers, links the installed SDL2 runtime, and
builds the observer shared library. On a normal SDK system the same
observer can instead be compiled with the official headers; export
executable symbols for the observer (e.g. -rdynamic on GNU/Linux).
The script and observer are verification-only, not a new engine.

```sh
bash KIT/build.sh AUTHENTICATED_SOURCE PRIVATE_BUILD
# Provide orig1.rom ... orig4.rom and supp1.rom ... supp4.rom privately
# in PRIVATE_BUILD. Use the authenticated generated base asset pack.
python3 KIT/run_desktop.py PRIVATE_BUILD PRIVATE_ASSET_PACK
```

The observer queues actual SDL keyboard/controller events based only on
observed native game state, then calls the real PollEvent. It reads the
actual rendered framebuffer via SDL_RenderReadPixels, calls the real
RenderPresent and sends SDL_QUIT at the established control boundary.
It must not write game state, replace the renderer or manufacture output.
SDL_VIDEODRIVER=dummy exercises SDL's software renderer. Xvfb with
SDL_VIDEODRIVER=x11 additionally exercises an actual X11 window path.
Physical monitors/input devices and Windows still require separate tests.

The D27 exact candidate 5e3b655 passed 112 opening runs (all 56
episode/identity/avatar combinations with keyboard and controller),
66,500 rendered frames, 66,388 nonblack and 21,840 events; all input
pairs matched. Four further X11 runs passed (2,375 frames).

## Continuous audio (D28)

Use the ordinary configuration and device callback, with an explicitly
enabled audio device. Do not route through MSU or the ALTTP state
recorder. The preview submits the four real APU port bytes once after
each successful native frame, under the shared SDL audio mutex. Live
audio forces frame pacing on; the existing audio callback generates and
consumes samples. Muted diagnostic and headless adapter tests retain
their previous behavior. No SoundLink narration is supplied by this
change. Exact DSP/clock timing and original PCM parity remain separate
gates.

```ini
[Sound]
EnableAudio=1
AudioFreq=32000
AudioChannels=2
AudioSamples=512
```

Use SDL_AUDIODRIVER=dummy for a real callback without physical output.
The updated private Library kit
`AST-SDL2-runtime-verification-kit-D28.zip` adds the callback observer
and audio runner. Compile the observer using the matching headers:

```sh
cc -std=gnu11 -O2 -shared -fPIC -IAUTHENTICATED_SOURCE -IKIT/include \
  KIT/sdl_audio_probe.c -ldl -l:libSDL2-2.0.so.0 \
  -o PRIVATE_BUILD/sdl_audio_probe.so
python3 KIT/run_audio.py PRIVATE_BUILD PRIVATE_ASSET_PACK
```

It wraps the actual callback, invokes it unchanged, counts PCM values
and observes the real device close. No audio is fabricated or injected
into the native engine. Eight audio-enabled openings (both avatars in
all four episodes, identity 1) on the reconciliation of 3ae26ee and
D27 passed with 4,885 callbacks, 5,002,240 signed sample values and
1,580,662 nonzero values. The callback cadence is asynchronous and the
counts can vary between runs; do not assert an exact sample hash.
Final rendered frames and input/movement counts match the muted runs.

Re-run the current mandatory private original/restoration/ALTTP gate
on the exact integrated source, not only the desktop smoke test.
Do not call the opening preview a complete playable campaign.

## Connected desktop gameplay regression (D29)

Use the actual independently booted desktop executable, built with exported
symbols (-rdynamic on Linux). The new repository-owned
`tests/ast/desktop_route_probe.c` uses SDL_PushEvent and RenderReadPixels,
not native frame or controller function calls. Each process starts fresh
with original ROM input, selects its actual SDL configuration in a private
empty directory and must exit normally without writing save/config files.
The observer reads only native state to choose navigation inputs; no WRAM,
SRAM, VRAM, CPU or reference state is injected. The coordinate targets and
expected rooms/screens are test-route assertions, not production gates.

```sh
cc -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter \
  -shared -fPIC -I. $(sdl2-config --cflags) \
  tests/ast/desktop_route_probe.c -ldl $(sdl2-config --libs) \
  -o PRIVATE_BUILD/desktop_route_probe.so
python3 tests/ast/run_desktop_routes.py PRIVATE_BUILD PRIVATE_ASSET_PACK \
  PRIVATE_BUILD/desktop_route_probe.so PRIVATE_RESULTS
python3 tests/ast/run_desktop_routes.py PRIVATE_BUILD PRIVATE_ASSET_PACK \
  PRIVATE_BUILD/desktop_route_probe.so PRIVATE_RESULTS --audio
```

The runtime-only kit is also supported: replace sdl2-config flags with
-I KIT/include (without a space between -I and the actual path) and
-l:libSDL2-2.0.so.0 as in the SDK workaround above. The normal executable
must be built from the exact authenticated candidate with -rdynamic.
No SDL mocks, no fallback to headless probes. For slow environments,
run `--weeks 1` through `--weeks 4` separately.

The muted matrix covers all four episodes, all seven identities, both
avatars, both input devices and two routes. The first route walks out
and performs 80 further frames of directional exploration; the second
walks away, turns back, re-enters the same building and resumes indoor
movement for 32 frames. Week 4 must retain Zelda as follower across the
entire route. Keyboard and controller records, including the complete
rendered frame sequence digest, must match for each equivalent case.

Exact D28 engine 2810750: 224/224 muted route runs, 185,388 presented
frames, 183,820 nonblack frames, 45,696 SDL input events, 10,864 observed
outdoor movement frames, 3,584 post-return indoor movement frames. The
new test's eight paced round trips (identity 1, both avatars, every
episode) pass with 6,706 rendered frames, 6,908 actual SDL callbacks,
7,073,792 PCM values and 1,616,212 nonzero values. Callback counts must
increase across outdoor and returned indoor stages; actual counts are
asynchronous. Each audio run's complete rendered image sequence matches
the muted controller run. No physical audio or original-console pixel/PCM
parity claimed. These are connected start-building routes, not evidence
of every dungeon or screen being playable. The exact native engine is
unchanged, so D28's 68-case mandatory-gate evidence remains applicable
to the same five engine-directory hashes and unchanged mandatory probes.

## Host hardware-counter input (D30)

Original RNG consumes the low byte of the latched horizontal PPU counter
($213C) through Sprite_SetAstCounterSource. Headless differential probes
supply their own explicit samples; do not change them or the RNG arithmetic.
The actual offline SDL preview installs a host source after successful
initialization and before its first interactive frame. It maps elapsed
SDL monotonic ticks to a nominal 5,369,318 Hz dot oscillator, modulo 341
dots, then returns the low eight bits. This is an approximate offline
hardware-input policy, not cycle-accurate timing, not a constant test
sample, not a new RNG, and not a reference-state seed. Real-time RNG
outcomes may vary between host executions. ALTTP and diagnostic startup
paths are unaffected. The frequency guard ensures safe 64-bit conversion;
the whole-second reduction avoids overflow for long-running hosts.

ROM-free arithmetic test (GNU C with 128-bit oracle):

```sh
cc -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter \
  -I. -iquote src -ffunction-sections -fdata-sections \
  tests/ast/ast_host_counter_test.c src/ast_host.c \
  -Wl,--gc-sections -o /tmp/ast-host-counter-test
/tmp/ast-host-counter-test
```

100,042 independently computed cases, plus explicit frequency and
rollover assertions, passed. Rebuilt desktop executable: all 224
D29 muted routes passed with identical complete records and all eight
audio-enabled round trips passed (6,897 real callbacks, 7,062,528 PCM
values, 1,614,699 nonzero).

Longer controller exploration, starting from independent original boot,
identified real guard boundaries rather than fabricated edge fixtures.
Week 2 reaches an unsupported $E3 initializer; Week 3 reaches an
unsupported outdoor player mechanic. A separate local reconciliation
of #124 (915f5f0) and D29 advances Week 4 beyond the previously unported
active Buzzblob, but requires this host counter source. With the source
installed, ordinary input naturally initiates $13 -> $14 horizontal
scroll with Zelda following; it stops during destination scroll at
unsupported active sprite $C5. This is a diagnostic result on a local
combined variant, not an integrated engine claim or a passed screen
crossing. Do not relax the sprite/player guards to make it pass.
All newer master verification-file changes are retained; fresh full
combined gate is still required for the new engine tree.
