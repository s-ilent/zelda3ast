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
research/tool; for edited material, prepare a continuous timeline with explicit
silence for missing intervals. This implementation supports one offset, not
piecewise time warping or automatically matching dialogue. Original mixed-in
SFX remain in Japanese recordings; live native SFX are not suppressed.

The host reads the original minute and countdown under its existing audio
mutex. Each logical poll is mapped to 1/60 s of programme time (ordinary 3600
polls/minute); the 3660-tick synchronization allowance clamps at the minute
boundary. The independent native clock is never driven by media. Playback
streams a bounded 16 KiB PCM cache, uses integer linear sample interpolation,
and saturating addition to native audio before the existing master volume.
It preserves mono/stereo output and native bank transfers. It allows at most
100 ms of source lead relative to the latest game clock; a jump or lag beyond
250 ms seeks to the new position. The existing SDL pause stops audio and game
advancement. No repeat at EOF, no replacement track: outside supplied coverage
only native audio remains. Media I/O failures are terminal; selecting media
requires enabled SDL audio. The user may still launch without media.

This is a nominal offline programme clock, not physical BS-X timing parity.
Track C's packet replay and radio mute interface are separate work; no historical
packet stream, radio-control semantics, ending branch audio switching, video,
or verified real recording alignment is claimed. No source recordings are in
Git. The real media must be privately supplied or acquired and aligned.

## Verification

    python3 tests/ast/run_soundlink_audio_test.py

Compile the existing desktop save observer and run `run_desktop_save.py` with
`--routes --audio-samples 512 --programme-kind japanese-recording` or
`--routes --audio-samples 2048 --programme-kind english-recreation` (see desktop
boot verification for arguments). These generate original synthetic marker
tracks with a distinct lead-in; actual SDL PCM must contain the selected marker
and the native SPC contribution while fresh/reloaded gameplay returns indoors.
The ordinary save suite runs without programme audio and remains mandatory.
