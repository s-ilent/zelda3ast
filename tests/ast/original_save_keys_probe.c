// Original AST SaveDungeonKeys ($82:A002) versus native SaveDungeonKeys.
// Exhaustive over all 256 palace selectors with distinct health, key count and
// sentinel neighbours. No ROM bytes are copied between implementations.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"

static size_t off(unsigned a) { return ((a >> 16) & 31) * 0x8000u + (a & 0x7fff); }

int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(week >= 1 && week <= 4 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst();
  ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  uint8 ref_ram[0x20000];
  Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  puts("week,selector,health,keys,steps,raw_wram,differences");
  unsigned total_diffs = 0;
  for (unsigned idx = 0; idx < 256; idx++) {
    snes_reset(sn, true);
    memset(g_ram, 0, 0x20000);
    g_ram[0x40C] = (uint8)idx;
    g_ram[0xF36F] = 0x5A;  // current health in AST
    g_ram[0xF371] = 0xA5;  // actual key count
    for (unsigned j = 0xF37C; j < 0xF3FE; j++) g_ram[j] = (uint8)(0x30 + (j + idx) % 0x30);  // never $A5
    memcpy(ref_ram, g_ram, 0x20000);
    Cpu *c = sn->cpu;
    c->k = 0x82; c->pc = 0xA002; c->db = 0; c->dp = 0; c->e = false; c->sp = 0x1ff;
    cpu_setFlags(c, 0x34); c->a = c->x = c->y = 0;
    unsigned steps = 0;
    // The routine pushes nothing and ends in RTL, moving SP from $01FF to $0202.
    do {
      assert(++steps < 64);
      cpu_runOpcode(c);
    } while (c->sp != 0x202);
    SaveDungeonKeys();
    unsigned diffs = 0, raw = 0;
    for (unsigned j = 0xF37C; j < 0xF3FE; j++) {
      if (g_ram[j] != ref_ram[j]) diffs++;
      if (g_ram[j] != (uint8)(0x30 + (j + idx) % 0x30)) raw++;
    }
    // Properties: untouched neighbours, preserved health, correct key store.
    if (idx != 0xFF) {
      assert(g_ram[0xF36F] == 0x5A);
      assert(g_ram[0xF37E + (idx >> 1)] == 0xA5);
      assert(ref_ram[0xF37E + (idx >> 1)] == 0xA5);
      if (raw != 1) fprintf(stderr, "RAW idx=%02X raw=%u at %04X native=%02X ref=%02X\n", idx, raw, 0xF37E + (idx >> 1), g_ram[0xF37E + (idx >> 1)], ref_ram[0xF37E + (idx >> 1)]);
    } else {
      assert(raw == 0);
    }
    total_diffs += diffs;
    printf("%u,%02X,%02X,%02X,%u,%u,%u\n", week, idx, g_ram[0xF36F], g_ram[0xF371], steps, raw, diffs);
    fflush(stdout);
  }
  assert(total_diffs == 0);
  snes_free(sn);
  return 0;
}
