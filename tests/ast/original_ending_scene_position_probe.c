// Original ending scene graphics/overlay/map caller, the complete outer
// scene dispatcher and all five episode paths through terminal save.
// Logical frames and map NMI consumers are compared, not physical BS-X IO.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ending.h"
#include "src/ast_broadcast.h"
#include "src/overworld.h"
#include "src/load_gfx.h"
#include "src/messaging.h"
#include "src/nmi.h"

uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {
  if (b >= 0x10 && b <= 0x12 && a >= 0x5000 && a < 0x6000)
    return c->ram[(b - 0x10) * 0x1000 + a - 0x5000];
  return __real_cart_read(c,b,a);
}
typedef struct Write { uint32_t address; uint8_t value; } Write;
static Write refwrites[32], nativewrites[8];
static unsigned rn, nn;
static bool terminal_active;
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
void __wrap_cart_write(Cart *c, uint8_t b, uint16_t a, uint8_t v) {
  if (b >= 0x10 && b <= 0x12 && a >= 0x5000 && a < 0x6000) {
    c->ram[(b-0x10)*0x1000+a-0x5000]=v; return;
  }
  if (terminal_active && (((b&0x7f)<0x40 && (a==0x4200||a==0x2100||a==0x420c||a==0x420b)) ||
                          (b>=1 && b<=14 && a==0x5000))) {
    assert(rn<32);refwrites[rn++]=(Write){a==0x5000?((uint32_t)b<<16)|a:a,v};return;
  }
  __real_cart_write(c,b,a,v);
}
static void WriteNative(void *ctx, uint16_t a, uint8_t v) {
  (void)ctx;assert(nn<8);nativewrites[nn++]=(Write){a,v};if(a==0x2100)zelda_ppu_write(a,v);
}
static unsigned long long steps;
static unsigned cases;
static unsigned minsp;
static bool dialogue_scratch, map_scratch;
static void Compare(Snes *sn, unsigned start, unsigned end) {
  unsigned diffs=0;
  for (unsigned i=0;i<0x20000;i++) {
    if (i>minsp && i<=0x1ff) continue;
    // Use the existing map and ending-dialogue probe CPU-temporary masks.
    // The cumulative stack bound is reset only at fixture initialization;
    // intermediate graphics-only cases keep the stricter comparison.
    if ((dialogue_scratch || map_scratch) && (i<16 || (i>=0xbd && i<=0xcd))) continue;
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
}
static void RunBank(Snes *sn, unsigned bank, unsigned start, unsigned end, bool reset) {
  Cpu *c = sn->cpu;
  if(reset) {
    c->k = c->db = bank; c->pc = start; c->dp = 0; c->e = false;
    c->sp = 0x1ff; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
  } else assert(c->k==bank && c->pc==start);
  unsigned n = 0;
  while (c->k != bank || c->pc != end) {
    assert(++n < 10000000); cpu_runOpcode(c);
    if (c->sp < minsp) minsp = c->sp;
    while(sn->dma->dmaBusy) dma_doDma(sn->dma);
  }
  Compare(sn,start,end);cases++; steps+=n;
}
static void Run(Snes *sn, unsigned start, unsigned end, bool reset) {
  RunBank(sn,0x82,start,end,reset);
}
static uint8 Counter(void *unused) { (void)unused; return 0xff; }
static void Terminal(Snes *sn, const AstEndingExitProgram *exit) {
  nn=rn=0;terminal_active=true;
  AstBroadcastIo io={NULL,NULL,WriteNative};
  assert(ZeldaAstEndingAdvance(NULL,NULL,NULL,&io)==kAstEndingFrameComplete);
  Cpu *c=sn->cpu;c->k=c->db=0x9c;c->pc=0xcad6;c->dp=0;c->e=false;
  c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned n=0;
  while(c->k!=0x7f||c->pc!=0xc000) {
    assert(++n<1000000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
  Compare(sn,0xcad6,0xc000);
  assert(!memcmp(g_ram,sn->ram,4)); // the terminal checksum/result words
  assert(nn==4&&rn==4);
  for(unsigned i=0;i<4;i++)assert(refwrites[i].address==nativewrites[i].address&&refwrites[i].value==nativewrites[i].value);
  // Record the mapper writes, not a physical BS-X mapper/BIOS execution.
  while(c->k!=0||c->pc!=0xff40){assert(++n<1000000);cpu_runOpcode(c);}
  assert(rn==18);
  for(unsigned i=0;i<14;i++) {
    unsigned k=2+i*4+(i>=8?2:0);
    assert(refwrites[4+i].address==((uint32_t)exit->code[k+3]<<16|0x5000));
    assert(refwrites[4+i].value==(i>=8?0x80:0));
  }
  terminal_active=false;cases++;steps+=n;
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
  minsp=0x1ff;
  memcpy(sn->ram,g_ram,0x20000);memcpy(sn->cart->ram,g_zenv.sram,0x4000);
}
#ifndef AST_ENDING_SCENE_NO_MAIN
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;
  uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  AstEndingTables tables;assert(AstBroadcast_ExtractEndingTables(rom,os,&tables));
  AstEndingSceneMessages messages;assert(ZeldaAstExtractEndingSceneMessages(rom,os,&messages));
  AstEndingExitProgram exit;assert(AstBroadcast_ExtractEndingExit(rom,os,&exit));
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
    if(v<3) {
      Seed(sn,v);WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e81]=scene;
      submodule_index=4; WORD(g_ram[0x4db])=v; ow_entrance_value=0;
      savegame_has_master_sword_flags=v*2;
      for(unsigned i=0;i<0x1000;i++) dung_bg1[i]=i&0xff;
      ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();text_render_state=6;
      CopyFixture(sn);
      dialogue_scratch=ep==3 || scene==(ep==2?3:2);
      assert(ZeldaAstEndingSceneLoadGraphics(&tables,&messages));Run(sn,0x862a,0x872b,true);
      assert(subsubmodule_index==1);dialogue_scratch=false;
      map_scratch=true;
      assert(ZeldaAstEndingSceneLoadOverlay());Run(sn,0x872c,0x8737,true);
      assert(subsubmodule_index==2);
      assert(ZeldaAstEndingSceneLoadMap());Run(sn,0x8738,0x8745,true);
      assert(subsubmodule_index==0);map_scratch=false;
    }
  }
  // Complete outer scene-loader wrapper with independently advanced map
  // uploads between the actual three logical calls. Use valid save/input
  // state and the original postamble; no artificial camera/actor reseeding.
  unsigned composed_start=cases;
  AstEndingPoseTables poses; assert(ZeldaAstExtractEndingPoseTables(rom,os,&poses));
  Sprite_SetAstCounterSource(Counter,NULL);
  for(unsigned ep=0;ep<4;ep++)for(unsigned scene=0;scene<(ep<2?3:4);scene++)for(unsigned v=0;v<4;v++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    main_module_index=0x17;WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e81]=scene;
    submodule_index=ep==3?(scene==0?0x26:0x28+scene*8):4+scene*8;
    unsigned saved=submodule_index;
    g_zenv.sram[0x1c]=v&1;link_sword_type=1;link_shield_type=1;
    WORD(g_ram[0x4db])=v/2;savegame_has_master_sword_flags=(v&1)*2;
    ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();text_render_state=6;
    CopyFixture(sn);map_scratch=true;
    for(unsigned phase=0;phase<3;phase++) {
      frame_counter=sn->ram[0x1a]=phase+1;
      assert(ZeldaAstEndingRunFrame(&tables,&messages,&poses,NULL));RunBank(sn,0x9c,0xcad6,0xcaee,true);
      if(phase) {
        assert(nmi_subroutine_index==4);
        NMI_UpdateSubscreenOverlay();RunBank(sn,0x80,0x8f8a,0x9030,true);
        nmi_subroutine_index=sn->ram[0x17]=0;
      }
      assert(submodule_index==saved+(phase==2?2:0));
    }
    assert(!subsubmodule_index);
  }
  map_scratch=false;
  printf("composed scene wrapper and upload cases=%u\n",cases-composed_start);
  unsigned timeline_start=cases;
  // Start at the actual ending transition, not at a prepared scene. The
  // frame counter/OAM clear are common caller inputs; only the actual map
  // NMI transfer is compared between loader calls, not a full NMI.
  for(unsigned variant=0;variant<(week==4?2:1);variant++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    main_module_index=0x17;WORD(g_ram[0x2b2])=(week-1)*2;
    g_ram[0xf0b5]=variant?8:0;
    link_sword_type=1;link_shield_type=1;
    ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();text_render_state=6;
    CopyFixture(sn);map_scratch=true;
    unsigned frame=0, loads=0;
    while(submodule_index!=0x24) {
      assert(frame<30000);
      unsigned old=submodule_index;
      frame_counter=sn->ram[0x1a]=++frame;
      for(unsigned i=0;i<128;i++)oam_buf[i].y=sn->ram[0x801+4*i]=0xf0;
      assert(ZeldaAstEndingAdvance(&tables,&messages,&poses,NULL)==kAstEndingFrameAdvanced);RunBank(sn,0x9c,0xcad6,0xcaee,true);
      if(old!=submodule_index)fprintf(stderr,"timeline week=%u variant=%u frame=%u %02x->%02x\n",week,variant,frame,old,submodule_index);
      if(nmi_subroutine_index==4 && nmi_disable_core_updates==4) {
        NMI_UpdateSubscreenOverlay();RunBank(sn,0x80,0x8f8a,0x9030,true);
        nmi_subroutine_index=sn->ram[0x17]=0;
        loads++;
      }
    }
    Terminal(sn,&exit);
    printf("timeline week=%u variant=%u frames=%u uploads=%u terminal=PASS\n",week,variant,frame,loads);
  }
  map_scratch=false;
  printf("timeline cases=%u\n",cases-timeline_start);
  unsigned terminal_start=cases;
  for(unsigned v=0;v<32;v++) {
    Seed(sn,v);
    for(unsigned i=0;i<0x4000;i++)g_zenv.sram[i]=(i*23u+(i>>8)*7u+v*19u)&255;
    submodule_index=0x24;g_ram[0x40c]=v==0?0xff:v*2;
    CopyFixture(sn);Terminal(sn,&exit);
  }
  printf("isolated terminal cases=%u\n",cases-terminal_start);
  Seed(sn,0);WORD(g_ram[0x2b2])=0;g_ram[0x1e81]=0;dungeon_room_index=0x65;uint8 before[0x20000];memcpy(before,g_ram,sizeof(before));
  assert(!ZeldaAstEndingPlaceScene()&&!memcmp(before,g_ram,sizeof(before)));
  dungeon_room_index=0xffff;memcpy(before,g_ram,sizeof(before));
  assert(!ZeldaAstEndingPlaceScene()&&!memcmp(before,g_ram,sizeof(before)));
  printf("week=%u comparisons=%u special_placements=%u cpu_steps=%llu\n",week,cases,special,steps);
  snes_free(sn);free(rom);free(assets);return 0;
}
#endif
