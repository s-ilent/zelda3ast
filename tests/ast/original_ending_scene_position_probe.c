// Original ending scene selector and common table-backed exit placement.
// Execute the actual scene-position caller, including the special-area cache.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ending.h"
#include "src/ast_broadcast.h"
#include "src/overworld.h"
#include "src/load_gfx.h"
#include "src/messaging.h"

uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {
  if (b >= 0x10 && b <= 0x12 && a >= 0x5000 && a < 0x6000)
    return c->ram[(b - 0x10) * 0x1000 + a - 0x5000];
  return __real_cart_read(c,b,a);
}
static unsigned long long steps;
static unsigned cases;
static unsigned minsp;
static bool dialogue_scratch;
static void Run(Snes *sn, unsigned start, unsigned end, bool reset) {
  Cpu *c = sn->cpu;
  if(reset) {
    c->k = c->db = 0x82; c->pc = start; c->dp = 0; c->e = false;
    c->sp = 0x1ff; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0; minsp=c->sp;
  } else assert(c->k==0x82 && c->pc==start);
  unsigned n = 0;
  while (c->k != 0x82 || c->pc != end) {
    assert(++n < 10000000); cpu_runOpcode(c);
    if (c->sp < minsp) minsp = c->sp;
    while(sn->dma->dmaBusy) dma_doDma(sn->dma);
  }
  unsigned diffs=0;
  for (unsigned i=0;i<0x20000;i++) {
    if (i>minsp && i<=0x1ff) continue;
    // Use the existing ending dialogue probe's CPU-temporary exclusions
    // only in a composed caller that actually executes the text initializer.
    if (dialogue_scratch && (i<16 || (i>=0xbd && i<=0xcd))) continue;
    if (g_ram[i]!=sn->ram[i]) {
      fprintf(stderr,"case %u %04x->%04x WRAM %05x %02x != %02x\n",cases,start,end,i,g_ram[i],sn->ram[i]);
      if(++diffs>=40)abort();
    }
  }
  assert(!diffs);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  cases++; steps+=n;
}
static void Seed(Snes *sn, unsigned variant) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);
  for (unsigned i=0;i<0x20000;i++) g_ram[i]=(i*17u+(i>>8)*13u+variant*29u)&255;
  memset(g_zenv.sram,0x77,0x4000);
  g_zenv.sram[0x1c]=variant&1;
  link_sword_type=variant%5;link_shield_type=variant%4;link_armor=variant%3;link_item_gloves=variant%3;
  hud_palette=variant%2;WORD(palette_swap_flag)=variant&1;
  main_module_index=0x17;subsubmodule_index=0;
  misc_sprites_graphics_index=variant%12;
  sprite_gfx_subset_0=0x42;sprite_gfx_subset_1=0x43;sprite_gfx_subset_2=0x44;sprite_gfx_subset_3=0x45;
  overworld_palette_aux_or_main=0;overworld_palette_aux1_bp2to4_hi=0;
  overworld_palette_aux2_bp5to7_hi=0;overworld_palette_aux3_bp7_lo=0;palette_sp5l=0;palette_sp6l=0;
}
static void CopyFixture(Snes *sn) {
  memcpy(sn->ram,g_ram,0x20000);memcpy(sn->cart->ram,g_zenv.sram,0x4000);
}
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;
  uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  AstEndingTables tables;assert(AstBroadcast_ExtractEndingTables(rom,os,&tables));
  AstEndingSceneMessages messages;assert(ZeldaAstExtractEndingSceneMessages(rom,os,&messages));
  unsigned special=0;
  for(unsigned ep=0;ep<4;ep++)for(unsigned scene=0;scene<(ep<2?3:4);scene++)for(unsigned v=0;v<32;v++) {
    Seed(sn,v);WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e81]=scene;
    ZeldaAstBuildGlyphIndex();CopyFixture(sn);assert(AstBroadcast_EndingSceneSelect(g_ram,&tables));Run(sn,0x8632,0x8656,true);
    assert(ZeldaAstEndingPlaceScene());Run(sn,0x8656,0x8662,false);
    special+=overworld_screen_index>=0x80;
    Seed(sn,v);WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e81]=scene;
    ZeldaAstBuildGlyphIndex();CopyFixture(sn);assert(ZeldaAstEndingSceneLoadPrefix(&tables));Run(sn,0x862a,0x8662,true);
    assert(ZeldaAstEndingSceneAnimatedTiles());Run(sn,0x8662,0x8682,false);
    uint8 palette;assert(ZeldaAstEndingSceneSelectGraphics(&tables,&palette));Run(sn,0x8682,0x86ac,false);
    assert((sn->cpu->a&0xff)==palette);
    InitializeTilesets();Run(sn,0x86ac,0x86b1,false);
    assert(ZeldaAstEndingScenePalettes(palette));Run(sn,0x86b1,0x86c1,false);
    ZeldaAstEndingHudPalette();Run(sn,0x86c1,0x86c8,false);
    ZeldaAstBuildIntroTiles();Run(sn,0x86c8,0x86cc,false);
    Overworld_LoadPalettesInner();Run(sn,0x86cc,0x86cf,false);
    Overworld_SetFixedColAndScroll();Run(sn,0x86cf,0x86d3,false);
    ZeldaAstEndingFollowerGraphics();Run(sn,0x86d3,0x86e2,false);
    if(overworld_screen_index>=0x80) Palette_SetOwBgColor();
    Run(sn,0x86e2,0x86ec,false);
    if(v<2) {
      Seed(sn,v);WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e81]=scene;
      ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();text_render_state=6;
      CopyFixture(sn);
      dialogue_scratch=ep==3 || scene==(ep==2?3:2);
      assert(ZeldaAstEndingSceneLoadGraphics(&tables,&messages));Run(sn,0x862a,0x872b,true);
      assert(subsubmodule_index==1);dialogue_scratch=false;
    }
  }
  Seed(sn,0);WORD(g_ram[0x2b2])=0;g_ram[0x1e81]=0;dungeon_room_index=0x65;uint8 before[0x20000];memcpy(before,g_ram,sizeof(before));
  assert(!ZeldaAstEndingPlaceScene()&&!memcmp(before,g_ram,sizeof(before)));
  dungeon_room_index=0xffff;memcpy(before,g_ram,sizeof(before));
  assert(!ZeldaAstEndingPlaceScene()&&!memcmp(before,g_ram,sizeof(before)));
  printf("week=%u comparisons=%u special_placements=%u cpu_steps=%llu\n",week,cases,special,steps);
  snes_free(sn);free(rom);free(assets);return 0;
}
