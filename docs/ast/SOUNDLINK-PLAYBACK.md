# Desktop SoundLink programme playback

The original AST executable, packet clock and native SPC/DSP sound effects
remain authoritative. The separately supplied programme is an optional host
stream, not an MSU-patched executable, replacement game engine, packet source,
or automatic substitute for unavailable recordings.

Use the existing offline desktop command with three additional arguments:

    --broadcast-audio PRIVATE_FILE --broadcast-kind japanese-recording --broadcast-offset-ms SIGNED_MS

For the English dub, select `--broadcast-kind english-recreation` and the
continuous episode programme from the [English dub distribution](https://www.zeldix.net/t792-bs-zelda-ancient-stone-tablets-english-dub),
not the separate location-sensitive SPC replacement pack, title or intro track.
Both the original-SPC and orchestrated English programme variants use the same
reader. No file naming assumption, downloaded assets, or implicit fallback.
Both sources may be supplied as MSU1 (44.1 kHz, stereo signed 16-bit little-endian
PCM with eight-byte MSU1 header) or ordinary RIFF PCM WAV (16-bit, mono/stereo,
8–96 kHz). Choose the correct episode and file explicitly. Selection labels are
user-declared provenance, not authentication of a recording's contents.

The signed offset is the position **in the selected media at broadcast minute
6**, not the launch delay. `0` means the file starts at minute 6; `360000` means
minute 6 corresponds to six minutes into the file; `-10000` means the file
starts ten seconds after minute 6. These are examples, not measured offsets for
any specific pack. Align recordings with the existing SoundLink alignment
research/tool; for edited material, use the measured interval map below. Offset mode supports
one offset, not piecewise time warping or automatically matching dialogue. Original mixed-in
SFX remain in Japanese recordings; live native SFX are not suppressed.

The host reads the original minute and countdown under its existing audio
mutex. Each logical poll is mapped to 1/60 s of programme time (ordinary 3600
polls/minute); the 3660-tick synchronization allowance clamps at the minute
boundary. The independent native clock is never driven by media. Playback
streams a bounded 16 KiB PCM cache, uses integer linear sample interpolation,
and saturating addition to native audio before the existing master volume.
It preserves mono/stereo output and native bank transfers. The original
radio-control latch ($2197 bit 7) mutes the external programme only. The
callback retains both native and mixed PCM until submission, so mute changes
between partial callbacks do not leak already mixed samples or remove native
SPC. Programme time advances during radio mute; it is not a game pause.
Samples already submitted to the device cannot be recalled. It allows at most
100 ms of source lead relative to the latest game clock; a jump or lag beyond
250 ms seeks to the new position. The existing SDL pause stops audio and game
advancement. No repeat at EOF, no replacement track: outside supplied coverage
only native audio remains. Media I/O failures are terminal; selecting media
requires enabled SDL audio. The user may still launch without media.

This is a nominal offline programme clock, not physical BS-X timing parity.
Packet replay and the offline radio-control latch are available; no historical
packet stream, physical receiver timing, ending branch audio switching, video,
or verified real recording alignment is claimed. No source recordings are in
Git. The real media must be privately supplied or acquired and aligned.

## Verification

    python3 tests/ast/run_soundlink_audio_test.py

The ROM-free test compiles the actual desktop callback with deterministic PCM
and a mock SDL sink. It checks mute changes between partial callbacks, the
volume path, clipping, mapped gaps, timeline continuity and the native-only
path. This is not an SDL device or real recording acceptance test.

Compile the existing desktop save observer and run `run_desktop_save.py` with
`--routes --audio-samples 512 --programme-kind japanese-recording` or
`--routes --audio-samples 2048 --programme-kind english-recreation` (see desktop
boot verification for arguments). These generate original synthetic marker
tracks with a distinct lead-in; actual SDL PCM must contain the selected marker
and the native SPC contribution while fresh/reloaded gameplay returns indoors.
The ordinary save suite runs without programme audio and remains mandatory.

## Edited or incomplete recordings

Use the existing private alignment JSON with measured anchor pairs. Export a
compact read-only map directly from either WAV or MSU1 PCM:

    python3 tools/ast/soundlink_align.py PRIVATE_FILE --manifest PRIVATE.json --export-map PRIVATE.map

Replace `--broadcast-offset-ms SIGNED_MS` with `--broadcast-map PRIVATE.map`
in the launch arguments. The game checks the selected episode and source
category, PCM format, SHA-256 of the open audio file, and ordered non-overlapping
intervals before starting the audio device. All map intervals are half-open;
unaligned broadcast time leaves native SPC only. It does not join across cuts,
play discarded media, or extrapolate. Each interval is interpolated at its own
measured rate; no pitch-preserving time stretch is attempted. This uses the same
nominal 60-poll clock and bounded jitter policy as offset mode. The map is private
user-supplied measurement data, not evidence that the source is authentic.
No actual recording-specific anchors are supplied here.

The map is little-endian: `ASLM`, seven uint32 values (version 1, episode,
kind 1 clean Japanese/2 mixed Japanese/3 reconstruction/4 synthetic, rate,
channels, PCM frames, interval count up to 4096), followed by 32 SHA-256 bytes
and four uint32 values per interval (start ms, end ms, first frame, end frame).
Synthetic maps are only accepted by the standalone unit test, not the game.
