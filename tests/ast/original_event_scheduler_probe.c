// Original bank $8C activation/update; execute every actual handler body.
// Device inputs are explicit synthetic fixtures, not recovered live broadcasts.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_broadcast.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); abort(); } } while (0)
static uint8_t ram[0x20000], rom[0x100000];
extern uint8 g_ram[0x20000];
#define native_ram g_ram
static unsigned pc, minsp;
static unsigned mul_a, mul_product;
static uint8_t ref_sram[0x4000], native_sram[0x4000];
static unsigned ref_reads, ref_writes, native_reads, native_writes;
static uint8_t ref_radio, native_radio;
static uint8_t RadioRead(void *context, uint16_t address) {
  (void)context; CHECK(address == 0x2197); native_reads++; return native_radio;
}
static void RadioWrite(void *context, uint16_t address, uint8_t value) {
  (void)context; CHECK(address == 0x2197 && native_reads == native_writes + 1);
  native_writes++; native_radio = value;
}
static const AstBroadcastIo io = {NULL, RadioRead, RadioWrite};
static AstEventTables tables;
static AstEventContext event = {&tables, native_sram, sizeof(native_sram), &io};
static unsigned act_root, update_root, handlers[4][2][16], masks[4][60], delays[4][60], jumps[4];
typedef struct Trace { unsigned bit, mask, delay, count; } Trace;
static Trace rt[16], nt[16];
static unsigned rn, nn;
void __wrap_HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }
static unsigned Get(const uint8_t *p, unsigned a) { return p[a] | p[a + 1] << 8; }
static void Put(uint8_t *p, unsigned a, unsigned v) { p[a] = v; p[a + 1] = v >> 8; }
static unsigned Word(unsigned a) { CHECK((a & 65535) >= 0x8000); return Get(rom, Offset(a)); }
static unsigned BankWord(unsigned a) { return Word(0x8c0000 | a); }
uint8_t __real_snes_cpuRead(Snes *, uint32_t);
uint8_t __wrap_snes_cpuRead(Snes *s, uint32_t a) {
  if (s) return __real_snes_cpuRead(s, a); unsigned b = a >> 16, o = a & 65535;
  if (b >= 0x10 && b <= 0x12 && o >= 0x5000 && o < 0x6000)
    return ref_sram[(b - 0x10) * 0x1000 + o - 0x5000];
  if ((b & 127) < 0x40 && o == 0x2197) { ref_reads++; return ref_radio; }
  if (b == 0x7e || b == 0x7f) return ram[a - 0x7e0000];
  if ((b & 127) < 0x40 && o < 0x2000) return ram[o];
  if ((b & 127) < 0x40 && o == 0x4216) return mul_product;
  if ((b & 127) < 0x40 && o == 0x4217) return mul_product >> 8;
  CHECK(o >= 0x8000 && Offset(a) < sizeof(rom)); return rom[Offset(a)];
}
void __real_snes_cpuWrite(Snes *, uint32_t, uint8_t);
void __wrap_snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  if (s) { __real_snes_cpuWrite(s, a, v); return; } unsigned b = a >> 16, o = a & 65535;
  if (b == 0x7e || b == 0x7f) { ram[a - 0x7e0000] = v; return; }
  if ((b & 127) < 0x40 && o == 0x2197) {
    CHECK(ref_reads == ref_writes + 1); ref_writes++; ref_radio = v; return;
  }
  if ((b & 127) < 0x40 && o == 0x4202) { mul_a = v; return; }
  if ((b & 127) < 0x40 && o == 0x4203) { mul_product = mul_a * v; return; }
  CHECK((b & 127) < 0x40 && o < 0x2000); ram[o] = v;
}
static Trace Record(uint8_t *p, unsigned bit) {
  Trace t = {bit, Get(p, 0x4d7), Get(p, 0x4d9), Get(p, 0x1e20 + 2 * (15 - bit))}; return t;
}
static unsigned Run(unsigned entry, unsigned x, bool local, int activation, unsigned ep) {
  Cpu c = {0}; c.i = 1; c.k = 0x8c; c.db = local ? 0x8c : 0x80;
  c.pc = entry; c.x = x; c.sp = local ? 0x1fd : 0x1fc; minsp = c.sp;
  Put(ram, local ? 0x1fe : 0x1fd, 0x7fff); if (!local) ram[0x1ff] = 1;
  unsigned n = 0; rn = 0;
  while (!(c.k == (local ? 0x8c : 1) && c.pc == 0x8000) && n < 5000) {
    pc = c.k << 16 | c.pc; cpu_runOpcode(&c); n++;
    if (c.sp < minsp) minsp = c.sp;
    if (!local && pc == (0x8c0000 | (activation ? act_root + 0x56 : jumps[ep]))) {
      unsigned bit = 15 - c.x / 2;
      CHECK(c.x <= 30 && !(c.x & 1) && rn < 16 && c.pc == handlers[ep][activation][bit]);
      rt[rn++] = Record(ram, bit);
    }
  }
  CHECK(n < 5000 && c.sp == 0x1ff); return n;
}
static bool TestHandler(uint8_t *p, unsigned bit, bool activation, void *context) {
  unsigned ep = Get(p, 0x2b2) / 2; (void)context;
  CHECK(nn < 16); nt[nn++] = Record(p, bit);
  (void)ep;
  return AstBroadcast_NativeEvent(p, bit, activation, &event);
}
static void Compare(bool full) {
  CHECK(ref_radio == native_radio && ref_reads == native_reads && ref_writes == native_writes);
  CHECK(!memcmp(ram + 0xf2db, native_ram + 0xf2db, 2));
  CHECK(!memcmp(ram + 0xf2e5, native_ram + 0xf2e5, 2));
  CHECK(!memcmp(ram + 0x1e86, native_ram + 0x1e86, 2));
  CHECK(rn == nn && !memcmp(rt, nt, rn * sizeof(Trace)));
  CHECK(!memcmp(ram + 0x4d7, native_ram + 0x4d7, 10));
  if (memcmp(ram, native_ram, 2)) { fprintf(stderr,"DP0 %04x != %04x\n", Get(ram,0), Get(native_ram,0)); abort(); }
  CHECK(!memcmp(ram + 0x10, native_ram + 0x10, 3));
  CHECK(ram[0x12d] == native_ram[0x12d]);
  CHECK(!memcmp(ram + 0x1e00, native_ram + 0x1e00, 0x60));
  CHECK(!memcmp(ram + 0xf36e, native_ram + 0xf36e, 7));
  CHECK(!memcmp(ram + 0xf420, native_ram + 0xf420, 2));
  if (full) {
    // Original activation uses direct-page pointers $02..05; native uses
    // extracted data. Only these and the actual CPU call stack are excluded.
    if (!memcmp(ram, native_ram, 2) && !memcmp(ram + 6, native_ram + 6, minsp + 1 - 6) &&
        !memcmp(ram + 0x200, native_ram + 0x200, sizeof(ram) - 0x200)) return;
    for (unsigned i = 0; i < sizeof(ram); i++) {
      if ((i >= 2 && i < 6) || (i > minsp && i <= 0x1ff)) continue;
      if (ram[i] != native_ram[i]) { fprintf(stderr, "WRAM %05x: %02x != %02x\n", i, ram[i], native_ram[i]); abort(); }
    }
  }
}
static void Init(unsigned ep, unsigned minute, unsigned pattern) {
  ref_reads = ref_writes = native_reads = native_writes = 0;
  ref_radio = native_radio = pattern * 17;
  memset(ref_sram, 0, sizeof(ref_sram)); memset(native_sram, 0, sizeof(native_sram));
  ref_sram[0x2412] = native_sram[0x2412] = pattern * 31;
  memset(ram, 0, sizeof(ram)); Put(ram, 0x2b2, ep * 2); ram[0x1ffff] = minute;
  for (unsigned i = 0; i < 16; i++) {
    unsigned a = (pattern + i) % 4;
    Put(ram, 0x1e00 + i * 2, (pattern >> 2) & 1);
    Put(ram, 0x1e20 + i * 2, a == 2 ? 2 : a == 3 ? 1 : 0);
    Put(ram, 0x1e40 + i * 2, a == 1 || a == 2 ? 1 : 0);
  }
  ram[0xf36e] = 40; ram[0xf36f] = 24;
  memcpy(native_ram, ram, sizeof(ram));
}
int main(int argc, char **argv) {
  CHECK(argc == 4); FILE *f = fopen(argv[1], "rb");
  CHECK(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF); fclose(f);
  CHECK(AstBroadcast_ExtractEventTables(rom, sizeof(rom), &tables));
  unsigned actual = atoi(argv[3]) - 1; CHECK(actual < 4);
  size_t asize; uint8 *assets = ReadWholeFile(argv[2], &asize);
  CHECK(assets && ZeldaInstallAssetPack(assets, asize));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  CHECK(Sprite_ConfigureAst(rom, sizeof(rom), actual + 1, false));
  CHECK(ZeldaConfigureAstCampaign(rom, sizeof(rom), actual + 1));
  CHECK(ZeldaAstOriginalCampaign());
  act_root = Word(0x808aad); update_root = Word(0x808aba);
  unsigned ht = BankWord(act_root + 0x4d), mt = BankWord(act_root + 7), dt = BankWord(act_root + 12), ut = BankWord(update_root + 7);
  unsigned cases = 0; unsigned long long steps = 0;
  for (unsigned e = 0; e < 4; e++) {
    unsigned h = BankWord(ht + 2 * e); jumps[e] = BankWord(ut + 2 * e) + 17;
    CHECK(BankWord(jumps[e] + 1) == h + 32);
    for (unsigned m = 0; m < 60; m++) { masks[e][m] = BankWord(BankWord(mt + 2 * e) + 2 * m); delays[e][m] = BankWord(BankWord(dt + 2 * e) + 2 * m); }
    for (unsigned a = 0; a < 2; a++) for (unsigned b = 0; b < 16; b++) {
      unsigned x = 2 * (15 - b); handlers[e][a][b] = BankWord(h + x + (a ? 0 : 32));
      for (unsigned m = 0; m < 60; m++) for (unsigned pattern = 0; pattern < 8; pattern++) {
        Init(e, m, pattern); Put(ram, 0x4d9, pattern == 7 ? 65535 : pattern);
        if (pattern & 4) { ram[0xf420] = 1; ram[0xf421] = 32; ram[0xf36e] = 160; ram[0xf36f] = 120; }
        memcpy(native_ram, ram, sizeof(ram));
        CHECK(AstBroadcast_NativeEvent(native_ram, b, a, &event));
        steps += Run(handlers[e][a][b], x, true, 0, e); nn = 0; Compare(true); cases++;
      }
    }
  }
  printf("direct,%u,%llu\n", cases, steps);
  // Target the actual weather state machine rather than only the default
  // zero-module fixtures in the original traversal matrix.
  static const unsigned modes[][4] = {
    {0,0,0,0}, {4,0,0,0}, {12,0,0,0}, {5,0,0,0}, {5,1,0,0},
    {7,0,0,0}, {7,1,0,0}, {10,7,0,0}, {10,10,0,7}, {10,10,0,8},
    {10,10,0,9}, {10,10,0,0}, {10,10,0,0x107}, {10,0,5,0},
    {10,2,7,0}, {10,0,3,0}, {3,0,0,0}, {22,1,0,0},
  };
  static const unsigned weather_values[] = {0,1,2,3,0x7fff,0x8000,0xffff};
  cases = 0; steps = 0;
  for (unsigned e = 0; e < 2; e++) for (unsigned m = 0; m < 60; m++)
    for (unsigned mode = 0; mode < sizeof(modes)/sizeof(*modes); mode++)
      for (unsigned w = 0; w < sizeof(weather_values)/sizeof(*weather_values); w++) {
        Init(e, m, w); ram[0x10] = modes[mode][0]; ram[0x11] = modes[mode][1];
        ram[0x12] = 0x5a; ram[0x10c] = modes[mode][2];
        Put(ram, 0x200, modes[mode][3]); Put(ram, 0x4db, weather_values[w]);
        Put(ram, 0, 0x1234); Put(ram, 0x4dd, 0x1234); Put(ram, 0x4df, 0x5678);
        ram[0x12d] = 0x77; ram[0x12e] = 0x88;
        memcpy(native_ram, ram, sizeof(ram));
        CHECK(AstBroadcast_NativeEvent(native_ram, 2, false, &event));
        steps += Run(handlers[e][0][2], 26, true, 0, e); nn = 0; Compare(true); cases++;
      }
  printf("weather_branches,%u,%llu\n", cases, steps);
  // Exercise the full cross-bank word read, including high WRAM mirror byte.
  static const unsigned stage_counts[] = {0,1,2,0x100,0xffff};
  cases = 0; steps = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned m = 0; m < 60; m++)
    for (unsigned high = 0; high < 3; high++)
      for (unsigned c = 0; c < sizeof(stage_counts)/sizeof(*stage_counts); c++) {
        Init(e, m, c); ram[0] = high == 2 ? 255 : high;
        Put(ram, 0x1e30, stage_counts[c]); Put(ram, 0x1e10, 0xbeef);
        memcpy(native_ram, ram, sizeof(ram));
        CHECK(AstBroadcast_NativeEvent(native_ram, 7, false, &event));
        steps += Run(handlers[e][0][7], 16, true, 0, e); nn = 0; Compare(true); cases++;
      }
  printf("stage_boundaries,%u,%llu\n", cases, steps);
  static const unsigned fairy_modules[] = {3,5,7,0,4,12,22};
  static const unsigned fairy_counts[] = {0,1,300};
  static const unsigned fairy_active[] = {1,2,0x55ff,0x5502};
  cases = 0; steps = 0; unsigned spawns = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned mi = 0; mi < 7; mi++)
    for (unsigned sl = 0; sl <= 16; sl++) for (unsigned gr = 0; gr <= 30; gr++) {
      Init(e, 25, 0);
      for (unsigned i = 0xb00; i < 0xf80; i++) ram[i] = (i * 17 + sl + gr) & 255;
      for (unsigned i = 0x1f800; i < 0x1fa60; i++) ram[i] = (i * 13 + sl + gr) & 255;
      for (unsigned i = 0; i < 16; i++) ram[0xdd0+i] = i == sl ? 0 : 9;
      for (unsigned i = 0; i < 30; i++) ram[0x1f800+i] = i == gr ? 0 : 1;
      ram[0x10] = fairy_modules[mi]; ram[0x1b] = (sl + gr) & 1;
      ram[0xee] = sl & 1; Put(ram, 0xe2, sl & 1 ? 0xffe0 : 0x1280);
      Put(ram, 0xe8, gr & 1 ? 0xffd0 : 0x23e0);
      Put(ram, 0x1e38, fairy_counts[(sl+gr)%3]);
      Put(ram, 0x1e58, fairy_active[(sl+gr)%4]);
      memcpy(native_ram, ram, sizeof(ram));
      CHECK(AstBroadcast_NativeEvent(native_ram, 3, false, &event));
      steps += Run(handlers[e][0][3], 24, true, 0, e); nn = 0; Compare(true);
      CHECK(!memcmp(ram, native_ram, 9));
      if (sl < 16 && mi < 3 && !fairy_counts[(sl+gr)%3]) {
        CHECK(native_ram[0xdd0+sl] == 9 && native_ram[0xe20+sl] == 0xe3);
        unsigned k = gr < 30 ? gr : 0;
        CHECK(native_ram[0x1f800+k] == 10 && !native_ram[0x1f968+k]); spawns++;
      }
      cases++;
    }
  printf("fairy_branches,%u,%llu,spawns=%u\n", cases, steps, spawns);
  cases = 0; steps = 0;
  for (unsigned e = 0; e < 4; e++) {
    memset(ram, 0, sizeof(ram)); Put(ram, 0x2b2, e*2); ram[0x10] = 5;
    Put(ram, 0x1e58, 1); memset(ram+0xdd0, 9, 16);
    memcpy(native_ram, ram, sizeof(ram));
    unsigned sequence_minsp = 0x1ff;
    for (unsigned i = 0; i < 305; i++) {
      if (i == 1 || i == 301) ram[0xdd0+15-(i==301)] = native_ram[0xdd0+15-(i==301)] = 0;
      steps += Run(update_root, 0, false, 0, e); nn = 0;
      // Stack writes from earlier calls remain in RAM. Track their actual
      // lowest address for this consecutive fixture, without copying state.
      if (minsp < sequence_minsp) sequence_minsp = minsp;
      minsp = sequence_minsp;
      CHECK(AstBroadcast_UpdateEvents(native_ram, TestHandler, NULL)); Compare(true);
      if (i == 0) CHECK(Get(native_ram, 0x1e58) == 1 && !Get(native_ram, 0x1e38));
      if (i == 1) CHECK(Get(native_ram, 0x1e58) == 2 && Get(native_ram, 0x1e38) == 300);
      if (i == 301) CHECK(!Get(native_ram, 0x1e58) && Get(native_ram, 0x1e38) == 256);
      cases++;
    }
  }
  printf("fairy_sequence,%u,%llu\n", cases, steps);
  // The two real spell constructors are exercised with legal pool/rotation state.
  cases = 0; steps = 0; unsigned spells = 0;
  static const unsigned states[] = {0,4,0x11,0x17,0x12,1,8,9};
  for (unsigned e = 0; e < 4; e++) for (unsigned frame = 0; frame < 256; frame++)
    for (unsigned pool = 0; pool < 10; pool++) {
      Init(e, 25, 0);
      ram[0x10] = 7; ram[0x5d] = states[frame % 5]; ram[0xf356] = 1;
      ram[0x1a] = frame; ram[0xdd0+15] = 9; ram[0xe20+15] = 0x6b;
      Put(ram, 0x1e34, 0); Put(ram, 0x1e54, 1);
      for (unsigned i = 0x15800; i < 0x15a60; i++) ram[i] = 0x55;
      Put(ram, 0x20, frame & 2 ? 0xfff8 : 0x2350); Put(ram, 0x22, frame & 4 ? 8 : 0x1280);
      Put(ram, 0xe2, 0x1200); Put(ram, 0xe8, frame & 8 ? 0 : 0x2300);
      ram[0xee] = frame & 1; ram[0x476] = frame >> 1 & 1;
      ram[0x3a] = 0xff; ram[0x37a] = ram[0x300] = ram[0x30d] = ram[0x5e] = 0x77;
      ram[0x4d] = ram[0x46] = ram[0x2e] = 0x55;
      ram[0x3c4] = frame % 5; ram[0x372] = frame >> 2 & 1;
      ram[0x32b] = 0x55; ram[0x32c] = 0x6e;
      for (unsigned i = 0; i < 5; i++) ram[0x746+i] = 0xa5;
      for (unsigned i = 0; i < 5; i++) ram[0xc4a+i] = pool == i ? 0 : 1;
      if (pool == 5) ram[0xc4a+4] = frame & 1 ? 0x18 : 0x19;
      if (pool == 6) ram[0xc4a+3] = 0x3c;
      if (pool == 7) ram[0xc4a+1] = 0x13;
      if (pool == 8) ram[0xc4a+2] = 0x1e;
      if (pool == 9) ram[0xc4a] = 0x0a;
      memcpy(native_ram, ram, sizeof(ram));
      CHECK(AstBroadcast_NativeEvent(native_ram, 5, false, &event));
      steps += Run(handlers[e][0][5], 20, true, 0, e); nn = 0; if (memcmp(ram,native_ram,16)) fprintf(stderr,"magic case %u\n",cases); Compare(true);
      CHECK(!memcmp(ram, native_ram, 16));
      CHECK(!Get(native_ram, 0x1e54) && native_ram[0x5d] == (frame & 1 ? 8 : 9));
      if (native_ram[0x112]) spells++;
      cases++;
    }
  printf("magic_cast,%u,%llu,spells=%u\n", cases, steps, spells);
  cases = 0; steps = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned state = 0; state < 8; state++)
    for (unsigned module = 0; module < 8; module++) for (unsigned variant = 0; variant < 32; variant++) {
      Init(e, 25, 0); ram[0x5d] = states[state]; ram[0x10] = module;
      ram[0x11] = variant & 1; ram[0xf356] = variant >> 1 & 1;
      ram[0x301] = variant & 4 ? 0xd3 : 0;
      ram[0x40c] = variant & 8 ? 0xff : 1; ram[0x8a] = variant & 8 ? 0x18 : 1;
      if (variant & 16) { ram[0xdd0] = 9; ram[0xe20] = variant & 2 ? 0x6c : 0x6b; }
      Put(ram, 0x1e34, 0); Put(ram, 0x1e54, 1);
      memcpy(native_ram, ram, sizeof(ram));
      CHECK(AstBroadcast_NativeEvent(native_ram, 5, false, &event));
      steps += Run(handlers[e][0][5], 20, true, 0, e); nn = 0; if (memcmp(ram,native_ram,16)) fprintf(stderr,"magic case %u\n",cases); Compare(true);
      CHECK(!memcmp(ram, native_ram, 16)); cases++;
    }
  printf("magic_guards,%u,%llu\n", cases, steps);
  // Every SRAM low byte, different ignored high bytes, already-selected and
  // unset states. Preserve both bytes of persistent words and exact scratch.
  cases = 0; steps = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned v = 0; v < 256; v++)
    for (unsigned flags = 0; flags < 4; flags++) {
      Init(e, 25, flags);
      ref_sram[0x2412] = native_sram[0x2412] = v;
      ref_sram[0x2413] = native_sram[0x2413] = 255 - v;
      Put(ram, 0xf2db, 0xab00 | (flags & 1 ? tables.selection_mask[e] : 0));
      Put(ram, 0xf2e5, flags & 2 ? 0x5a9b : 0x8003);
      Put(ram, 0, 0x9876); Put(ram, 2, 0x5432);
      memcpy(native_ram, ram, sizeof(ram));
      CHECK(AstBroadcast_NativeEvent(native_ram, 13, true, &event));
      steps += Run(handlers[e][1][13], 4, true, 1, e); nn = 0; Compare(true);
      CHECK(!memcmp(ram, native_ram, 4));
      CHECK(!memcmp(ref_sram, native_sram, sizeof(ref_sram)));
      cases++;
    }
  printf("selection,%u,%llu\n", cases, steps);
  // All wire module identities and receiver byte values, both final-week
  // hardware flags. The native I/O spy checks the original read/write order.
  cases = 0; steps = 0; unsigned mutes = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned m = 0; m < 256; m++)
    for (unsigned v = 0; v < 256; v += 1 + (e != 3 ? 15 : 0))
      for (unsigned flag = 0; flag < 2; flag++) {
        Init(e, 59, 0); ram[0x10] = m; ram[0x11] = v ^ 0x55;
        ram[0xf0b5] = flag ? 8 : 0; Put(ram, 0x1e5c, 0x7eff);
        Put(ram, 0x1e86, 0x5678); ref_radio = native_radio = v;
        memcpy(native_ram, ram, sizeof(ram));
        CHECK(AstBroadcast_NativeEvent(native_ram, 1, false, &event));
        steps += Run(handlers[e][0][1], 28, true, 0, e); nn = 0; Compare(true);
        unsigned mute = e == 3 && !flag && m >= 2 && m != 0x17;
        CHECK(ref_reads == mute && ref_writes == mute);
        CHECK(native_radio == (v | (mute ? 0x80 : 0))); mutes += mute;
        cases++;
      }
  printf("episode_end,%u,%llu,mutes=%u\n", cases, steps, mutes);
  Init(0, 25, 0); AstEventContext missing = event; missing.sram = NULL;
  CHECK(!AstBroadcast_NativeEvent(native_ram, 13, true, &missing));
  CHECK(!memcmp(ram, native_ram, sizeof(ram)));
  // Standalone no-receiver mode has no external output to mute, but still
  // enters the exact ending module. Do not synthesize a register value.
  Init(3, 59, 0); native_ram[0x10] = 5; missing = event; missing.io = NULL;
  CHECK(AstBroadcast_NativeEvent(native_ram, 1, false, &missing));
  CHECK(native_ram[0x10] == 0x17 && !native_reads && !native_writes);



  cases = 0; steps = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned m = 0; m < 60; m++) for (unsigned p = 0; p < 8; p++) {
    Init(e, m, p); steps += Run(act_root, 0, false, 1, e); nn = 0;
    CHECK(AstBroadcast_ActivateEvents(native_ram, masks[e][m], delays[e][m], TestHandler, NULL)); Compare(true); cases++;
    // Synchronize neither state: compare the subsequent update independently.
    steps += Run(update_root, 0, false, 0, e); nn = 0;
    CHECK(AstBroadcast_UpdateEvents(native_ram, TestHandler, NULL)); Compare(false); cases++;
  }
  printf("traversal,%u,%llu\n", cases, steps);
  // All original callbacks execute, with synthetic minutes and no gameplay
  // consumer dispatch. Start in an eligible module; do not advance modules
  // or erase effects behind the scheduler's back.
  Init(actual, 0, 0);
  memset(ram, 0, sizeof(ram)); Put(ram, 0x2b2, actual * 2);
  ram[0xf36e] = 40; ram[0xf36f] = 24; ram[0x10] = 3; ram[0x1b] = 1;
  ram[0xdd0] = 9; ram[0xe20] = 0x6b;
  ref_sram[0x2412] = native_sram[0x2412] = 27 + actual;
  memcpy(native_ram, ram, sizeof(ram)); cases = 0; steps = 0;
  unsigned trace_minsp = 0x1ff;
  for (unsigned m = 0; m < 60; m++) {
    ram[0x1ffff] = native_ram[0x1ffff] = m;
    steps += Run(act_root, 0, false, 1, actual); nn = 0;
    if (minsp < trace_minsp) trace_minsp = minsp;
    CHECK(AstBroadcast_ActivateEvents(native_ram, masks[actual][m], delays[actual][m], TestHandler, NULL)); Compare(false); cases++;
    for (unsigned i = 0; i < 3600; i++) {
      steps += Run(update_root, 0, false, 0, actual); nn = 0;
      CHECK(AstBroadcast_UpdateEvents(native_ram, TestHandler, NULL)); Compare(false); cases++;
      if (minsp < trace_minsp) trace_minsp = minsp;
    }
    minsp = trace_minsp; Compare(true);
    if (!actual && m >= 48 && m <= 52) CHECK(native_ram[0xf36e] == 160);
    if (!actual && m >= 53) CHECK(native_ram[0xf36e] == 40);
  }
  printf("complete_scheduler_trace,%u,%llu,ending_module=%u,mutes=%u\n", cases, steps, native_ram[0x10], native_writes);
  return 0;
}
