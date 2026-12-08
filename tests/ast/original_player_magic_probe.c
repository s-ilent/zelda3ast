#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"

// Explicit synthetic player inventory fixtures. The original routine is run
// to its caller's return address; native never consumes reference outputs.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  if (week) {
    ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
    assert(ZeldaConfigureAstCampaign(rom, rs, week));
  } else { ZeldaInitialize(); ZeldaSetLanguage(NULL); }
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned delta = week >= 3 ? 5 : 0;
  unsigned entry[] = {week ? 0xb083 - delta : 0xb0ab, week ? 0xb0d1 - delta : 0xb0e9};
  unsigned magic_addr = week ? 0xf370 : 0xf36e, upgrade_addr = week ? 0xf37d : 0xf37b;
  unsigned counts[2] = {0}; unsigned steps_total = 0;
  for (unsigned refund = 0; refund < 2; refund++)
    for (unsigned item = 0; item < 9; item++)
      for (unsigned upgrade = 0; upgrade < 3; upgrade++)
        for (unsigned magic = 0; magic <= 128; magic++)
          for (unsigned event = 0; event < (week ? 4 : 1); event++) {
            memset(g_ram, 0, 0x20000);
            g_ram[magic_addr] = magic; g_ram[upgrade_addr] = upgrade;
            // Neighbouring ALTTP/AST fields must be preserved, not aliased.
            g_ram[week ? 0xf36e : 0xf370] = 0x55;
            g_ram[week ? 0xf37b : 0xf37d] = 0x66;
            g_ram[0x2b2] = event & 1 ? 4 : 0;
            g_ram[0x1e1a] = event & 2 ? 1 : 0;
            main_module_index = week ? 4 : 7; player_is_indoors = 1;
            memcpy(ref_ram, g_ram, sizeof(ref_ram));
            Cpu *c = sn->cpu;
            c->k = c->db = 0x87; c->pc = entry[refund]; c->dp = 0; c->e = false;
            cpu_setFlags(c, 0x30); c->a = c->y = 0; c->x = item;
            // Artificial RTS/RTL caller, $87:8000, with stack bytes explicitly seeded.
            c->sp = refund ? 0x1fc : 0x1fd;
            ref_ram[c->sp + 1] = 0xff; ref_ram[c->sp + 2] = 0x7f;
            if (refund) ref_ram[c->sp + 3] = 0x87;
            unsigned minsp = c->sp, steps = 0;
            while (c->k != 0x87 || c->pc != 0x8000 || c->sp != 0x1ff) {
              assert(++steps < 2000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
            }
            bool carry = false;
            if (refund) Refund_Magic(item); else carry = LinkCheckMagicCost(item);
            if ((!refund && carry != c->c) || !c->mf || !c->xf || c->db != 0x87) {
              fprintf(stderr, "return mismatch week=%u refund=%u item=%u upgrade=%u magic=%u event=%u\n", week, refund, item, upgrade, magic, event); return 1;
            }
            // Only direct-page temporaries and the actual touched stack are
            // excluded. Compare every other WRAM byte, including inventory,
            // sound queue and dialogue state. No existing gate masks change.
            for (unsigned a = 0; a < sizeof(ref_ram); a++) {
              if (a == 0 || a == 2 || (a > minsp && a <= 0x1ff)) continue;
              if (g_ram[a] != ref_ram[a]) {
                fprintf(stderr, "week=%u refund=%u item=%u upgrade=%u magic=%u event=%u WRAM %05x native=%02x ref=%02x\n", week, refund, item, upgrade, magic, event, a, g_ram[a], ref_ram[a]); return 1;
              }
            }
            counts[refund]++; steps_total += steps;
          }
  printf("week=%u debit=%u refund=%u reference_instructions=%u\n", week, counts[0], counts[1], steps_total);
  snes_free(sn); return 0;
}
