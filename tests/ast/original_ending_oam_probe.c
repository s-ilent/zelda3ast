// Original player OAM routine and consecutive final-week pose/OAM pairs.
// The active sprite pass and NMI remain outside the compared boundary.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player_oam.h"
#include "src/ending.h"

uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {
  if (b >= 0x10 && b <= 0x12 && a >= 0x5000 && a < 0x6000)
    return c->ram[(b - 0x10) * 0x1000 + a - 0x5000];
  return __real_cart_read(c, b, a);
}
static unsigned minsp, cases, variant, pose, tick;
static unsigned long long steps;
static void Run(Snes *sn, unsigned entry, bool local) {
  Cpu *c = sn->cpu;
  c->k = c->db = entry >> 16; c->pc = entry; c->dp = 0; c->e = false;
  c->sp = local ? 0x1fd : 0x1ff; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
  if (local) WORD(sn->ram[0x1fe]) = 0x7fff;
  unsigned n = 0;
  while (!(c->k == (entry >> 16) && c->sp == 0x1ff &&
           (local ? c->pc == 0x8000 : snes_read(sn, (c->k << 16) | c->pc) == 0x6b))) {
    assert(++n < 100000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
  }
  // Direct page $00-$0f are CPU temporaries; preserve and compare $72-$75.
  for (unsigned i = 16; i < 0x20000; i++) if (!(i > minsp && i <= 0x1ff) && g_ram[i] != sn->ram[i]) {
    fprintf(stderr, "case=%u pose=%u variant=%u tick=%u entry=%06x WRAM %05x %02x != %02x\n",
            cases, pose, variant, tick, entry, i, g_ram[i], sn->ram[i]); abort();
  }
  assert(!memcmp(g_zenv.sram, sn->cart->ram, 0x4000));
  assert(!memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)));
  cases++; steps += n;
}
static void Init(Snes *sn, unsigned dir, unsigned floor, unsigned sort,
                 unsigned hidden, unsigned f) {
  snes_reset(sn, true); ppu_reset(g_zenv.ppu);
  memset(g_ram, 0, 0x20000); memset(g_zenv.sram, 0, 0x4000);
  main_module_index = 0x17; link_direction_facing = dir * 2;
  link_is_on_lower_level = floor; sort_sprites_setting = sort;
  link_visibility_status = hidden ? 12 : 0;
  link_x_coord = 0x100 + ((f & 1) ? 0xfa : 0x70);
  link_y_coord = 0x200 + ((f & 2) ? 0xf8 : 0x78);
  BG2HOFS_copy2 = 0x100; BG2VOFS_copy2 = 0x200;
  memset(g_ram + 0x800, 0x55, 0x280); scratch_0 = 0x1234; scratch_1 = 0x5678;
}
static void Seed(Snes *sn) {
  memcpy(sn->ram, g_ram, 0x20000); memcpy(sn->cart->ram, g_zenv.sram, 0x4000); minsp = 0x1ff;
}
int main(int argc, char **argv) {
  assert(argc == 4); size_t os, as;
  uint8 *rom = ReadWholeFile(argv[1], &os), *assets = ReadWholeFile(argv[2], &as);
  unsigned week = atoi(argv[3]);
  assert(ZeldaInstallAssetPack(assets, as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom, os, week, false)); assert(ZeldaConfigureAstCampaign(rom, os, week));
  AstEndingPoseTables poses; assert(ZeldaAstExtractEndingPoseTables(rom, os, &poses));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram); cart_load(sn->cart, 1, rom, os, 0x4000);
  // Original pointer-table extraction rejects altered operands and invalid size.
  static const unsigned operands[] = {0xa94d, 0xaa93, 0xa207};
  for (unsigned i = 0; i < countof(operands); i++) {
    unsigned o = 13 * 32768 + operands[i] - 0x8000;
    rom[o] ^= 1; assert(!LinkOam_ConfigureAst(rom, os)); rom[o] ^= 1;
  }
  assert(!LinkOam_ConfigureAst(rom, os - 1));
  for (pose = 0; pose < 2; pose++) for (unsigned d = 0; d < 4; d++)
    for (unsigned f = 0; f < 6; f++) for (unsigned sort = 0; sort < 3; sort++)
      for (unsigned floor = 0; floor < 4; floor++) for (unsigned hidden = 0; hidden < 2; hidden++)
        for (variant = 0; variant < 8; variant++) {
          Init(sn, d, floor, sort, hidden, f);
          submodule_index = pose ? 0x2c : 6; player_unk1 = pose;
          some_animation_timer_steps = pose ? f : 0; link_animation_steps = pose ? 0 : f;
          palette_swap_flag = variant & 1; link_cape_mode = variant == 2;
          is_standing_in_doorway = variant == 3;
          draw_water_ripples_or_grass = pose ? 0 : variant == 4 ? 1 : variant == 5 ? 2 : 0;
          link_z_coord = variant == 6 ? 0xfff8 : variant == 7 ? 0x30 : 0;
          Seed(sn); LinkOam_Main(); Run(sn, 0x8da18e, false);
        }
  unsigned isolated = cases;
  // All 35 original dispatch indices, including the shared renderer's stairs
  // handling at $12. No synthetic motion between reference and native calls.
  pose = 0;
  for (unsigned sub = 0; sub <= 0x44; sub += 2) for (unsigned d = 0; d < 4; d++)
    for (unsigned f = 0; f < 6; f++) for (variant = 0; variant < 2; variant++) {
      Init(sn, d, variant, variant, 0, f); submodule_index = sub;
      link_animation_steps = f; which_staircase_index = variant ? 4 : 0;
      Seed(sn); LinkOam_Main(); Run(sn, 0x8da18e, false);
    }
  unsigned dispatch = cases - isolated;
  // Real consecutive pose setup/advance, followed by the actual shared OAM
  // renderer on both sides. No actor pass, NMI, or state reseeding.
  unsigned sequences = 0;
  for (variant = 0; variant < 12; variant++) {
    Init(sn, 1, variant & 1, variant % 3, (variant >> 1) & 1, variant);
    submodule_index = 0x2a; WORD(g_ram[0x1e83]) = 0x200;
    Seed(sn); tick = 0;
    while (submodule_index == 0x2a || submodule_index == 0x2c) {
      assert(++tick < 200);
      unsigned entry = submodule_index == 0x2a ? 0x9ccc62 : 0x9ccc86;
      assert(ZeldaAstEndingPoseStep(&poses)); Run(sn, entry, true);
      LinkOam_Main(); Run(sn, 0x8da18e, false);
    }
    assert(submodule_index == 0x2e && music_control == 0x14); sequences++;
  }
  printf("week=%u isolated=%u dispatch=%u sequences=%u consecutive=%u calls=%u instructions=%llu\n",
         week, isolated, dispatch, sequences, cases-isolated-dispatch, cases, steps);
  snes_free(sn);
}
