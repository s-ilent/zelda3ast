# SoundLink alignment research (C5)

## Source inventory (2026-12-08)

Original Japanese broadcast audio is distinct from reconstructed MSU-1 tracks.
The following are leads, not authenticated or measured recordings.

- Preservation history and episode links: https://bszelda.zeldalegends.net/sekibanfiles.shtml
- Episode transcripts: https://bszelda.zeldalegends.net/sekibanvot1.shtml through sekibanvot4.shtml.
  Copies and Japanese RTF transcriptions exist in the private sources.zip.
- Combined footage IDs from those pages: fCX8vfUDSWU, O893LIrCdwA,
  xK6oI1jCRbE, a9R3UYazS04 (weeks 1–4). Week 3 archive metadata
  confirmed at https://archive.org/details/youtube-xK6oI1jCRbE; the other
  three archive pages could not be retrieved in this session.
  Week 3 metadata identifies three joined NicoVideo clips: sm1591533,
  sm1591621, sm1591738. Joining clips does not establish continuity.
- Another Week 1 annotations-edition lead: https://www.youtube.com/watch?v=Vep2vU1jOsk
  (linked from https://gamesline.net/cameron-and-monicas-games-of-2025/).
  Audio content unverified.
- A 2025 Japanese preservation report identifies Week 1 as having a
  recording without gameplay effects and Weeks 2–4 as mixed recordings:
  https://note.com/soundlink_games/n/n6919b367ecbc
  It does not identify the clean recording URL. Do not label the combined
  Week 1 footage clean on that basis.
- A related report discusses aligning restored gameplay at broadcast
  minute six: https://note.com/soundlink_games/n/nc6a961776d56?hl=en
  This is a candidate anchor to measure in original footage, not a
  measured source offset or permission to omit the opening minutes.
- The English MSU-1 dub and location-sensitive orchestral replacements
  described on the BS Zelda Homepage are reconstructions, not original
  Japanese SoundLink masters.

No audio/video was available in the inspected private project folder.
The sandbox could not resolve archive.org for media acquisition. No
episode has been acoustically measured, authenticated, or aligned yet.

## Private alignment tool

Run from repository root with a locally supplied signed 16-bit mono or
stereo PCM WAV. Keep original media, decoded WAV, hashes and annotation
manifests in private storage; no recordings or transcript text in Git.

    python3 tools/ast/soundlink_align.py PRIVATE.wav

This prints the WAV's byte SHA-256, sample rate, channel count and sample
frame count. Transcode only a private copy, keeping the original and
documenting the decoder and any stream start-time adjustment. A sample
frame is one sample per channel, not a byte index.

A private JSON manifest has version (1), episode (1–4), kind
(original-clean, original-mixed, reconstruction, or synthetic),
provenance (nonempty string identifying the source and conversion),
pcm (the exact object printed by inspection), and segments (array).
Each segment has anchors: exactly two objects with ms (integer
broadcast elapsed milliseconds, 0–3600000), frame (integer source
sample frame), uncertainty_ms (nonnegative integer), and evidence
(nonempty description of the observed clock transition or other cue).

    python3 tools/ast/soundlink_align.py PRIVATE.wav --manifest PRIVATE.json
    python3 tools/ast/soundlink_align.py PRIVATE.wav --manifest PRIVATE.json --at-ms 360000
    python3 tests/ast/test_soundlink_align.py -v

The report gives covered/uncovered time, exact rational rate ratio per
segment and maximum endpoint annotation uncertainty (not an error bound
for the interior). Query returns null for unmeasured intervals. Segment
intervals are half-open; adjacent ones can meet at a boundary. Both
coordinates must be monotonic without overlap. Start a new segment at
every cut or discontinuity, and leave missing intervals unassigned.
An empty segment list is valid but covers zero time. Interpolation is
integer arithmetic, rounded down to a source sample frame; it neither
stretches nor writes audio. Source kind and evidence are human assertions,
not authenticated merely by validation.

## Measurement and host handoff

1. Verify the capture's episode, source lineage, recording start,
   continuity, SFX contamination and apparent broadcast date.
2. Observe several minute changes on the original HUD and opening and
   ending cues; record video presentation timestamps and audio sample
   positions after accounting for decoder offsets. Use additional
   independent interior checks to bound drift; do not fit over edits.
   An announcement or event mask alone is not proof of sample alignment.
3. Build measured segments and verify their endpoints and interior
   residuals. Missing material remains explicit; do not repeat, time
   stretch or replace it with a reconstruction without labeling it.
4. Keep broadcast elapsed time, native logical clock polls, and playback
   sample position distinct. The original packet poll resets its
   countdown to 3660 on a minute change or first synchronization, then
   decrements once. Ordinary rollover uses 3600. Neither is evidence
   of a precise wall-clock rate. Do not manufacture packet arrival times
   or force the game's minute from the media position.
5. Coordinate with D before choosing pause/resume/seek policy or adding
   audio mixing. A recorded source should not replace native SPC effects;
   original-mixed material needs an explicit duplicate-SFX policy.
   The existing AstBroadcastIo interface provides the final-week radio
   mute request, but no receiver is connected in production yet.

This unit is offline tooling only. No audio host, renderer, scheduler,
save layout, input, or base ALTTP behavior changed. No actual audio
alignment or playback parity is claimed.
