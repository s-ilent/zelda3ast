#include "ast_soundlink.h"
#include "ast_rom.h"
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

bool AstSoundLinkLoadMap(AstSoundLink *s, const char *path, unsigned episode, unsigned kind) {
  if (!s->file || s->mapped || !path || episode < 1 || episode > 4 ||
      (kind != 1 && kind != 3 && kind != 4)) return false;
  FILE *map = fopen(path, "rb");
  if (!map) return false;
  uint8 h[64], digest[32];
  bool ok = fread(h, 1, sizeof(h), map) == sizeof(h) && !memcmp(h, "ASLM", 4) &&
      Le32(h + 4) == 1 && Le32(h + 8) == episode &&
      (Le32(h + 12) == kind || (kind == 1 && Le32(h + 12) == 2)) &&
      Le32(h + 16) == s->rate && Le32(h + 20) == s->channels && Le32(h + 24) == s->frames &&
      Le32(h + 28) <= 4096;
  uint32 count = ok ? Le32(h + 28) : 0;
  AstSoundLinkSegment *segments = count ? malloc(count * sizeof(*segments)) : NULL;
  if (count && !segments) ok = false;
  uint32 prior_ms = 0, prior_frame = 0;
  for (uint32 i = 0; ok && i < count; ++i) {
    uint8 row[16];
    if (fread(row, 1, sizeof(row), map) != sizeof(row)) { ok = false; break; }
    AstSoundLinkSegment a = {Le32(row), Le32(row + 4), Le32(row + 8), Le32(row + 12)};
    ok = a.start_ms >= prior_ms && a.start_ms < a.end_ms && a.end_ms <= 3600000 &&
         a.first_frame >= prior_frame && a.first_frame < a.end_frame && a.end_frame <= s->frames;
    segments[i] = a; prior_ms = a.end_ms; prior_frame = a.end_frame;
  }
  ok = ok && fgetc(map) == EOF && !ferror(map);
  if (fclose(map)) ok = false;
  // Hash the actual open stream, not the path (which could have been replaced).
  if (ok) ok = AstSha256File(s->file, digest) && !memcmp(h + 32, digest, sizeof(digest));
  if (!ok) { free(segments); return false; }
  s->segments = segments; s->segment_count = count; s->segment_cursor = 0;
  s->mapped = true; s->seek = true; s->cache_count = 0;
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

static bool Interpolate(AstSoundLink *s, uint32 frame, uint32 end, unsigned fraction, unsigned channel, int *value) {
  int a, b;
  if (!Sample(s, frame, channel, &a) || !Sample(s, frame + 1 < end ? frame + 1 : frame, channel, &b)) return false;
  *value = a + (int)((int64)(b - a) * fraction / s->device_rate);
  return true;
}

static bool MixFrame(AstSoundLink *s, int16 *pcm, unsigned channels, uint32 index, uint32 end, unsigned fraction) {
  int left, right;
  if (!Interpolate(s, index, end, fraction, 0, &left) || !Interpolate(s, index, end, fraction, 1, &right)) return false;
  if (channels == 1) left = (left + right) / 2;
  pcm[0] = (int16)IntMin(32767, IntMax(-32768, pcm[0] + left));
  if (channels == 2) pcm[1] = (int16)IntMin(32767, IntMax(-32768, pcm[1] + right));
  return true;
}

static unsigned MixMapped(AstSoundLink *s, int16 *pcm, unsigned frames, unsigned channels) {
  // Timeline cursor is in units of 1/(60 * device_rate) seconds. Keep segment
  // selection exact in integer units; convert only the within-segment fraction
  // to source position, using double to avoid overflowing a long interval's
  // numerator. A cut must not interpolate a sample from the following segment.
  int64 target = (int64)s->clock_ticks * s->device_rate;
  int64 ms_scale = (int64)60 * s->device_rate;
  if (s->seek || s->map_cursor < target - (int64)15 * s->device_rate) {
    s->map_cursor = target; s->segment_cursor = 0; s->seek = false;
  }
  unsigned mixed = 0;
  for (unsigned i = 0; i < frames && s->map_cursor < target + (int64)6 * s->device_rate;
       ++i, s->map_cursor += 60) {
    int64 pos = s->map_cursor * 1000;
    while (s->segment_cursor < s->segment_count && pos >= (int64)s->segments[s->segment_cursor].end_ms * ms_scale)
      ++s->segment_cursor;
    if (s->segment_cursor == s->segment_count) continue;
    const AstSoundLinkSegment *a = &s->segments[s->segment_cursor];
    int64 start = (int64)a->start_ms * ms_scale;
    if (pos < start) continue; // missing programme interval: keep native PCM
    double source = (double)(pos - start) / ((int64)(a->end_ms - a->start_ms) * ms_scale) *
        (a->end_frame - a->first_frame);
    uint32 index = a->first_frame + (uint32)source;
    unsigned fraction = (unsigned)((source - (uint32)source) * s->device_rate);
    if (index >= a->end_frame) { index = a->end_frame - 1; fraction = 0; }
    if (!MixFrame(s, pcm + i * channels, channels, index, a->end_frame, fraction)) break;
    ++mixed;
  }
  return mixed;
}

unsigned AstSoundLinkMix(AstSoundLink *s, int16 *pcm, unsigned frames, unsigned channels) {
  if (!s->file || s->failed || s->clock_ticks < 0 || (channels != 1 && channels != 2)) return 0;
  if (s->mapped) return MixMapped(s, pcm, frames, channels);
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
    if (!MixFrame(s, pcm + i * channels, channels, index, s->frames, fraction)) break;
    ++mixed;
  }
  return mixed;
}

void AstSoundLinkClose(AstSoundLink *s) {
  if (s->file) fclose(s->file);
  free(s->segments);
  memset(s, 0, sizeof(*s));
}
