// Independent original $80:F836 routine comparison. Mock only the BS-X ports.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_broadcast.h"
#include <assert.h>

static uint8_t ref_ram[0x20000], native_ram[0x20000];
static uint8_t rom[0x100000];

typedef struct Bus {
  uint8_t ready, status, packet[18];
  uint16_t transmission;
  unsigned cursor, count;
  uint32_t trace[32];
} Bus;
static Bus ref_bus, native_bus;

static void Trace(Bus *b, uint16_t a, uint8_t v, bool write) {
  assert(b->count < 32);
  b->trace[b->count++] = (uint32_t)a << 9 | (uint32_t)write << 8 | v;
}
static uint8_t Read(void *context, uint16_t a) {
  Bus *b = context;
  uint8_t v;
  switch (a) {
    case 0x2190: v = b->ready; break;
    case 0x218e: v = b->transmission; break;
    case 0x218f: v = b->transmission >> 8; break;
    case 0x2193: v = b->status; break;
    case 0x2192: assert(b->cursor < 18); v = b->packet[b->cursor++]; break;
    default: abort();
  }
  Trace(b, a, v, false);
  return v;
}
static void Write(void *context, uint16_t a, uint8_t v) {
  assert((a == 0x2191 || a == 0x2192) && v == 1);
  Trace(context, a, v, true);
}
void HookedFunctionRts(int l) { (void)l; abort(); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  unsigned bank = a >> 16, off = a & 65535;
  if (bank == 0x7e || bank == 0x7f) return ref_ram[a - 0x7e0000];
  if ((bank & 127) < 0x40 && off < 0x2000) return ref_ram[off];
  if (!bank && off >= 0x218e && off <= 0x2193) return Read(&ref_bus, off);
  size_t pos = (bank & 127) * 32768u + (off & 32767);
  assert(off >= 0x8000 && pos < sizeof(rom));
  return rom[pos];
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  unsigned bank = a >> 16, off = a & 65535;
  if (bank == 0x7e || bank == 0x7f) { ref_ram[a - 0x7e0000] = v; return; }
  if ((bank & 127) < 0x40 && off < 0x2000) { ref_ram[off] = v; return; }
  assert(!bank); Write(&ref_bus, off, v);
}
static void Put(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static unsigned Get(const uint8_t *p) { return p[0] | p[1] << 8; }
static void Init(unsigned minute, unsigned ticks, unsigned flag, unsigned high) {
  memset(ref_ram + 0x1fff0, 0x55, 16);
  ref_ram[0] = high;
  ref_ram[0x1ffff] = minute;
  Put(ref_ram + 0x1fffa, ticks);
  Put(ref_ram + 0x1fffc, flag);
  Put(ref_ram + 0x1fff7, 0x2345);
  memcpy(native_ram, ref_ram, sizeof(ref_ram));
}
static Bus Packet(unsigned mode, unsigned minute) {
  Bus b = {0};
  b.ready = mode != 0 ? 0x80 : 0;
  b.transmission = mode == 1 ? 0x2344 : mode == 2 ? 0x2245 : 0x2345;
  b.status = mode == 3 ? 4 : mode == 4 ? 8 : mode == 5 ? 12 : 0x80;
  b.packet[5] = mode == 6 ? 2 : 1;
  b.packet[6] = mode == 7 ? 2 : 1;
  if (mode >= 8 && mode <= 10) b.packet[mode - 1] = 1;
  b.packet[11] = mode == 11 ? minute : (minute + 3) & 255;
  b.packet[12] = 18; b.packet[14] = 0x35; b.packet[15] = 0x72; b.packet[17] = 0x19;
  return b;
}
static unsigned Step(Bus b, bool no_io) {
  ref_bus = native_bus = b;
  Cpu c = {0};
  c.i = 1; c.k = 0x80; c.db = 0x80; c.mf = c.xf = true;
  c.pc = 0xf836; c.sp = 0x1fc;
  Put(ref_ram + 0x1fd, 0x7fff); ref_ram[0x1ff] = 1;
  unsigned n = 0;
  while (!(c.k == 1 && c.pc == 0x8000) && n < 1000) { cpu_runOpcode(&c); n++; }
  assert(n < 1000 && c.sp == 0x1ff);
  AstBroadcastIo io = { &native_bus, Read, Write };
  AstBroadcast_PollClock(native_ram, no_io ? NULL : &io);
  assert(!memcmp(ref_ram + 0x1fff0, native_ram + 0x1fff0, 16));
  assert(ref_ram[0] == native_ram[0]);
  if (no_io) { assert(ref_bus.count == 1 && native_bus.count == 0); }
  else {
    assert(ref_bus.count == native_bus.count && ref_bus.cursor == native_bus.cursor);
    assert(!memcmp(ref_bus.trace, native_bus.trace, ref_bus.count * sizeof(uint32_t)));
  }
  return n;
}
static void CheckUnrelated(void) {
  // Only the CPU call stack and the observed clock state can differ.
  assert(!memcmp(ref_ram, native_ram, 0x100));
  assert(!memcmp(ref_ram + 0x200, native_ram + 0x200, 0x1fff0 - 0x200));
}
int main(int argc, char **argv) {
  assert(argc == 2);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF);
  fclose(f);
  const unsigned timers[] = {0, 1, 2, 300, 3599, 3600, 3660, 65535};
  const unsigned flags[] = {0, 1, 0x100, 0x101};
  unsigned cases = 0; unsigned long long steps = 0;
  for (unsigned mode = 0; mode < 13; mode++)
    for (unsigned m = 0; m < 256; m++)
      for (unsigned t = 0; t < sizeof(timers)/sizeof(*timers); t++)
        for (unsigned s = 0; s < sizeof(flags)/sizeof(*flags); s++)
          for (unsigned h = 0; h < 2; h++) {
            Init(m, timers[t], flags[s], h ? 255 : 0);
            steps += Step(Packet(mode, m), false); cases++;
          }
  CheckUnrelated();
  printf("boundary,%u,%llu\n", cases, steps);
  Init(0, 3600, 0, 0); steps = 0;
  for (unsigned i = 0; i < 60 * 3600; i++) {
    steps += Step(Packet(0, 0), true);
    assert(native_ram[0x1ffff] == (i + 1) / 3600);
    assert(Get(native_ram + 0x1fffa) == 3600 - (i + 1) % 3600);
  }
  CheckUnrelated(); printf("absent_60_minutes,%u,%llu\n", 60 * 3600, steps);
  Init(0, 1, 0, 0); steps = 0;
  for (unsigned i = 0; i < 60 * 3600; i++) {
    // Deliberately synthetic packet arrivals, not recovered broadcast timing.
    Bus b = Packet(i % 3599 == 0 ? 11 : i % 53 == 0 ? 8 : 0, i / 3600);
    steps += Step(b, false);
  }
  CheckUnrelated(); printf("mixed_60_minutes,%u,%llu\n", 60 * 3600, steps);
  return 0;
}
