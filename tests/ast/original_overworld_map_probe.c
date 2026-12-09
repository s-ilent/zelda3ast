#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

// The reference runs original Japanese code and data only. No supplemental
// ROM is mapped for this probe. Each native stage consumes its own output.
static unsigned RunReference(Snes *sn, unsigned bank, unsigned entry,
                             unsigned end, unsigned flags, unsigned a,
                             unsigned x, unsigned *minsp) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = entry; c->dp = 0; c->e = false;
  c->sp = 0x1ff; cpu_setFlags(c, flags); c->a = a; c->x = x; c->y = 0;
  unsigned steps = 0;
  while (!(c->k == bank && c->sp == 0x1ff && c->pc == end)) {
    assert(++steps < 2000000); cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
    if (c->sp < *minsp) *minsp = c->sp;
  }
  assert(snes_read(sn, (bank << 16) | end) == (bank == 0x9c ? 0x6b : 0x60));
  return steps;
}

static bool Compare(Snes *sn, const uint8 *ref_ram, unsigned minsp,
                    unsigned week, unsigned sc, unsigned f,
                    const char *stage, unsigned steps) {
  unsigned diff = 0;
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    // Same direct-page/stack exclusions as AST83; no movement/OAM exceptions.
    if (i < 16 || (i >= 0xbd && i <= 0xcd) || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t os, as;
  uint8 *rom = ReadWholeFile(argv[1], &os), *assets = ReadWholeFile(argv[2], &as);
  assert(os == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, os, week));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, os, 0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  for (unsigned all = 0; all <= 1; all++) for (unsigned sc = 0; sc < 64; sc++) {
    // Four quadrants use linear directory offsets 0, 1, 8, 9.
    if (all && sc + 9 >= 64) continue;
    for (unsigned f = 0; f < 2; f++) {
      snes_reset(sn, true); ppu_reset(g_zenv.ppu);
      for (unsigned i = 0; i < 0x20000; i++) g_ram[i] = f ? (uint8)(i * 13 + 7) : 0;
      memset(g_zenv.sram, 0, 0x4000); memset(sn->cart->ram, 0, 0x4000);
      overworld_screen_index = sc;
      map16_load_src_off = f ? 0x830 : 0x410;
      map16_load_dst_off = f ? 31 : 0;
      map16_load_var2 = f ? 17 : 0;
      nmi_disable_core_updates = 4;
      if (!all) {g_ram[2] = g_ram[5] = 0x7e; g_ram[3] = g_ram[6] = 0;}
      memcpy(ref_ram, g_ram, sizeof(ref_ram));
      unsigned minsp = 0x1ff;
      unsigned steps = RunReference(sn, 0x82, all ? 0xe9a1 : 0xe9ec, 0xea8e,
                                    0, all ? 0 : 0x2000, all ? 0 : sc * 3, &minsp);
      if (all) Overworld_DecompressAndDrawAllQuadrants();
      else Overworld_DecompressAndDrawOneQuadrant((uint16 *)(g_ram + 0x2000), sc);
      if (!Compare(sn, ref_ram, minsp, week, sc, f, all ? "four" : "one", steps)) return 1;
      if (!all) continue;

      // Explicit caller input: select the VRAM page independently on both
      // sides. The map buffer is never reseeded between stages.
      WORD(g_ram[0xcc]) = WORD(ref_ram[0xcc]) = f ? 0x1000 : 0;
      steps = RunReference(sn, 0x82, 0xf18e, 0xf1dd, 0x30, 0, 0, &minsp);
      Map16ToMap8(g_ram + 0x2000, f ? 0x1000 : 0);
      if (!Compare(sn, ref_ram, minsp, week, sc, f, "tilemap", steps)) return 1;

      // Upload each independently generated descriptor list and tilemap.
      steps = RunReference(sn, 0x80, 0x8f8a, 0x9030, 0x30, 0, 0, &minsp);
      NMI_UpdateSubscreenOverlay();
      if (!Compare(sn, ref_ram, minsp, week, sc, f, "upload", steps)) return 1;
    }
  }
  // Original event overlay directly, including screens which are not legal
  // four-quadrant origins. Existing map contents are never cleared by it.
  for (unsigned sc = 0; sc < 64; sc++) for (unsigned f = 0; f < 2; f++) {
    snes_reset(sn, true); ppu_reset(g_zenv.ppu);
    for (unsigned i = 0; i < 0x20000; i++) g_ram[i] = f ? (uint8)(i * 13 + 7) : 0;
    memset(g_zenv.sram, 0, 0x4000); memset(sn->cart->ram, 0, 0x4000);
    overworld_screen_index = sc;
    memcpy(ref_ram, g_ram, sizeof(ref_ram));
    unsigned minsp = 0x1ff;
    unsigned steps = RunReference(sn, 0x9c, 0xc348, 0xc359, 0x30, 0, 0, &minsp);
    Overworld_LoadEventOverlay();
    if (!Compare(sn, ref_ram, minsp, week, sc, f, "event", steps)) return 1;
  }
  // Isolated original module-08 screen-build caller. Legal entrances,
  // event bits 2 and 5 and both small/large maps.
  for (unsigned sc = 0; sc < 64; sc++) {
    if (sc + 9 >= 64) continue;
    for (unsigned f = 0; f < 16; f++) {
      snes_reset(sn, true); ppu_reset(g_zenv.ppu);
      for (unsigned i = 0; i < 0x20000; i++) g_ram[i] = f & 1 ? (uint8)(i * 13 + 7) : 0;
      memset(g_zenv.sram, 0, 0x4000); memset(sn->cart->ram, 0, 0x4000);
      ZeldaSetMainModule(8); submodule_index = 2; subsubmodule_index = 3;
      overworld_screen_index = sc;
      map16_load_src_off = f & 1 ? 0x830 : 0x410;
      map16_load_dst_off = f & 1 ? 31 : 0;
      map16_load_var2 = f & 1 ? 17 : 0;
      ow_entrance_value = (uint16[]){0,0xffff,0x420,0x8420}[(f >> 1) & 3];
      save_ow_event_info[sc] = (f & 1 ? 2 : 0) | (f & 8 ? 0x20 : 0);
      num_memorized_tiles = f & 1 ? 4 : 0;
      memcpy(ref_ram, g_ram, sizeof(ref_ram));
      unsigned minsp = 0x1ff;
      unsigned steps = RunReference(sn, 0x82, 0xe219, 0xe224, 0x30, 0, 0, &minsp);
      Module08_02_LoadAndAdvance();
      if (!Compare(sn, ref_ram, minsp, week, sc, f, "screen", steps)) return 1;
      steps = RunReference(sn, 0x80, 0x8f8a, 0x9030, 0x30, 0, 0, &minsp);
      NMI_UpdateSubscreenOverlay();
      if (!Compare(sn, ref_ram, minsp, week, sc, f, "screen_upload", steps)) return 1;
    }
  }
  // Original submodule-1 ambient overlay caller and transfer. Each
  // fixture uses valid existing Map16 data in the unfilled half of BG1.
  for (unsigned sc = 0; sc < 64; sc++) for (unsigned f = 0; f < 6; f++) {
    snes_reset(sn, true); ppu_reset(g_zenv.ppu);
    for (unsigned i = 0; i < 0x20000; i++) g_ram[i] = f & 1 ? (uint8)(i * 13 + 7) : 0;
    for (unsigned i = 0; i < 0x1000; i++) dung_bg1[i] = f & 1 ? i & 0xff : 0;
    memset(g_zenv.sram, 0, 0x4000); memset(sn->cart->ram, 0, 0x4000);
    ZeldaSetMainModule(8); submodule_index = 1; subsubmodule_index = 0;
    ow_entrance_value = (uint16[]){0,0xffff,0x420,0x8420,0x420,0x8420}[f];
    save_ow_event_info[sc] = f & 1 ? 2 : 0;
    num_memorized_tiles = f & 1 ? 4 : 0;
    overworld_screen_index = sc; WORD(g_ram[0x4db]) = f >> 1;
    map16_load_src_off = f & 1 ? 0x830 : 0x410;
    map16_load_dst_off = f & 1 ? 31 : 0;
    map16_load_var2 = f & 1 ? 17 : 0;
    memcpy(ref_ram, g_ram, sizeof(ref_ram));
    unsigned minsp = 0x1ff;
    unsigned steps = RunReference(sn, 0x82, 0xad7e, 0xaf37, 0x30, 0, 0, &minsp);
    PreOverworld_LoadOverlays();
    if (!Compare(sn, ref_ram, minsp, week, sc, f, "overlay", steps)) return 1;
    steps = RunReference(sn, 0x80, 0x8f8a, 0x9030, 0x30, 0, 0, &minsp);
    NMI_UpdateSubscreenOverlay();
    if (!Compare(sn, ref_ram, minsp, week, sc, f, "overlay_upload", steps)) return 1;
    if (sc + 9 >= 64) continue;
    // Continue the same independently advanced fixture without reseeding.
    steps = RunReference(sn, 0x82, 0xe219, 0xe224, 0x30, 0, 0, &minsp);
    Module08_02_LoadAndAdvance();
    if (!Compare(sn, ref_ram, minsp, week, sc, f, "chain_screen", steps)) return 1;
    steps = RunReference(sn, 0x80, 0x8f8a, 0x9030, 0x30, 0, 0, &minsp);
    NMI_UpdateSubscreenOverlay();
    if (!Compare(sn, ref_ram, minsp, week, sc, f, "chain_upload", steps)) return 1;
  }
  // Outdoor spotlight open control, excluding the enclosing sprite and
  // player-OAM calls. Run the complete radius sequence independently.
  for (unsigned sc = 0; sc < 64; sc++) for (unsigned f = 0; f < 4; f++) {
    snes_reset(sn, true); ppu_reset(g_zenv.ppu); dma_reset(g_zenv.dma);
    memset(g_ram, 0, 0x20000);
    memset(g_zenv.sram, 0, 0x4000); memset(sn->cart->ram, 0, 0x4000);
    ZeldaSetMainModule(16); ZeldaSetSavedMainModule(9);
    overworld_screen_index = sc; dungeon_room_index = f == 0 ? 0x20 : 0x61;
    link_direction_facing = f & 1 ? 2 : 0;
    big_rock_starting_address = f >= 2 ? (f & 1 ? 0x8420 : 0x420) : 0;
    player_is_indoors = 0; BG2HOFS_copy2 = 0x200; BG2VOFS_copy2 = 0x600;
    link_x_coord = 0x200 + 48 + f * 32; link_y_coord = 0x600 + 40 + f * 32;
    TM_copy = 0x16; TS_copy = 1; music_control = 0x66; sound_effect_ambient = 5;
    memset(g_ram+0x1af0, 0x52, 0x200); memset(g_ram+0x16ff0, 0x73, 0x200);
    memcpy(ref_ram, g_ram, sizeof(ref_ram));
    unsigned minsp = 0x1ff;
    for (unsigned step = 0; step < 18; step++) {
      sn->vPos = 200; sn->hPos = 0;
      unsigned steps = RunReference(sn, 0x82, step ? 0x9a4c : 0x9b29,
                                    !step ? 0x9b2f : step == 17 ? 0x9b15 : 0x9a4b,
                                    0x30, 0, 0, &minsp);
      if (step) Spotlight_ConfigureTableAndControl(); else Module10_00_OpenIris();
      for (unsigned ch=6; ch<=7; ch++) for (unsigned reg=0; reg<8; reg++) {
        if (reg==5 || reg==6) continue; // untouched by spotlight setup
        unsigned adr=0x4300+ch*16+reg;
        if (dma_read(g_zenv.dma,adr)!=dma_read(sn->dma,adr)) {
          fprintf(stderr,"Spotlight DMA %04x\n",adr);return 1;
        }
      }
      if (!Compare(sn, ref_ram, minsp, week, sc, f * 18 + step, "spotlight", steps)) return 1;
    }
    assert(ZeldaGetMainModule() == 9 && spotlight_var1 == 126);
  }
  snes_free(sn); return 0;
}
