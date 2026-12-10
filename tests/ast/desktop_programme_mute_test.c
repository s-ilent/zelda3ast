// Compile the exact desktop AudioCallback with a deterministic native PCM
// producer and test sink. No SDL SDK or game data is needed. This is a callback
// contract test, not a physical audio-device test.
#include "src/ast_soundlink.h"
#include <assert.h>
#include <string.h>

typedef struct SDL_mutex { bool locked; } SDL_mutex;
typedef uint8 Uint8;
#define SDLCALL
#define SDL_MIX_MAXVOLUME 128
#define AUDIO_S16 0x8010
#define SDL_memset memset
static SDL_mutex mutex;
static bool muted;
static int16 native_value = 1000;
static unsigned render_calls, discard_calls, radio_reads, volume_calls;
static int g_sdl_audio_mixer_volume = SDL_MIX_MAXVOLUME;
static int SDL_LockMutex(SDL_mutex *m) { assert(!m->locked); m->locked = true; return 0; }
static int SDL_UnlockMutex(SDL_mutex *m) { assert(m->locked); m->locked = false; return 0; }
void Die(const char *message) { fprintf(stderr, "%s\n", message); abort(); }
static void ZeldaRenderAudio(int16 *out, int frames, int channels) {
  assert(mutex.locked);
  ++render_calls;
  for (int i = 0; i < frames * channels; ++i) out[i] = native_value;
}
static void ZeldaDiscardUnusedAudioFrames(void) { assert(mutex.locked); ++discard_calls; }
static bool ZeldaAstProgrammeMuted(void) { assert(mutex.locked); ++radio_reads; return muted; }
static void SDL_MixAudioFormat(uint8 *dst, const uint8 *src, unsigned format, unsigned len, int volume) {
  assert(mutex.locked && format == AUDIO_S16 && len % 2 == 0);
  ++volume_calls;
  // The callback clears dst before handing it and the chosen block to SDL.
  for (unsigned i = 0; i < len; i += 2) {
    int16 in, zero, value;
    memcpy(&zero, dst+i, 2); assert(!zero);
    memcpy(&in, src+i, 2); value = (int16)(in * volume / SDL_MIX_MAXVOLUME);
    memcpy(dst+i, &value, 2);
  }
}

// The runner extracts the actual function and its static state from main.c.
#include "desktop_audio_callback.inc"

static int16 native[8], programme[8], output[16];
static unsigned assertions;
static void Reset(unsigned channels, bool has_programme) {
  assert(!g_ast_programme.file);
  g_audio_mutex = &mutex;
  g_audio_channels = channels;
  g_frames_per_block = 4;
  g_audiobuffer = g_audiobuffer_cur = g_audiobuffer_end = (uint8*)native;
  g_programmebuffer = has_programme ? (uint8*)programme : NULL;
  g_sdl_audio_mixer_volume = SDL_MIX_MAXVOLUME;
  render_calls = discard_calls = radio_reads = volume_calls = 0;
  muted = false;
  native_value = 1000;
}
static void Pull(unsigned frames, int16 expected) {
  memset(output, 0xa5, sizeof(output));
  AudioCallback(NULL, (uint8*)output, frames * g_audio_channels * sizeof(int16));
  assert(!mutex.locked);
  for (unsigned i = 0; i < frames * g_audio_channels; ++i) {
    assert(output[i] == expected); ++assertions;
  }
}
int main(int argc, char **argv) {
  assert(argc == 4);
  // A 32 kHz ramp rendered at 48 kHz: programme advances 200/sample.
  Reset(2, true);
  assert(AstSoundLinkOpen(&g_ast_programme, argv[1], 0, 48000));
  AstSoundLinkSync(&g_ast_programme, 6, 3600);
  Pull(1, 1000); // first block starts audible
  muted = true;
  Pull(2, 1000); // two already mixed samples must be suppressed
  muted = false;
  Pull(1, 1600); // resumes at fourth sample, no re-render or rewind
  assert(render_calls == 1 && discard_calls == 3);
  muted = true;
  Pull(1, 1000); // second block rendered during mute
  g_sdl_audio_mixer_volume = 64;
  muted = false;
  Pull(1, 1000); // half of native 1000 + programme 1000
  muted = true;
  Pull(1, 500); // volume path still only scales native PCM
  muted = false;
  Pull(1, 1200); // half of native 1000 + programme 1400
  assert(render_calls == 2 && discard_calls == 7 && volume_calls == 3 && radio_reads == 7);
  AstSoundLinkClose(&g_ast_programme);

  // Mapped mono source, saturation and a real gap. Do not recover native
  // audio by subtracting the programme from a clipped mixed sample.
  Reset(1, true);
  native_value = 32000;
  assert(AstSoundLinkOpen(&g_ast_programme, argv[2], 0, 48000));
  assert(AstSoundLinkLoadMap(&g_ast_programme, argv[3], 2, 4));
  AstSoundLinkSync(&g_ast_programme, 6, 3600);
  Pull(1, 32767);
  muted = true; Pull(2, 32000);
  muted = false; Pull(1, 32767);
  assert(render_calls == 1);
  AstSoundLinkSync(&g_ast_programme, 6, 3540); // gap
  muted = true; Pull(2, 32000);
  muted = false; Pull(2, 32000);
  AstSoundLinkSync(&g_ast_programme, 6, 3480); // next measured segment
  muted = true; Pull(2, 32000);
  muted = false; Pull(2, 29778);
  assert(render_calls == 3);
  AstSoundLinkClose(&g_ast_programme);

  // ALTTP and AST without a recording share the unchanged native-only path.
  Reset(2, false);
  muted = true; Pull(6, 1000); // spans two blocks
  g_sdl_audio_mixer_volume = 64; Pull(2, 500);
  assert(render_calls == 2 && radio_reads == 0 && discard_calls == 2);
  printf("PASS: desktop callback radio mute, partial blocks, volume, clip, map gap, timeline, no programme (%u exact PCM samples)\n", assertions);
  return 0;
}
