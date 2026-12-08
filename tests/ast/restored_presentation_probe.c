// Bounded restoration presentation continuations; no reference output copying.
#define main previous_compare_main
#include "compare_probe.c"
#undef main
#include "snes/snes_regs.h"
static unsigned audio_writes, audio_value;
static bool watch_audio;
void __real_zelda_apu_write(uint32_t address, uint8_t value);
void __wrap_zelda_apu_write(uint32_t address, uint8_t value) {
  if (watch_audio) { assert(address==APUI00); ++audio_writes; audio_value=value; }
  __real_zelda_apu_write(address,value);
}
static void compare_ppu(Ppu *a, Ppu *b, bool save, const uint16 *tile_a, const uint16 *tile_b) {
  assert(!memcmp(a->vram,b->vram,sizeof a->vram));
  assert(!memcmp(a->cgram,b->cgram,sizeof a->cgram));
  assert(!memcmp(a->oam,b->oam,sizeof a->oam));
  assert(a->forcedBlank==b->forcedBlank && a->brightness==b->brightness && a->mode==b->mode);
  assert(a->vramPointer==b->vramPointer && a->vramIncrement==b->vramIncrement && a->vramIncrementOnHigh==b->vramIncrementOnHigh);
  assert(a->cgramPointer==b->cgramPointer && a->cgramSecondWrite==b->cgramSecondWrite && a->cgramBuffer==b->cgramBuffer);
  assert(!memcmp(a->screenEnabled,b->screenEnabled,sizeof a->screenEnabled));
  for (unsigned i=0;i<4;++i) {
    assert(a->bgLayer[i].hScroll==b->bgLayer[i].hScroll && a->bgLayer[i].vScroll==b->bgLayer[i].vScroll);
    assert(a->bgLayer[i].tilemapAdr==b->bgLayer[i].tilemapAdr);
    if(save && i>=2) {
      // Historical save setup writes only BG1/2 tile bases. Assert both
      // inactive base values are unchanged, rather than claim equality.
      assert(a->bgLayer[i].tileAdr==tile_a[i] && b->bgLayer[i].tileAdr==tile_b[i]);
    } else assert(a->bgLayer[i].tileAdr==b->bgLayer[i].tileAdr);
    assert(a->bgLayer[i].tilemapWider==b->bgLayer[i].tilemapWider && a->bgLayer[i].tilemapHigher==b->bgLayer[i].tilemapHigher);
  }
}
int main(int argc,char **argv) {
  assert(argc==4); bool save=!strcmp(argv[3],"save-fade"); assert(save || !strcmp(argv[3],"logo")); size_t size,asize;
  uint8 *rom=ReadWholeFile(argv[1],&size), *assets=ReadWholeFile(argv[2],&asize);
  assert(rom && assets && ZeldaInstallAssetPack(assets,asize));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(EmuInitializeAstReference(rom,size)); unsigned week=rom[0x7fd2]-'0';
  assert(Sprite_ConfigureAst(rom,size,week,true) && ZeldaConfigureAstCampaign(rom,size,week));
  assert(!ZeldaAstStepRestoredLogo() && !ZeldaAstStepRestoredSaveFade() && !ZeldaAstStepRestoredTitleGraphics());
  assert(!EmuRunRestoredLogoReferenceStep(0,0) && !EmuRunRestoredSaveFadeReferenceStep(0,0) && !EmuRunRestoredTitleGraphicsReferenceStep(0));
  assert(EmuRunReferenceFrame(0,1));
  unsigned seed_steps=1;
  if (save) {
    // The unported intervening logo/title is reference-only preparation of
    // a NEW independent fixture. No attachment after this explicit seed.
    while (!(g_snes->cpu->k==0x80 && g_snes->cpu->pc==0x8088 &&
             g_snes->ram[0x10]==0 && g_snes->ram[0x11]==1 && g_snes->ram[0xb0]==2)) {
      assert(seed_steps++ < 1000);
      assert(EmuRunReferenceFrame(seed_steps%20==1 ? 0x108:0,1));
    }
  }
  assert(EmuAttachAstComparison());
  unsigned frames=save?4:1;
  for(unsigned i=0;i<frames;++i) assert(EmuCompareAstFrameWithIntroScratch(0).status==kAstCompare_IntroScratchOnly);
  EmuAstCompareResult entry=EmuCompareAstFrameWithIntroScratch(0);
  assert(entry.status==(save?kAstCompare_IntroSaveScreenBoundary:kAstCompare_IntroPresentationBoundary) &&
         !entry.count[1] && !entry.count[2] && !entry.count[3] && !entry.count[4]);
  assert((g_snes->cpu->k<<16 | g_snes->cpu->pc)==(save?0xa48371:0xa88000));
  // Historical partial-boundary assertions remain in force. Do not seed
  // or normalize any state here. Preserve all preexisting raw differences.
  for(unsigned i=0;i<0x20000;++i) if(g_ram[i]!=g_snes->ram[i]) {
    if(save) assert(i<16 || i==0xc8 || i==0xca || i==0xcb || i==0xcd || (i>=0x1ef && i<=0x1fd));
    else assert(i==0x0e || i==0x0f || (i>=0x1f0 && i<=0x1ff));
  }
  fprintf(stderr,"PRESENTATION_SEED,%u,%s,%u,%u,%04x\n",week,argv[3],seed_steps,entry.count[0],g_snes->cpu->sp);
  static uint8 native_before[0x20000],ref_before[0x20000],sram_before[0x4000];
  memcpy(native_before,g_ram,sizeof native_before); memcpy(ref_before,g_snes->ram,sizeof ref_before);
  memcpy(sram_before,g_zenv.sram,sizeof sram_before);
  uint16 tile_a[4],tile_b[4];
  for(unsigned i=0;i<4;++i) {
    tile_a[i]=g_zenv.ppu->bgLayer[i].tileAdr; tile_b[i]=g_snes->ppu->bgLayer[i].tileAdr;
    if(save && i>=2) fprintf(stderr,"INACTIVE_BG_TILE_BASE,%u,%04x,%04x\n",i+1,tile_a[i],tile_b[i]);
  }
  setvbuf(stdout,NULL,_IOLBF,0);
  puts("week,step,pc,hold_count,forced_blank,brightness,wram_raw,stack_raw,vram,cgram,oam,sram,audio_writes,audio_value");
  for(unsigned step=0;step<(save?16u:194u);++step) {
    assert(!ZeldaAstStepRestoredTitleGraphics());
    assert(!EmuRunRestoredTitleGraphicsReferenceStep(0));
    watch_audio=true;
    assert(save?ZeldaAstStepRestoredSaveFade():ZeldaAstStepRestoredLogo());
    watch_audio=false;
    assert(save?EmuRunRestoredSaveFadeReferenceStep(step,0):EmuRunRestoredLogoReferenceStep(step,0));
    assert(audio_writes==(save?1:0) && audio_value==(save?11:0));
    if(save) assert(g_snes->apu->inPorts[0]==11);
    compare_ppu(g_zenv.ppu,g_snes->ppu,save,tile_a,tile_b);
    assert(!memcmp(g_ram,native_before,sizeof native_before));
    assert(!memcmp(g_zenv.sram,sram_before,sizeof sram_before) && !memcmp(g_zenv.sram,g_snes->cart->ram,sizeof sram_before));
    unsigned raw=0,stack=0;
    for(unsigned i=0;i<0x20000;++i) {
      if(g_snes->ram[i]!=ref_before[i]) {
        assert(!save && i>=0x1f7 && i<=0x1fc);
        if(!step) fprintf(stderr,"LOGO_STACK_CHANGE,%04x,%02x,%02x\n",i,ref_before[i],g_snes->ram[i]);
      }
      if(g_ram[i]!=g_snes->ram[i]) {++raw; if(i>=0x100 && i<0x200) ++stack;}
    }
    assert(raw==(save?entry.count[0]:10));
    if(!save) assert(stack==8);
    assert(g_zenv.ppu->brightness==(save?step:step?15:0) && g_zenv.ppu->forcedBlank==(!save && step==0));
    printf("%u,%u,%02x%04x,%u,%u,%u,%u,%u,0,0,0,0,%u,%u\n",week,step,g_snes->cpu->k,g_snes->cpu->pc,save?step:step<2?0:step-1,g_zenv.ppu->forcedBlank,g_zenv.ppu->brightness,raw,stack,audio_writes,audio_value);
  }
  if(!save) {
    memcpy(ref_before,g_snes->ram,sizeof ref_before);
    for(unsigned step=0;step<3;++step) {
      assert(ZeldaAstStepRestoredTitleGraphics());
      assert(EmuRunRestoredTitleGraphicsReferenceStep(step));
      Ppu *a=g_zenv.ppu,*b=g_snes->ppu;
      compare_ppu(a,b,false,tile_a,tile_b);
      assert(a->mode==3 && a->forcedBlank && !a->brightness);
      assert(a->objTileAdr1==b->objTileAdr1 && a->objTileAdr2==b->objTileAdr2 && a->objSize==b->objSize);
      assert(a->oamAdr==b->oamAdr && a->oamSecondWrite==b->oamSecondWrite);
      assert(a->mosaicEnabled==b->mosaicEnabled && a->mosaicSize==b->mosaicSize);
      assert(!memcmp(a->m7matrix,b->m7matrix,sizeof a->m7matrix));
      assert(a->windowsel==b->windowsel && !memcmp(a->screenWindowed,b->screenWindowed,sizeof a->screenWindowed));
      assert(a->window1left==b->window1left && a->window1right==b->window1right && a->window2left==b->window2left && a->window2right==b->window2right);
      assert(a->clipMode==b->clipMode && a->preventMathMode==b->preventMathMode && a->addSubscreen==b->addSubscreen);
      assert(a->subtractColor==b->subtractColor && a->halfColor==b->halfColor && a->mathEnabled==b->mathEnabled);
      assert(a->fixedColorR==b->fixedColorR && a->fixedColorG==b->fixedColorG && a->fixedColorB==b->fixedColorB);
      assert(!memcmp(g_ram,native_before,sizeof native_before));
      assert(!memcmp(g_zenv.sram,sram_before,sizeof sram_before) && !memcmp(g_zenv.sram,g_snes->cart->ram,sizeof sram_before));
      unsigned raw=0,stack=0;
      for(unsigned i=0;i<0x20000;++i) {
        if(g_snes->ram[i]!=ref_before[i]) assert(i>=0x100 && i<0x200);
        if(g_ram[i]!=g_snes->ram[i]) {++raw; if(i>=0x100 && i<0x200) ++stack;}
      }
      assert(raw==10 && stack==8 && !audio_writes);
      printf("%u,%u,%02x%04x,192,1,0,%u,%u,0,0,0,0,0,0\n",week,194+step,g_snes->cpu->k,g_snes->cpu->pc,raw,stack);
    }
  }
  assert(!ZeldaAstStepRestoredTitleGraphics() && !EmuRunRestoredTitleGraphicsReferenceStep(3));
  assert(!ZeldaAstStepRestoredLogo() && !EmuRunRestoredLogoReferenceStep(194,0));
  assert(!ZeldaAstStepRestoredSaveFade() && !EmuRunRestoredSaveFadeReferenceStep(16,0));
  assert(g_zenv.ast_intro_presentation_pending==!save && g_zenv.ast_intro_save_pending==save && !EmuAstMatchedFrames());
  EmuShutdownReference(); return 0;
}
