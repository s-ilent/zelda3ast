// ROM-free exact programme mixer checks. The runner generates all input PCM.
#include "src/ast_soundlink.h"
#include <assert.h>
#include <string.h>

static void Fill(int16 *p, unsigned n, int16 value) {
  for (unsigned i = 0; i < n; ++i) p[i] = value;
}

int main(int argc, char **argv) {
  assert(argc == 9);
  AstSoundLink s = {0};
  int16 out[9600 * 2];
  // 44.1 kHz stereo MSU1: second 0 = +/-1000, second 1 = +/-2000.
  assert(AstSoundLinkOpen(&s, argv[1], 1000, 44100));
  assert(s.rate == 44100 && s.channels == 2 && s.frames == 88200);
  Fill(out, 8, 500);
  assert(!AstSoundLinkMix(&s, out, 4, 2)); // no clock yet
  AstSoundLinkSync(&s, 6, 3600);
  assert(AstSoundLinkMix(&s, out, 4, 2) == 4);
  for (unsigned i = 0; i < 4; ++i) assert(out[2*i] == 2500 && out[2*i+1] == -1500);
  // No repeating a stale segment if the game stops advancing.
  Fill(out, 19200, 0);
  assert(AstSoundLinkMix(&s, out, 9600, 2) == 4406);
  assert(!AstSoundLinkMix(&s, out, 9600, 2));
  // Jump to the first track second; no stale-buffer continuation.
  AstSoundLinkSync(&s, 5, 3540);
  AstSoundLinkSync(&s, 6, 3600);
  assert(AstSoundLinkMix(&s, out, 1, 2) == 1);
  AstSoundLinkSync(&s, 6, 3540);
  Fill(out, 8, 500);
  assert(!AstSoundLinkMix(&s, out, 4, 2)); // non-looping EOF retains native PCM
  for (unsigned i = 0; i < 8; ++i) assert(out[i] == 500);
  AstSoundLinkClose(&s);
  // 32k mono WAV; negative offset leaves a real gap. At t=1 s the source
  // starts, then t=2 s selects the second source segment.
  assert(AstSoundLinkOpen(&s, argv[2], -1000, 48000));
  assert(s.rate == 32000 && s.channels == 1);
  AstSoundLinkSync(&s, 6, 3600);
  Fill(out, 8, 123);
  assert(!AstSoundLinkMix(&s, out, 4, 2));
  AstSoundLinkSync(&s, 6, 3540);
  assert(AstSoundLinkMix(&s, out, 4, 2) == 4);
  assert(out[0] == 1123 && out[1] == 1123);
  AstSoundLinkSync(&s, 6, 3480);
  Fill(out, 8, 32000);
  assert(AstSoundLinkMix(&s, out, 4, 2) == 4);
  for (unsigned i = 0; i < 8; ++i) assert(out[i] == 32767);
  AstSoundLinkSync(&s, 6, 3540);
  Fill(out, 4, 0);
  assert(AstSoundLinkMix(&s, out, 4, 1) == 4);
  for (unsigned i = 0; i < 4; ++i) assert(out[i] == 1000);
  AstSoundLinkClose(&s);
  // Exact resampling on a ramp: source 32 kHz to 48 kHz (2/3 increment).
  assert(AstSoundLinkOpen(&s, argv[3], 0, 48000));
  AstSoundLinkSync(&s, 6, 3600);
  Fill(out, 12, 0);
  assert(AstSoundLinkMix(&s, out, 6, 2) == 6);
  for (unsigned i = 0; i < 6; ++i) assert(out[i*2] == (int)i*200 && out[i*2+1] == (int)i*200);
  AstSoundLinkClose(&s);
  assert(!AstSoundLinkOpen(&s, argv[4], 0, 44100));
  assert(!s.file);
  assert(AstSoundLinkOpen(&s, argv[5], 0, 48000));
  assert(!AstSoundLinkLoadMap(&s, argv[6], 1, 4)); // wrong week
  assert(!AstSoundLinkLoadMap(&s, argv[6], 2, 1)); // wrong provenance category
  assert(!AstSoundLinkLoadMap(&s, argv[7], 2, 4)); // wrong SHA
  assert(!AstSoundLinkLoadMap(&s, argv[8], 2, 4)); // overlap
  assert(AstSoundLinkLoadMap(&s, argv[6], 2, 4));
  AstSoundLinkSync(&s, 6, 3600);
  Fill(out, 8, 10);
  assert(AstSoundLinkMix(&s, out, 4, 2) == 4);
  for (unsigned i = 0; i < 8; ++i) assert(out[i] == 1121);
  // Last 1/60s before cut: no interpolation into discarded media, then gap.
  AstSoundLinkSync(&s, 6, 3541);
  Fill(out, 2400, 10);
  assert(AstSoundLinkMix(&s, out, 1200, 2) == 800);
  for (unsigned i = 0; i < 2400; ++i) assert(out[i] == (i < 1600 ? 1121 : 10));
  AstSoundLinkSync(&s, 6, 3540);
  Fill(out, 8, 10); assert(!AstSoundLinkMix(&s, out, 4, 2));
  for (unsigned i = 0; i < 8; ++i) assert(out[i] == 10);
  AstSoundLinkSync(&s, 6, 3480);
  Fill(out, 8, 10); assert(AstSoundLinkMix(&s, out, 4, 2) == 4);
  for (unsigned i = 0; i < 8; ++i) assert(out[i] == -2212);
  // Return to first interval on backwards clock correction.
  AstSoundLinkSync(&s, 6, 3600);
  Fill(out, 8, 0); assert(AstSoundLinkMix(&s, out, 4, 2) == 4);
  for (unsigned i = 0; i < 8; ++i) assert(out[i] == 1111);
  AstSoundLinkSync(&s, 6, 3360);
  Fill(out, 8, 0); assert(!AstSoundLinkMix(&s, out, 4, 2));
  AstSoundLinkClose(&s);
  puts("PASS: authenticated piecewise map, cut, gap, drift, backwards jump, EOF, invalid maps");
  puts("PASS: MSU1/WAV, exact resampling, stereo/mono, mixing/clipping, clock stall/jump, negative offset, EOF, malformed input");
}
