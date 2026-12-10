// Replay the original clock routine independently, with only its input bus modeled.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_broadcast.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t ref_ram[0x20000], native_ram[0x20000], rom[0x100000];
static uint8_t raw[kAstBroadcastReplayHeader + kAstBroadcastReplayRecord * 4096];
static unsigned records;
static struct {
  bool pending, ack;
  unsigned pos, status, transmission;
  uint8_t bytes[18];
  uint64_t delivered, acknowledged, superseded;
} bus;
static AstBroadcastReplay replay;
static unsigned long long instructions, comparisons;
static unsigned read_count, write_count;
static void Put(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static unsigned Get(const uint8_t *p) { return p[0] | p[1] << 8; }
void HookedFunctionRts(int l) { (void)l; abort(); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  unsigned bank = a >> 16, off = a & 65535;
  if (bank == 0x7e || bank == 0x7f) return ref_ram[a - 0x7e0000];
  if ((bank & 127) < 0x40 && off < 0x2000) return ref_ram[off];
  if (!bank && off >= 0x218e && off <= 0x2193) {
    read_count++;
    switch (off) {
    case 0x2190: return bus.pending ? 0x80 : 0;
    case 0x218e: return bus.transmission;
    case 0x218f: return bus.transmission >> 8;
    case 0x2193: return bus.status;
    case 0x2192: assert(bus.pending && bus.pos < sizeof(bus.bytes)); return bus.bytes[bus.pos++];
    default: abort();
    }
  }
  size_t pos = (bank & 127) * 32768u + (off & 32767);
  assert(off >= 0x8000 && pos < sizeof(rom));
  return rom[pos];
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  unsigned bank = a >> 16, off = a & 65535;
  if (bank == 0x7e || bank == 0x7f) { ref_ram[a - 0x7e0000] = v; return; }
  if ((bank & 127) < 0x40 && off < 0x2000) { ref_ram[off] = v; return; }
  assert(!bank && v == 1 && bus.pending);
  write_count++;
  if (off == 0x2191) { assert(!bus.ack); bus.ack = true; }
  else { assert(off == 0x2192 && bus.ack); bus.ack = bus.pending = false; bus.acknowledged++; }
}
static void Header(unsigned episode, unsigned kind) {
  memcpy(raw, "ASTPKT1\n", 8);
  raw[8] = kind; raw[9] = episode; Put(raw + 10, 0x2345);
  records = 0;
}
static uint8_t *Append(unsigned ordinal, unsigned mode, unsigned minute, unsigned hour) {
  assert(records < 4096);
  uint8_t *r = raw + kAstBroadcastReplayHeader + records++ * kAstBroadcastReplayRecord;
  memset(r, 0, kAstBroadcastReplayRecord);
  for (unsigned i = 0; i < 4; i++) r[i] = ordinal >> (8*i);
  Put(r + 4, mode == 1 ? 0x2344 : mode == 2 ? 0x2245 : 0x2345);
  r[6] = mode == 3 ? 4 : mode == 4 ? 8 : mode == 5 ? 12 : 0x80;
  uint8_t *p = r + 7;
  for (unsigned i = 0; i < 5; i++) p[i] = ordinal + i;
  p[5] = mode == 6 ? 2 : 1; p[6] = mode == 7 ? 2 : 1;
  if (mode >= 8 && mode <= 10) p[mode - 1] = 1;
  p[10] = 0x48; p[11] = minute; p[12] = hour; p[13] = 0xab;
  p[14] = 0x35; p[15] = 0x72; p[16] = 0xef; p[17] = 0x19;
  return r;
}
static size_t Size(void) { return kAstBroadcastReplayHeader + records * kAstBroadcastReplayRecord; }
static void Init(unsigned minute, unsigned ticks, unsigned flag, unsigned high) {
  memset(ref_ram, 0x39, sizeof(ref_ram));
  ref_ram[0] = high; ref_ram[0x1ffff] = minute;
  Put(ref_ram + 0x1fffa, ticks); Put(ref_ram + 0x1fffc, flag);
  Put(ref_ram + 0x1fff7, 0x2345);
  memcpy(native_ram, ref_ram, sizeof(ref_ram));
  memset(&bus, 0, sizeof(bus));
  assert(AstBroadcastReplay_Init(&replay, raw, Size()));
}
// Independent source fixture delivers a packet directly, without invoking native
// replay parsing or inspecting its cursor. Ref CPU does the actual port reads.
static void Deliver(unsigned mode, unsigned minute, unsigned hour, unsigned ordinal) {
  if (bus.pending) bus.superseded++;
  bus.pending = true; bus.delivered++; bus.pos = 0;
  bus.transmission = mode == 1 ? 0x2344 : mode == 2 ? 0x2245 : 0x2345;
  bus.status = mode == 3 ? 4 : mode == 4 ? 8 : mode == 5 ? 12 : 0x80;
  memset(bus.bytes, 0, sizeof(bus.bytes));
  for (unsigned i = 0; i < 5; i++) bus.bytes[i] = ordinal+i;
  bus.bytes[5] = mode == 6 ? 2 : 1; bus.bytes[6] = mode == 7 ? 2 : 1;
  if (mode >= 8 && mode <= 10) bus.bytes[mode-1] = 1;
  bus.bytes[10] = 0x48; bus.bytes[11] = minute; bus.bytes[12] = hour;
  bus.bytes[13] = 0xab; bus.bytes[14] = 0x35; bus.bytes[15] = 0x72;
  bus.bytes[16] = 0xef; bus.bytes[17] = 0x19;
}
static void CheckAll(void) {
  assert(!memcmp(ref_ram, native_ram, 0x1f9));
  assert(!memcmp(ref_ram+0x200, native_ram+0x200, 0x20000-0x200));
}
static void Step(void) {
  Cpu c = {0}; c.i = 1; c.k = 0x80; c.db = 0x80; c.mf = c.xf = true;
  c.pc = 0xf836; c.sp = 0x1fc;
  Put(ref_ram + 0x1fd, 0x7fff); ref_ram[0x1ff] = 1;
  unsigned n = 0; read_count = write_count = 0;
  while (!(c.k == 1 && c.pc == 0x8000) && n < 1000) {
    cpu_runOpcode(&c); n++; assert(c.sp >= 0x1f8);
  }
  assert(n < 1000 && c.sp == 0x1ff && read_count >= 1);
  uint64_t previous = replay.acknowledged;
  AstBroadcastReplay_Poll(&replay, native_ram);
  assert(!memcmp(ref_ram + 0x1fff0, native_ram + 0x1fff0, 16));
  assert(ref_ram[0] == native_ram[0]);
  assert(replay.acknowledged == bus.acknowledged && replay.offered == bus.delivered && replay.superseded == bus.superseded);
  assert(replay.pending == bus.pending && replay.cursor == bus.pos && !replay.ack_started);
  assert(write_count == 2*(replay.acknowledged - previous));
  assert(replay.offered == replay.acknowledged + replay.superseded + replay.pending);
  comparisons++; instructions += n;
}
static void Parser(unsigned week) {
  Header(week, kAstBroadcastSynthetic); Append(0, 0, 59, 23); Append(42, 1, 6, 18);
  AstBroadcastReplay r, old;
  assert(AstBroadcastReplay_Init(&r, raw, Size()));
  old = r;
  assert(r.count == 2 && r.episode == week && r.channel == 0x2345);
  for (size_t n = 0; n < Size(); n++) {
    if (n == kAstBroadcastReplayHeader || n == kAstBroadcastReplayHeader+kAstBroadcastReplayRecord) continue;
    assert(!AstBroadcastReplay_Init(&r, raw, n)); assert(!memcmp(&old, &r, sizeof(r)));
  }
  raw[0] ^= 1; assert(!AstBroadcastReplay_Init(&r, raw, Size())); raw[0] ^= 1;
  raw[8] = 0; assert(!AstBroadcastReplay_Init(&r, raw, Size())); raw[8] = 3; assert(!AstBroadcastReplay_Init(&r, raw, Size())); raw[8] = 2;
  raw[9] = 0; assert(!AstBroadcastReplay_Init(&r, raw, Size())); raw[9] = 5; assert(!AstBroadcastReplay_Init(&r, raw, Size())); raw[9] = week;
  raw[kAstBroadcastReplayHeader+kAstBroadcastReplayRecord] = 0; assert(!AstBroadcastReplay_Init(&r, raw, Size()));
  raw[kAstBroadcastReplayHeader+kAstBroadcastReplayRecord] = 42;
  raw[kAstBroadcastReplayHeader+7+11] = 60; assert(!AstBroadcastReplay_Init(&r, raw, Size()));
  raw[kAstBroadcastReplayHeader+7+11] = 59; raw[kAstBroadcastReplayHeader+7+12] = 24; assert(!AstBroadcastReplay_Init(&r, raw, Size()));
  raw[kAstBroadcastReplayHeader+7+12] = 23;
  assert(AstBroadcastReplay_Init(&r, raw, Size()) && r.kind == kAstBroadcastReconstruction);
  AstBroadcastIo io = AstBroadcastReplay_Io(&r);
  for (unsigned v = 0; v < 256; v++) { io.write(io.context, 0x2197, v); assert(io.read(io.context, 0x2197) == v); }
  assert(!r.pending && !r.acknowledged && !r.polls && !r.next);
  assert(!AstBroadcastReplay_Init(NULL, raw, Size()) && !AstBroadcastReplay_Init(&r, NULL, Size()));
}
int main(int argc, char **argv) {
  assert(argc == 3 || (argc == 4 && !strcmp(argv[3], "--invalid-retune")));
  FILE *f = fopen(argv[1], "rb"); assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF); fclose(f);
  unsigned week = atoi(argv[2]); assert(week >= 1 && week <= 4);
  Parser(week);
  if (argc == 4) {
    Header(week, kAstBroadcastSynthetic); Append(0, 1, 255, 255);
    Init(6, 3600, 0, 0);
    // An out-of-contract retune must not expose the foreign invalid clock.
    Put(native_ram + 0x1fff7, 0x2344);
    puts("invalid-retune fixture armed"); fflush(stdout);
    AstBroadcastReplay_Poll(&replay, native_ram);
    return 0;
  }

  static const unsigned timers[] = {0, 1, 2, 3599, 3600, 3660, 65535};
  static const unsigned flags[] = {0, 1, 0x100, 0x101};
  for (unsigned mode=0; mode<11; mode++) for (unsigned minute=0; minute<60; minute+=3)
    for (unsigned t=0; t<sizeof(timers)/sizeof(*timers); t++) for (unsigned s=0; s<4; s++) for (unsigned high=0;high<2;high++) {
      Header(week,kAstBroadcastSynthetic); Append(0,mode,(minute+3)%60,18); Append(2,0,minute,18);
      Init(minute,timers[t],flags[s],high?255:0);
      Deliver(mode,(minute+3)%60,18,0); Step(); Step(); Deliver(0,minute,18,2); Step(); CheckAll();
    }
  printf("week=%u boundary_calls=%llu instructions=%llu\n",week,comparisons,instructions);
  // The clock checks the transmission ID before it reads any payload bytes.
  // Foreign packets may contain arbitrary time bytes, even with a clock header.
  unsigned long long foreign_before = comparisons;
  for (unsigned mode = 1; mode <= 2; mode++) for (unsigned v = 0; v < 256; v++) {
    unsigned hour = (v * 73 + 19) & 255;
    Header(week, kAstBroadcastSynthetic);
    Append(0, mode, v, hour); Append(2, 0, 6, 18);
    Init(5, 3, 0, 0);
    Deliver(mode, v, hour, 0); Step();
    assert(read_count == 3 && write_count == 0 && replay.pending && replay.cursor == 0);
    Step();
    assert(read_count == 3 && write_count == 0 && replay.pending && replay.cursor == 0);
    Deliver(0, 6, 18, 2); Step(); CheckAll();
    assert(replay.superseded == 1 && replay.acknowledged == 1 && !replay.pending);
  }
  printf("week=%u foreign_payload_calls=%llu\n", week, comparisons - foreign_before);

  // Full hour of logical polls, explicit synthetic timestamps. A foreign packet
  // remains pending until the next arrival replaces it. Invalid packets are acked.
  Header(week,kAstBroadcastReconstruction);
  for (unsigned i=0;i<216000;i+=97) Append(i,(i/97)%11,i/3600,18);
  Init(0,3600,0,0);
  unsigned long long before=comparisons, oldsteps=instructions;
  for (unsigned i=0;i<216000;i++) {
    if (!(i%97)) Deliver((i/97)%11,i/3600,18,i);
    Step(); if (!(i%1024)) CheckAll();
  }
  CheckAll(); assert(replay.polls==216000 && replay.next==records && replay.superseded && replay.acknowledged);
  printf("week=%u timeline_calls=%llu instructions=%llu offered=%llu acknowledged=%llu superseded=%llu pending=%u\n",week,comparisons-before,instructions-oldsteps,(unsigned long long)replay.offered,(unsigned long long)replay.acknowledged,(unsigned long long)replay.superseded,replay.pending);
  return 0;
}
