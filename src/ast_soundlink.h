#ifndef ZELDA3_AST_SOUNDLINK_H_
#define ZELDA3_AST_SOUNDLINK_H_
#include "types.h"
#include <stdio.h>

// Host-only, read-only programme audio. No game/packet state is stored here.
typedef struct AstSoundLink {
  FILE *file;
  uint32 rate, channels, frames, data_offset, device_rate;
  uint32 cache_first, cache_count;
  uint8 cache[4096 * 4];
  int32 offset_ms, clock_ticks;
  int64 cursor;
  bool seek, failed;
} AstSoundLink;

// Signed media time at the start of broadcast minute six. MSU-1 PCM or
// little-endian 16-bit PCM WAV (one or two channels). Never loops.
bool AstSoundLinkOpen(AstSoundLink *s, const char *path, int32 offset_ms, unsigned device_rate);
// Called with the host audio lock after native clock advancement.
void AstSoundLinkSync(AstSoundLink *s, unsigned minute, unsigned countdown);
// Add programme to native signed 16-bit audio with saturation. Return the
// number of output frames that contained media (including silent media).
unsigned AstSoundLinkMix(AstSoundLink *s, int16 *pcm, unsigned frames, unsigned channels);
void AstSoundLinkClose(AstSoundLink *s);
#endif
