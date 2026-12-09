// Original AST room-tag dispatch ($01:C3CA) versus native Dungeon_HandleRoomTags.
// Compares WRAM outside direct page scratch and the used stack for tags $40-$42.
// No ROM bytes are copied between implementations after the shared fixture setup.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"

static size_t off(unsigned a) { return ((a >> 16) & 31) * 0x8000u + (a & 0x7fff); }

// The reference reads PPU registers for the multiplier/RNG paths; pass them through.
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) { return __real_ppu_read(p, adr); }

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
  puts("week,tag,fixture,steps,raw_wram,non_scratch_wram");
  static const unsigned tags[] = {0x40, 0x41, 0x42};
  for (unsigned ti = 0; ti < 3; ti++)
    for (unsigned f = 0; f < (tags[ti] == 0x41 ? 1 : tags[ti] == 0x42 ? 2 : 6); f++) {
      unsigned high = f, latched = f & 1, water = f & 1;
      snes_reset(sn, true);
      ppu_reset(g_zenv.ppu);
      ppu_reset(sn->ppu);
      memset(g_ram, 0, 0x20000);
      // $0540: the first `high` words carry bit 15, the rest carry low bits only.
      for (unsigned i = 0; i < 16; i++)
        WORD(g_ram[0x540 + 2 * i]) = (i < high ? 0x8000 : 0) | (0x0101 + i);
      dung_flag_trapdoors_down = latched;
      dung_cur_door_pos = 0x1234;
      door_animation_step_indicator = 0x5678;
      dung_flag_statechange_waterpuzzle = water;
      submodule_index = 0;
      sound_effect_2 = 0;
      sound_effect_ambient = 0;
      flag_skip_call_tag_routines = 0;
      WORD(g_ram[0x4c7]) = 0;
      link_direction = 0;  // DetectStaircase returns immediately
      dung_hdr_tag[0] = tags[ti];
      dung_hdr_tag[1] = 0;
      memcpy(ref_ram, g_ram, 0x20000);
      Cpu *c = sn->cpu;
      // The original dispatch reads its handler table through DBR at $01:C334.
      c->k = 0x81; c->pc = 0xC3BA; c->db = 0x01; c->dp = 0; c->e = false; c->sp = 0x1ff;
      cpu_setFlags(c, 0x34); c->a = c->x = c->y = 0;
      unsigned steps = 0, minsp = c->sp;
      while (!(c->k == 0x81 && rom[off((c->k << 16) | c->pc)] == 0x6b && c->sp == 0x1ff)) {
        assert(++steps < 100000);
        cpu_runOpcode(c);
        while (sn->dma->dmaBusy) dma_doDma(sn->dma);
        if (c->sp < minsp) minsp = c->sp;
      }
      cpu_runOpcode(c);  // the RTL itself
      if (getenv("AST_TAG_DEBUG"))
        fprintf(stderr, "tag=%02X f=%u steps=%u pc=%06X a=%04X x=%04X sp=%04X ref11=%02x ref12f=%02x ref468=%04x dp=%02x%02x%02x%02x\n",
                tags[ti], f, steps, (c->k << 16) | c->pc, c->a, c->x, c->sp, ref_ram[0x11], ref_ram[0x12f],
                ref_ram[0x468] | ref_ram[0x469] << 8, ref_ram[0], ref_ram[1], ref_ram[2], ref_ram[3]);
      Dungeon_HandleRoomTags();
      unsigned raw = 0, out = 0;
      for (unsigned j = 0; j < 0x20000; j++)
        if (g_ram[j] != ref_ram[j]) {
          raw++;
          if (!(j < 16 || (j > minsp && j <= 0x1ff))) {
            if (out < 24) fprintf(stderr, "WRAM %05x %02x %02x\n", j, g_ram[j], ref_ram[j]);
            out++;
          }
        }
      printf("%u,%02X,%u,%u,%u,%u\n", week, tags[ti], f, steps, raw, out);
      fflush(stdout);
      if (out) return 1;
    }
  snes_free(sn);
  return 0;
}
