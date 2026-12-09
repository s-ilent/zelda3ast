#include "ast_soundlink.h"
#include <string.h>

static unsigned Le16(const uint8 *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32 Le32(const uint8 *p) { return Le16(p) | (uint32)Le16(p + 2) << 16; }
static bool ReadAt(FILE *f, uint32 offset, uint8 *p, size_t size) {
  return !fseek(f, (long)offset, SEEK_SET) && fread(p, 1, size, f) == size;
}

static bool ReadHeader(AstSoundLink *s) {
  uint8 h[16];
  if (fseek(s->file, 0, SEEK_END)) return false;
  long size = ftell(s->file);
  // Both Win32 and POSIX use the same bounded seek contract. An hour of
  // stereo 96 kHz PCM fits. No RF64 or unbounded allocation.
  if (size < 8 || (uint64)size > 0x7fffffffu || !ReadAt(s->file, 0, h, 8)) return false;
  if (!memcmp(h, "MSU1", 4)) {
    if ((size - 8) % 4) return false;
    s->rate = 44100; s->channels = 2; s->data_offset = 8;
    s->frames = (size - 8) / 4;
    return s->frames != 0 && Le32(h + 4) < s->frames;
  }
  if (memcmp(h, "RIFF", 4) || size < 12 || Le32(h + 4) != (uint32)size - 8 ||
      !ReadAt(s->file, 8, h, 4) || memcmp(h, "WAVE", 4)) return false;
  bool fmt = false, data = false;
  uint32 data_size = 0;
  for (uint32 p = 12; p < (uint32)size; ) {
    if ((uint32)size - p < 8 || !ReadAt(s->file, p, h, 8)) return false;
    uint32 n = Le32(h + 4); p += 8;
    if (n > (uint32)size - p || (n & 1) > (uint32)size - p - n) return false;
    if (!memcmp(h, "fmt ", 4)) {
      if (fmt || n < 16 || !ReadAt(s->file, p, h, 16) || Le16(h) != 1 || Le16(h + 14) != 16) return false;
      s->channels = Le16(h + 2); s->rate = Le32(h + 4);
      if ((s->channels != 1 && s->channels != 2) || s->rate < 8000 || s->rate > 96000 ||
          Le16(h + 12) != s->channels * 2 || Le32(h + 8) != s->rate * s->channels * 2) return false;
      fmt = true;
    } else if (!memcmp(h, "data", 4)) {
      if (data) return false;
      s->data_offset = p; data_size = n; data = true;
    }
    p += n + (n & 1);
  }
  if (!fmt || !data || data_size % (s->channels * 2)) return false;
  s->frames = data_size / (s->channels * 2);
  return s->frames != 0;
}

bool AstSoundLinkOpen(AstSoundLink *s, const char *path, int32 offset_ms, unsigned device_rate) {
  if (s->file || !path || offset_ms < -3600000 || offset_ms > 3600000 ||
      device_rate < 11025 || device_rate > 48000) return false;
  memset(s, 0, sizeof(*s));
  s->file = fopen(path, "rb");
  if (!s->file || !ReadHeader(s)) { AstSoundLinkClose(s); return false; }
  s->device_rate = device_rate;
  s->offset_ms = offset_ms;
  s->clock_ticks = -1;
  s->seek = true;
  return true;
}

void AstSoundLinkSync(AstSoundLink *s, unsigned minute, unsigned countdown) {
  if (!s->file) return;
  if (minute > 60 || !countdown || countdown > 3660) { s->clock_ticks = -1; s->seek = true; return; }
  // The original service has a 3660-tick initial synchronization allowance;
  // its ordinary minute is 3600 polls. Do not move media before the minute
  // boundary during that allowance or drive the original game from audio.
  int32 tick = minute * 3600 + 3600 - UintMin(countdown, 3600);
  if (tick < s->clock_ticks || tick > s->clock_ticks + 1) s->seek = true;
  s->clock_ticks = tick;
}

static int64 Target(const AstSoundLink *s) {
  return ((int64)(s->clock_ticks - 6 * 3600) * 1000 + (int64)s->offset_ms * 60) *
      s->rate * s->device_rate / 60000;
}

static bool Sample(AstSoundLink *s, uint32 frame, unsigned channel, int *value) {
  if (frame >= s->frames) frame = s->frames - 1;
  if (frame < s->cache_first || frame - s->cache_first >= s->cache_count) {
    s->cache_first = frame;
    s->cache_count = UintMin(4096, s->frames - frame);
    unsigned stride = s->channels * 2;
    if (!ReadAt(s->file, s->data_offset + frame * stride, s->cache, s->cache_count * stride)) {
      s->failed = true; s->cache_count = 0; return false;
    }
  }
  unsigned pos = ((frame - s->cache_first) * s->channels + (s->channels == 1 ? 0 : channel)) * 2;
  unsigned word = Le16(s->cache + pos);
  *value = word < 32768 ? (int)word : (int)word - 65536;
  return true;
}

static bool Interpolate(AstSoundLink *s, uint32 frame, unsigned fraction, unsigned channel, int *value) {
  int a, b;
  if (!Sample(s, frame, channel, &a) || !Sample(s, frame + 1, channel, &b)) return false;
  *value = a + (int)((int64)(b - a) * fraction / s->device_rate);
  return true;
}

unsigned AstSoundLinkMix(AstSoundLink *s, int16 *pcm, unsigned frames, unsigned channels) {
  if (!s->file || s->failed || s->clock_ticks < 0 || (channels != 1 && channels != 2)) return 0;
  int64 target = Target(s), second = (int64)s->rate * s->device_rate;
  // Track the game clock, not wall time or device callback count. Allow normal
  // callback jitter (up to 100 ms ahead); catch up after a large underrun or
  // an explicit clock jump. While the game is stalled, stop at that bound.
  if (s->seek || s->cursor < target - second / 4) { s->cursor = target; s->seek = false; }
  unsigned mixed = 0;
  for (unsigned i = 0; i < frames && s->cursor < target + second / 10; ++i, s->cursor += s->rate) {
    if (s->cursor < 0 || s->cursor / s->device_rate >= s->frames) continue;
    uint32 index = (uint32)(s->cursor / s->device_rate);
    unsigned fraction = (unsigned)(s->cursor % s->device_rate);
    int left, right;
    if (!Interpolate(s, index, fraction, 0, &left) || !Interpolate(s, index, fraction, 1, &right)) break;
    if (channels == 1) left = (left + right) / 2;
    pcm[i * channels] = (int16)IntMin(32767, IntMax(-32768, pcm[i * channels] + left));
    if (channels == 2) pcm[i * 2 + 1] = (int16)IntMin(32767, IntMax(-32768, pcm[i * 2 + 1] + right));
    ++mixed;
  }
  return mixed;
}

void AstSoundLinkClose(AstSoundLink *s) {
  if (s->file) fclose(s->file);
  memset(s, 0, sizeof(*s));
}
