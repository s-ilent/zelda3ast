// Original bank $8C activation/update; actual supported handlers and explicit
// RTS stubs ONLY at unsupported callback boundaries in the traversal test.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_broadcast.h"
#include <assert.h>
#include "src/sprite.h"
static uint8_t ram[0x20000], rom[0x100000];
uint8 g_ram[0x20000];
#define native_ram g_ram
static unsigned stubpc, pc, minsp;
static unsigned mul_a, mul_product;
static bool supported[4][2][16];
static AstEventTables tables;
static unsigned act_root, update_root, handlers[4][2][16], masks[4][60], delays[4][60], jumps[4];
typedef struct Trace { unsigned bit, mask, delay, count; } Trace;
static Trace rt[16], nt[16];
static unsigned rn, nn;
void HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }
static unsigned Get(const uint8_t *p, unsigned a) { return p[a] | p[a + 1] << 8; }
static void Put(uint8_t *p, unsigned a, unsigned v) { p[a] = v; p[a + 1] = v >> 8; }
static unsigned Word(unsigned a) { assert((a & 65535) >= 0x8000); return Get(rom, Offset(a)); }
static unsigned BankWord(unsigned a) { return Word(0x8c0000 | a); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s; unsigned b = a >> 16, o = a & 65535;
  if (stubpc && a == stubpc) return 0x60;
  if (b == 0x7e || b == 0x7f) return ram[a - 0x7e0000];
  if ((b & 127) < 0x40 && o < 0x2000) return ram[o];
  if ((b & 127) < 0x40 && o == 0x4216) return mul_product;
  if ((b & 127) < 0x40 && o == 0x4217) return mul_product >> 8;
  assert(o >= 0x8000 && Offset(a) < sizeof(rom)); return rom[Offset(a)];
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s; unsigned b = a >> 16, o = a & 65535;
  if (b == 0x7e || b == 0x7f) { ram[a - 0x7e0000] = v; return; }
  if ((b & 127) < 0x40 && o == 0x4202) { mul_a = v; return; }
  if ((b & 127) < 0x40 && o == 0x4203) { mul_product = mul_a * v; return; }
  assert((b & 127) < 0x40 && o < 0x2000); ram[o] = v;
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
      assert(c.x <= 30 && !(c.x & 1) && rn < 16 && c.pc == handlers[ep][activation][bit]);
      rt[rn++] = Record(ram, bit);
      if (!supported[ep][activation][bit]) {
        stubpc = c.k << 16 | c.pc; cpu_runOpcode(&c); stubpc = 0; n++;
      }
    }
  }
  assert(n < 5000 && c.sp == 0x1ff); return n;
}
static bool TestHandler(uint8_t *p, unsigned bit, bool activation, void *context) {
  unsigned ep = Get(p, 0x2b2) / 2; (void)context;
  assert(nn < 16); nt[nn++] = Record(p, bit);
  bool ok = AstBroadcast_NativeEvent(p, bit, activation, &tables);
  assert(ok == supported[ep][activation][bit]);
  return true; // reference also stubs unsupported bodies, test traversal ONLY
}
static void Compare(bool full) {
  assert(rn == nn && !memcmp(rt, nt, rn * sizeof(Trace)));
  assert(!memcmp(ram + 0x4d7, native_ram + 0x4d7, 10));
  if (memcmp(ram, native_ram, 2)) { fprintf(stderr,"DP0 %04x != %04x\n", Get(ram,0), Get(native_ram,0)); abort(); }
  assert(!memcmp(ram + 0x10, native_ram + 0x10, 3));
  assert(ram[0x12d] == native_ram[0x12d]);
  assert(!memcmp(ram + 0x1e00, native_ram + 0x1e00, 0x60));
  assert(!memcmp(ram + 0xf36e, native_ram + 0xf36e, 7));
  assert(!memcmp(ram + 0xf420, native_ram + 0xf420, 2));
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
  assert(argc == 3); FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF); fclose(f);
  assert(AstBroadcast_ExtractEventTables(rom, sizeof(rom), &tables));
  unsigned actual = atoi(argv[2]) - 1; assert(actual < 4);
  assert(Sprite_ConfigureAst(rom, sizeof(rom), actual + 1, false));
  act_root = Word(0x808aad); update_root = Word(0x808aba);
  unsigned ht = BankWord(act_root + 0x4d), mt = BankWord(act_root + 7), dt = BankWord(act_root + 12), ut = BankWord(update_root + 7);
  unsigned cases = 0, rejected = 0; unsigned long long steps = 0;
  for (unsigned e = 0; e < 4; e++) {
    unsigned h = BankWord(ht + 2 * e); jumps[e] = BankWord(ut + 2 * e) + 17;
    assert(BankWord(jumps[e] + 1) == h + 32);
    for (unsigned m = 0; m < 60; m++) { masks[e][m] = BankWord(BankWord(mt + 2 * e) + 2 * m); delays[e][m] = BankWord(BankWord(dt + 2 * e) + 2 * m); }
    for (unsigned a = 0; a < 2; a++) for (unsigned b = 0; b < 16; b++) {
      unsigned x = 2 * (15 - b); handlers[e][a][b] = BankWord(h + x + (a ? 0 : 32));
      for (unsigned m = 0; m < 60; m++) for (unsigned pattern = 0; pattern < 8; pattern++) {
        Init(e, m, pattern); Put(ram, 0x4d9, pattern == 7 ? 65535 : pattern);
        if (pattern & 4) { ram[0xf420] = 1; ram[0xf421] = 32; ram[0xf36e] = 160; ram[0xf36f] = 120; }
        memcpy(native_ram, ram, sizeof(ram));
        bool ok = AstBroadcast_NativeEvent(native_ram, b, a, &tables);
        if (!m && !pattern) supported[e][a][b] = ok;
        assert(ok == supported[e][a][b]);
        if (!ok) { assert(!memcmp(ram, native_ram, sizeof(ram))); rejected++; continue; }
        steps += Run(handlers[e][a][b], x, true, 0, e); nn = 0; Compare(true); cases++;
      }
    }
  }
  printf("direct,%u,%llu,rejected=%u\n", cases, steps, rejected);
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
        assert(AstBroadcast_NativeEvent(native_ram, 2, false, &tables));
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
        assert(AstBroadcast_NativeEvent(native_ram, 7, false, &tables));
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
      assert(AstBroadcast_NativeEvent(native_ram, 3, false, &tables));
      steps += Run(handlers[e][0][3], 24, true, 0, e); nn = 0; Compare(true);
      assert(!memcmp(ram, native_ram, 9));
      if (sl < 16 && mi < 3 && !fairy_counts[(sl+gr)%3]) {
        assert(native_ram[0xdd0+sl] == 9 && native_ram[0xe20+sl] == 0xe3);
        unsigned k = gr < 30 ? gr : 0;
        assert(native_ram[0x1f800+k] == 10 && !native_ram[0x1f968+k]); spawns++;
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
      assert(AstBroadcast_UpdateEvents(native_ram, TestHandler, NULL)); Compare(true);
      if (i == 0) assert(Get(native_ram, 0x1e58) == 1 && !Get(native_ram, 0x1e38));
      if (i == 1) assert(Get(native_ram, 0x1e58) == 2 && Get(native_ram, 0x1e38) == 300);
      if (i == 301) assert(!Get(native_ram, 0x1e58) && Get(native_ram, 0x1e38) == 256);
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
      assert(AstBroadcast_NativeEvent(native_ram, 5, false, &tables));
      steps += Run(handlers[e][0][5], 20, true, 0, e); nn = 0; if (memcmp(ram,native_ram,16)) fprintf(stderr,"magic case %u\n",cases); Compare(true);
      assert(!memcmp(ram, native_ram, 16));
      assert(!Get(native_ram, 0x1e54) && native_ram[0x5d] == (frame & 1 ? 8 : 9));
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
      assert(AstBroadcast_NativeEvent(native_ram, 5, false, &tables));
      steps += Run(handlers[e][0][5], 20, true, 0, e); nn = 0; if (memcmp(ram,native_ram,16)) fprintf(stderr,"magic case %u\n",cases); Compare(true);
      assert(!memcmp(ram, native_ram, 16)); cases++;
    }
  printf("magic_guards,%u,%llu\n", cases, steps);


  cases = 0; steps = 0;
  for (unsigned e = 0; e < 4; e++) for (unsigned m = 0; m < 60; m++) for (unsigned p = 0; p < 8; p++) {
    Init(e, m, p); steps += Run(act_root, 0, false, 1, e); nn = 0;
    assert(AstBroadcast_ActivateEvents(native_ram, masks[e][m], delays[e][m], TestHandler, NULL)); Compare(true); cases++;
    // Synchronize neither state: compare the subsequent update independently.
    steps += Run(update_root, 0, false, 0, e); nn = 0;
    assert(AstBroadcast_UpdateEvents(native_ram, TestHandler, NULL)); Compare(false); cases++;
  }
  printf("traversal,%u,%llu\n", cases, steps);
  // Consecutive synthetic minute transitions with original clock poll count
  // not assumed to equal a physical frame; unsupported callbacks stubbed.
  memset(ram, 0, sizeof(ram)); Put(ram, 0x2b2, actual * 2); ram[0xf36e] = 40; ram[0xf36f] = 24;
  memcpy(native_ram, ram, sizeof(ram)); cases = 0; steps = 0;
  for (unsigned m = 0; m < 60; m++) {
    ram[0x1ffff] = native_ram[0x1ffff] = m;
    steps += Run(act_root, 0, false, 1, actual); nn = 0;
    assert(AstBroadcast_ActivateEvents(native_ram, masks[actual][m], delays[actual][m], TestHandler, NULL)); Compare(false); cases++;
    for (unsigned i = 0; i < 3600; i++) {
      steps += Run(update_root, 0, false, 0, actual); nn = 0;
      assert(AstBroadcast_UpdateEvents(native_ram, TestHandler, NULL)); Compare(false); cases++;
    }
    if (!actual && m >= 48 && m <= 52) assert(native_ram[0xf36e] == 160);
    if (!actual && m >= 53) assert(native_ram[0xf36e] == 40);
  }
  printf("partial_trace,%u,%llu\n", cases, steps);
  return 0;
}
