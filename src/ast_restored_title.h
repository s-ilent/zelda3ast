#ifndef ZELDA3_AST_RESTORED_TITLE_H_
#define ZELDA3_AST_RESTORED_TITLE_H_
#include "snes/ppu.h"

// Native restoration Mode 3 title presentation. Logical poll steps, not
// gameplay frames or a physical-time scheduler. Audio transfers are owned
// by the shared SPC path; this code never claims or simulates their completion.
static inline void AstRestoredTitleSetup(Ppu *p) {
  ppu_write(p, 0x00, 0x80);
  for (unsigned r = 1; r <= 3; ++r) ppu_write(p, r, 0);
  for (unsigned r = 5; r <= 0xc; ++r) ppu_write(p, r, 0);
  for (unsigned r = 0xd; r <= 0x14; ++r) {
    ppu_write(p, r, 0); ppu_write(p, r, 0);
  }
  ppu_write(p, 0x15, 0x80); ppu_write(p, 0x16, 0); ppu_write(p, 0x17, 0);
  ppu_write(p, 0x1a, 0);
  for (unsigned r = 0x1b; r <= 0x20; ++r) {
    ppu_write(p, r, 0); ppu_write(p, r, r == 0x1b || r == 0x1e ? 1 : 0);
  }
  ppu_write(p, 0x21, 0);
  for (unsigned r = 0x23; r <= 0x2b; ++r) ppu_write(p, r, 0);
  ppu_write(p, 0x2c, 1);
  for (unsigned r = 0x2d; r <= 0x2f; ++r) ppu_write(p, r, 0);
  ppu_write(p, 0x30, 0x30); ppu_write(p, 0x31, 0);
  ppu_write(p, 0x32, 0xe0); ppu_write(p, 0x33, 0);
  ppu_write(p, 5, 3); ppu_write(p, 0x2c, 1);
  ppu_write(p, 7, 0); ppu_write(p, 0xb, 1);
}
static inline void AstRestoredTitleUpload(Ppu *p, unsigned word, const uint8 *data, unsigned size) {
  assert(!(size & 1));
  ppu_write(p, 0x16, word); ppu_write(p, 0x17, word >> 8);
  for (unsigned i = 0; i < size; i += 2) {
    ppu_write(p, 0x18, data[i]); ppu_write(p, 0x19, data[i+1]);
  }
}
static inline void AstRestoredTitleMapPalette(Ppu *p, const uint8 *map, const uint8 *palette) {
  AstRestoredTitleUpload(p, 0x8000, map, 0xc00);
  ppu_write(p, 0x21, 0);
  for (unsigned i = 0; i < 0x200; ++i) ppu_write(p, 0x22, palette[i]);
}
typedef enum AstRestoredTitlePhase {
  kAstTitle_Unstarted, kAstTitle_Reveal, kAstTitle_Hold, kAstTitle_Fade,
  kAstTitle_NextPage, kAstTitle_ReloadBank, kAstTitle_ResumeIntro,
} AstRestoredTitlePhase;
typedef struct AstRestoredTitlePage {
  AstRestoredTitlePhase phase;
  unsigned brightness, polls;
} AstRestoredTitlePage;
// Call only after any required SPC bank transfer and audio commands have
// completed. The first 32 KiB block is already present at $1000..4FFF.
// The remaining 24 KiB continues at the live VRAM pointer ($5000).
static inline bool AstRestoredTitleBeginReveal(AstRestoredTitlePage *s, Ppu *p,
                                               const uint8 *overlay, unsigned size) {
  if (!s || !p || !overlay || size != 0x6000 || s->phase != kAstTitle_Unstarted ||
      p->mode != 3 || !p->forcedBlank || p->brightness || p->vramPointer != 0x5000 ||
      p->vramIncrement != 1 || !p->vramIncrementOnHigh) return false;
  // The DMA uses the live pointer; do not alter it by reinitializing VRAM.
  for (unsigned i = 0; i < size; i += 2) {
    ppu_write(p, 0x18, overlay[i]); ppu_write(p, 0x19, overlay[i+1]);
  }
  s->phase = kAstTitle_Reveal; s->brightness = s->polls = 0;
  return true;
}
// Input uses ZeldaRunFrame's native controller bitfield. The ROM masks
// auto-read $4218 with $F0F0 (bit reversed $0F0F): directions do not skip.
// skip_flag is the two-byte little-endian value at $7F:FFF0. It belongs to
// native state; no reference output may be used to populate it per poll.
static inline bool AstRestoredTitleStep(AstRestoredTitlePage *s, Ppu *p,
                                        uint16 input, uint8 skip_flag[2]) {
  if (!s || !p || !skip_flag || (input & 0xf000) || p->mode != 3) return false;
  switch (s->phase) {
  case kAstTitle_Reveal:
    if (s->brightness >= 15 || s->polls) return false;
    ppu_write(p, 0, ++s->brightness);
    if (s->brightness == 15) s->phase = kAstTitle_Hold;
    return true;
  case kAstTitle_Hold:
    if (s->brightness != 15 || s->polls >= 48) return false;
    ++s->polls;
    if (input & 0x0f0f) { skip_flag[0] = 1; skip_flag[1] = 0; s->phase = kAstTitle_Fade; }
    else if (s->polls == 48) s->phase = kAstTitle_Fade;
    return true;
  case kAstTitle_Fade:
    if (!s->brightness || s->brightness > 15) return false;
    // ROM writes 15..1, never 0. The next page blanks during its own setup.
    ppu_write(p, 0, s->brightness--);
    if (!s->brightness)
      s->phase = skip_flag[0] == 1 && skip_flag[1] == 0 ? kAstTitle_ReloadBank : kAstTitle_NextPage;
    return true;
  default: return false;
  }
}
// Caller must have completed the common SPC bank reload. No audio is
// implemented here. Clear the native title flag and return to intro.
static inline bool AstRestoredTitleFinishReload(AstRestoredTitlePage *s,
                                                uint8 skip_flag[2]) {
  if (!s || !skip_flag || s->phase != kAstTitle_ReloadBank ||
      skip_flag[0] != 1 || skip_flag[1] != 0) return false;
  skip_flag[0] = skip_flag[1] = 0;
  s->phase = kAstTitle_ResumeIntro;
  return true;
}
AstRestoredTitlePage ZeldaAstGetRestoredTitleState(void);
#endif
