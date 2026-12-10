#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_boot.h"
#include "src/load_gfx.h"

// Actual original long-call entry $9B:E59B, including the two $E74E
// single-palette writes and final DP source pointer. No ALTTP asset pack.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]);
  size_t os, ss;
  uint8 *original = ReadWholeFile(argv[1], &os), *supplement = ReadWholeFile(argv[2], &ss);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootNeedsBsxDetection);
  uint8 ref[0x20000];
  Snes *sn = snes_init(ref);
  cart_load(sn->cart, 1, original, os, 0x4000);
  unsigned cases = 0, steps_total = 0;
  for (unsigned screen = 0; screen < 128; ++screen)
    for (unsigned swap = 0; swap < 2; ++swap)
      for (unsigned bank = 0; bank < 2; ++bank) {
        snes_reset(sn, true);
        ppu_reset(g_zenv.ppu);
        memset(g_ram, 0, sizeof(ref));
        memset(g_zenv.sram, 0, 0x4000);
        memset(sn->cart->ram, 0, 0x4000);
        for (unsigned i = 0; i < 0x400; ++i) g_ram[0xc300+i] = (uint8)(i*19+screen+swap);
        overworld_screen_index = screen;
        palette_swap_flag = swap;
        overworld_palette_aux_or_main = bank*0x200;
        WORD(g_ram[0]) = 0xa5a5;
        WORD(g_ram[2]) = 0x5a5a;
        memcpy(ref, g_ram, sizeof(ref));
        Cpu *c = sn->cpu;
        c->k = c->db = 0x9b;
        c->pc = 0xe59b; c->dp = 0; c->e = false; c->sp = 0x1fc;
        cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
        WORD(ref[0x1fd]) = 0x7fff; ref[0x1ff] = 0x9b;
        unsigned steps = 0, low = c->sp;
        while (!(c->k == 0x9b && c->pc == 0x8000 && c->sp == 0x1ff)) {
          assert(++steps < 1000); cpu_runOpcode(c); if (c->sp < low) low = c->sp;
        }
        Palette_MiscSprite_Outdoors();
        unsigned diffs = 0;
        for (unsigned i = 0; i < sizeof(ref); ++i)
          if (!(i > low && i <= 0x1ff) && g_ram[i] != ref[i]) {
            if (diffs++ < 16) fprintf(stderr, "WRAM %05x native=%02x ref=%02x\n", i, g_ram[i], ref[i]);
          }
        if (diffs || memcmp(g_zenv.sram, sn->cart->ram, 0x4000) ||
            memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) ||
            memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) ||
            memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam))) {
          fprintf(stderr, "week=%u screen=%u swap=%u bank=%u\n", week, screen, swap, bank);
          return 1;
        }
        ++cases; steps_total += steps;
      }
  printf("week=%u cases=%u steps=%u\n", week, cases, steps_total);
  snes_free(sn);
  return 0;
}
