#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_item_receipt.h"

static uint8_t rom[0x100000], ref[0x10000], native[0x10000];
static Snes bus;
void HookedFunctionRts(int is_long) { (void)is_long; abort(); }

// These two CPU prefixes access only ROM and WRAM. Reject any other bus
// access rather than inventing a peripheral response or bypassing a call.
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  if ((a >> 16) == 0x7e || ((a >> 16) < 0x40 && (a & 0xffff) < 0x2000)) return ref[a & 0xffff];
  if ((a >> 16) >= 0x80 && (a >> 16) < 0xa0 && (a & 0x8000))
    return rom[((a >> 16) & 31) * 0x8000 + (a & 0x7fff)];
  fprintf(stderr, "unexpected read %06x\n", a); abort();
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  if ((a >> 16) == 0x7e || ((a >> 16) < 0x40 && (a & 0xffff) < 0x2000)) { ref[a & 0xffff] = v; return; }
  fprintf(stderr, "unexpected write %06x\n", a); abort();
}
static unsigned run(unsigned pc, unsigned end, unsigned item) {
  Cpu c = {0}; c.mem = &bus; c.k = c.db = pc >> 16; c.pc = pc;
  c.sp = 0x1ff; c.mf = c.xf = true; c.y = item;
  unsigned steps = 0;
  while (c.k != (end >> 16) || c.pc != (uint16_t)end) {
    assert(++steps < 32); cpu_runOpcode(&c);
  }
  assert(c.sp == 0x1ff);
  return c.y;
}
int main(int argc, char **argv) {
  assert(argc == 3);
  FILE *f = fopen(argv[1], "rb"); assert(f);
  assert(fread(rom, 1, sizeof rom, f) == sizeof rom && fgetc(f) == EOF); fclose(f);
  unsigned week = atoi(argv[2]); assert(week >= 1 && week <= 4); bus.astReference = true;
  AstReceiptTables t; assert(AstReceiptTables_Init(&t, rom, sizeof rom));
  unsigned n = 0, substitutes = 0, writes = 0;
  for (unsigned item = 0; item < kAstReceiptItems; ++item) {
    for (unsigned old = 0; old < 256; ++old) {
      memset(ref, (item * 17 + old) & 255, sizeof ref);
      ref[t.address[item]] = old; memcpy(native, ref, sizeof ref);
      unsigned delta = week >= 3 ? 5 : 0;
      unsigned expected = run(0x87b590 - delta, 0x87b5b2 - delta, item);
      uint8_t actual = 0xff; assert(AstReceiptResolveChest(&t, native, item, &actual));
      assert(actual == expected && !memcmp(native, ref, sizeof ref));
      substitutes += actual != item; ++n;
      memset(ref, (item * 19 + old) & 255, sizeof ref);
      ref[t.address[item]] = old; memcpy(native, ref, sizeof ref);
      assert(run(0x898640, 0x898658, item) == item);
      assert(AstReceiptWriteBase(&t, native, item));
      assert(!memcmp(native, ref, sizeof ref));
      writes += native[t.address[item]] != old; ++n;
    }
  }
  // Invalid configuration/indices fail before touching the output or memory.
  AstReceiptTables saved = t;
  assert(!AstReceiptTables_Init(&t, rom, sizeof rom - 1));
  unsigned off = 9 * 0x8000 + 0x643;
  rom[off] ^= 1; assert(!AstReceiptTables_Init(&t, rom, sizeof rom)); rom[off] ^= 1;
  assert(!memcmp(&t, &saved, sizeof t));
  memcpy(native, ref, sizeof ref); uint8_t result = 0xff;
  assert(!AstReceiptResolveChest(&t, native, kAstReceiptItems, &result));
  assert(!AstReceiptWriteBase(&t, native, 255));
  assert(result == 0xff && !memcmp(native, ref, sizeof ref));
  printf("week=%u comparisons=%u substitutions=%u changed_base_stores=%u\n", week, n, substitutes, writes);
  return 0;
}
