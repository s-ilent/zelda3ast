// Original special-area placement followed by independently constructed map and upload.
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
  assert(Sprite_ConfigureAst(rom, os, week, false));
  assert(ZeldaConfigureAstCampaign(rom, os, week));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, os, 0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  unsigned cases = 0;
  for (unsigned k = 0; k < 47; k++) {
    const uint8 *table = rom + 2*0x8000;
    unsigned sc = table[0x53e2+k];
    if (sc < 0x80 || sc >= 0x90) continue;
    unsigned room = table[0x5384+2*k] | table[0x5385+2*k]<<8;
    for (unsigned f = 0; f < 32; f++) {
      snes_reset(sn, true); ppu_reset(g_zenv.ppu); dma_reset(g_zenv.dma);
      for (unsigned i = 0; i < 0x20000; i++) g_ram[i] = f&1 ? i*17u+(i>>8)*13u+f*29u : 0;
      memset(g_zenv.sram, 0, 0x4000); memset(sn->cart->ram, 0, 0x4000);
      link_sword_type=f%5; link_shield_type=f%4; link_armor=f%3; link_item_gloves=f%3;
      g_zenv.sram[0x1c]=sn->cart->ram[0x1c]=f&1;
      hud_palette=f%2; WORD(palette_swap_flag)=f&1;
      ZeldaSetMainModule(11); submodule_index=24; subsubmodule_index=0;
      dungeon_room_index=room; overworld_screen_index=overworld_area_index=f%64;
      misc_sprites_graphics_index=f%12;
      for (unsigned i=0;i<64;i++) overworld_sprite_palettes[i]=(f+i)%20;
      overworld_palette_aux_or_main=0; overworld_palette_aux1_bp2to4_hi=0;
      overworld_palette_aux2_bp5to7_hi=0; overworld_palette_aux3_bp7_lo=0; palette_sp5l=0; palette_sp6l=0;
      ZeldaAstBuildGlyphIndex();
      memcpy(ref_ram, g_ram, sizeof(ref_ram)); unsigned minsp=0x1ff;
      unsigned steps=RunReference(sn,0x82,0xdbb9,0xdd23,0x30,0,0,&minsp);
      Overworld_EnterSpecialArea();
      assert(overworld_screen_index==sc);
      if (!Compare(sn,ref_ram,minsp,week,sc,f,"special_place",steps)) return 1;
      // Set caller-owned door and event inputs, then consume the placement
      // outputs without copying reference-generated state into the native side.
      ow_entrance_value=WORD(ref_ram[0x696])=(uint16[]){0,0xffff,0x420,0x8420}[(f>>1)&3];
      save_ow_event_info[sc]=ref_ram[0xf280+sc]=(f&8?2:0)|(f&16?0x20:0);
      ZeldaSetMainModule(8); ref_ram[0x10]=main_module_index;
      submodule_index=ref_ram[0x11]=2; subsubmodule_index=ref_ram[0xb0]=3;
      steps=RunReference(sn,0x82,0xe219,0xe224,0x30,0,0,&minsp);
      Module08_02_LoadAndAdvance();
      if (!Compare(sn,ref_ram,minsp,week,sc,f,"special_screen",steps)) return 1;
      steps=RunReference(sn,0x80,0x8f8a,0x9030,0x30,0,0,&minsp);
      NMI_UpdateSubscreenOverlay();
      if (!Compare(sn,ref_ram,minsp,week,sc,f,"special_upload",steps)) return 1;
      steps=RunReference(sn,0x82,0xdd24,0xde4c,0x30,0,0,&minsp);
      LoadOverworldFromSpecialOverworld();
      assert(overworld_screen_index==f%64);
      if (!Compare(sn,ref_ram,minsp,week,sc,f,"special_return",steps)) return 1;
      cases++;
    }
  }
  assert(cases==160);
  fprintf(stderr,"SPECIAL_OVERWORLD_PASS week=%u placements=%u stages=%u\n",week,cases,cases*4);
  return 0;
}
