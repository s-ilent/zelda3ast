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
