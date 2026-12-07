#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_boot.h"
#include "snes/ppu.h"
#include "snes/dma.h"
#include "snes/apu.h"

// Cold reset only. No WRAM/SRAM fixture, reference copy, PC assignment, or
// synthetic BS-X response. Stop before the unimplemented hardware probe.
int main(int argc, char **argv) {
  assert(argc == 5);
  size_t os, ss, as;
  uint8 *original = ReadWholeFile(argv[1], &os);
  uint8 *supplement = ReadWholeFile(argv[2], &ss);
  uint8 *assets = ReadWholeFile(argv[3], &as);
  unsigned week = atoi(argv[4]);
  assert(original && supplement && assets && week >= 1 && week <= 4);
  assert(ZeldaInstallAssetPack(assets, as));
  assert(ZeldaAstBeginOriginalBoot(supplement, ss, original, os, week) == kAstBootInvalidInput);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week % 4 + 1) == kAstBootInvalidInput);
  assert(ZeldaAstBeginOriginalBoot(original, os, NULL, 0, week) == kAstBootInvalidInput);
  supplement[0xf800c] ^= 2;
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootInvalidInput);
  supplement[0xf800c] ^= 2;
  assert(!g_zenv.ram);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootNeedsBsxDetection);
  assert(ZeldaAstOriginalCampaign() && !g_zenv.ast_reference_seeded);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootAlreadyInitialized);

  uint8 ref_ram[0x20000];
  Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, original, os, 0x4000);
  snes_reset(sn, true);
  Cpu *c = sn->cpu;
  assert(c->k == 0 && c->pc == 0xffa5);
  unsigned steps = 0;
  while (c->k != 0x80 || c->pc != 0x8b6f) {
    assert(++steps < 100);
    cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
  }
  assert(steps == 29);
  assert(!sn->nmiEnabled && !sn->dma->dmaBusy);
  assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
  assert(sn->ppu->brightness == 0 && g_zenv.ppu->brightness == 0);
  assert(!memcmp(sn->ppu->vram, g_zenv.ppu->vram, sizeof(sn->ppu->vram)));
  assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
  assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
  assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
  unsigned raw = 0, outside_stack = 0;
  for (unsigned i = 0; i < 0x20000; ++i) {
    if (ref_ram[i] != g_zenv.ram[i]) {
      ++raw;
      if (i <= c->sp || i > 0x1ff) ++outside_stack;
    }
  }
  assert(raw == 7 && outside_stack == 0 && c->sp == 0x1f8);
  assert(!ref_ram[0x1ffec] && !g_zenv.ram[0x1ffec]);
  assert(!g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
  printf("%u,%u,%02x%04x,%04x,%u,%u,0,0,0,0,needs-bsx-detection\n",
         week, steps, c->k, c->pc, c->sp, raw, outside_stack);
  snes_free(sn);
  free(original);
  free(supplement);
  return 0;
}
