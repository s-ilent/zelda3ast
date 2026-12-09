#ifndef ZELDA3_AST_SOUNDLINK_H_
#define ZELDA3_AST_SOUNDLINK_H_
#include "types.h"
#include <stdio.h>

// Half-open aligned intervals in original broadcast milliseconds and source frames.
typedef struct AstSoundLinkSegment {
  uint32 start_ms, end_ms, first_frame, end_frame;
} AstSoundLinkSegment;

// Host-only, read-only programme audio. No game/packet state is stored here.
typedef struct AstSoundLink {
  FILE *file;
  uint32 rate, channels, frames, data_offset, device_rate;
  uint32 cache_first, cache_count;
  uint8 cache[4096 * 4];
  int32 offset_ms, clock_ticks;
  int64 cursor, map_cursor;
  AstSoundLinkSegment *segments;
  uint32 segment_count, segment_cursor;
  bool mapped;
  bool seek, failed;
} AstSoundLink;

// Signed media time at the start of broadcast minute six. MSU-1 PCM or
// little-endian 16-bit PCM WAV (one or two channels). Never loops.
bool AstSoundLinkOpen(AstSoundLink *s, const char *path, int32 offset_ms, unsigned device_rate);
// Optional authenticated alignment map exported from the existing private JSON.
// Kind: 1 Japanese recording (clean or mixed), 3 English recreation, 4 synthetic.
// Call after Open and before playback. Failure leaves the original stream open.
bool AstSoundLinkLoadMap(AstSoundLink *s, const char *path, unsigned episode, unsigned kind);
// Called with the host audio lock after native clock advancement.
void AstSoundLinkSync(AstSoundLink *s, unsigned minute, unsigned countdown);
// Add programme to native signed 16-bit audio with saturation. Return the
// number of output frames that contained media (including silent media).
unsigned AstSoundLinkMix(AstSoundLink *s, int16 *pcm, unsigned frames, unsigned channels);
void AstSoundLinkClose(AstSoundLink *s);
#endif
