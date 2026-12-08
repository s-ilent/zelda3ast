// Native title presentation routine compared with the existing reference loop.
#define main previous_compare_main
#include "compare_probe.c"
#undef main
#include "src/ast_restored_title.h"
#ifdef NDEBUG
#error Assertions must remain enabled
#endif
static Ppu *native;
static uint8 native_before[0x20000];
static bool watch;
static unsigned week,policy,frame,page,completed,checks;
static uint16 host_input;
#define flag (g_ram + 0x1fff0)
#define state (ZeldaAstGetRestoredTitleState())
static unsigned page_polls[2], reveal_count, fade_count;
static bool saw_bank1, saw_bank2;
static bool second_page(void) {return policy==2 || policy==3 || (policy>=5 && !((1u<<(policy-5)) & 0x0f0f));}
static unsigned first_polls(void) {return policy==1 || (policy>=5 && !second_page()) ? 2 : 48;}
static uint16 reversed(uint16 x) {uint16 y=0;for(unsigned i=0;i<16;++i)y=(y<<1)|((x>>i)&1);return y;}
static void eq(void) {
  Ppu *a=native,*b=g_snes->ppu;
  assert(!memcmp(a->vram,b->vram,sizeof a->vram));
  assert(!memcmp(a->cgram,b->cgram,sizeof a->cgram));
  assert(!memcmp(a->oam,b->oam,sizeof a->oam));
#define EQ(field) assert(a->field==b->field)
  EQ(brightness); EQ(forcedBlank); EQ(mode); EQ(vramPointer); EQ(vramIncrement); EQ(vramIncrementOnHigh);
  EQ(cgramPointer); EQ(cgramSecondWrite); EQ(cgramBuffer); EQ(oamAdr); EQ(oamSecondWrite); EQ(oamBuffer);
  EQ(objTileAdr1); EQ(objTileAdr2); EQ(objSize); EQ(windowsel); EQ(mosaicEnabled); EQ(mosaicSize);
  EQ(window1left); EQ(window1right); EQ(window2left); EQ(window2right); EQ(clipMode); EQ(preventMathMode);
  EQ(addSubscreen); EQ(subtractColor); EQ(halfColor); EQ(mathEnabled); EQ(fixedColorR); EQ(fixedColorG); EQ(fixedColorB);
  assert(!memcmp(a->screenEnabled,b->screenEnabled,sizeof a->screenEnabled));
  assert(!memcmp(a->screenWindowed,b->screenWindowed,sizeof a->screenWindowed));
  assert(!memcmp(a->m7matrix,b->m7matrix,sizeof a->m7matrix));
  for(unsigned i=0;i<4;++i) {
    EQ(bgLayer[i].hScroll); EQ(bgLayer[i].vScroll); EQ(bgLayer[i].tilemapAdr); EQ(bgLayer[i].tileAdr);
    EQ(bgLayer[i].tilemapWider); EQ(bgLayer[i].tilemapHigher);
  }
#undef EQ
  assert(!memcmp(flag,g_snes->ram+0x1fff0,2));
  assert(!memcmp(g_ram,native_before,0x1fff0) && !memcmp(g_ram+0x1fff2,native_before+0x1fff2,14));
  assert(!memcmp(g_zenv.sram,g_snes->cart->ram,0x4000));
  ++checks;
}
static void row(uint32 pc,const char *event) {
  eq();unsigned raw=0;for(unsigned i=0;i<0x20000;++i)raw+=g_ram[i]!=g_snes->ram[i];
  printf("%u,%u,%u,%u,%06x,%s,%u,%u,%u,%u,%04x,%u,%u\n",week,policy,frame,page,pc,event,state.phase,native->brightness,state.polls,flag[0],host_input,checks,raw);
}
int __real_cpu_runOpcode(Cpu *cpu);
int __wrap_cpu_runOpcode(Cpu *cpu) {
  if(!watch)return __real_cpu_runOpcode(cpu);
  uint32 pc=cpu->k*65536u+cpu->pc;
  if(pc==0xc1f000||pc==0xc3f000) {
    if(pc==0xc1f000) {assert(native&&page==0);assert(!flag[0]&&!flag[1]&&!g_snes->ram[0x1fff0]&&!g_snes->ram[0x1fff1]);}
    else {assert(native&&page==1&&state.phase==kAstTitle_NextPage);row(pc,"timeout");++completed;}
    ++page;reveal_count=fade_count=0;
    assert(ZeldaAstStepRestoredTitleGraphics());
  }
  if(page && page<=2 && (cpu->k==0xc1||cpu->k==0xc3)) {
    bool first=cpu->k==0xc1;unsigned lo=pc&0xffff;
    if(lo==0xf125) {assert(!ZeldaAstStepRestoredTitlePoll(host_input));assert(!ZeldaAstFinishRestoredTitleReloadAfterAudio());assert(!ZeldaAstBeginRestoredTitleRevealAfterAudio());row(pc,"setup");assert(ZeldaAstStepRestoredTitleGraphics());}
    if(lo==0xf16b) {row(pc,"map-palette");assert(ZeldaAstStepRestoredTitleGraphics());}
    if(lo==0xf190) {row(pc,"first-tiles");assert(!ZeldaAstStepRestoredTitleGraphics());}
    if(pc==0xc1f1a2) {assert(!saw_bank1);saw_bank1=true;assert(g_snes->apu->outPorts[0]==0x0f);row(pc,"bank1-reference-only");}
    if(lo==(first?0xf1aa:0xf193)) {
      assert(saw_bank1);row(pc,"before-overlay");
      assert(ZeldaAstBeginRestoredTitleRevealAfterAudio());
      assert(!ZeldaAstBeginRestoredTitleRevealAfterAudio());
    }
    if(lo==(first?0xf1c0:0xf1a9)) {row(pc,"reveal-before");assert(state.phase==kAstTitle_Reveal);assert(ZeldaAstStepRestoredTitlePoll(host_input));++reveal_count;}
    if(lo==(first?0xf1c3:0xf1ac)) row(pc,"reveal-after");
    if(lo==(first?0xf1e7:0xf1d0)) {
      assert(reveal_count==15&&state.phase==kAstTitle_Hold&&cpu->x==48-state.polls);
      assert(reversed(host_input)==g_snes->portAutoRead[0]);row(pc,"poll-before");
      assert(ZeldaAstStepRestoredTitlePoll(host_input));++page_polls[page-1];
    }
    if(lo==(first?0xf1f0:0xf1d9)) row(pc,"poll-no-button");
    if(lo==(first?0xf1fb:0xf1e4)) {assert(state.phase==kAstTitle_Fade);row(pc,"poll-complete");}
    if(lo==(first?0xf206:0xf1ef)) {assert(state.phase==kAstTitle_Fade);assert(ZeldaAstStepRestoredTitlePoll(host_input));++fade_count;}
    if(lo==(first?0xf209:0xf1f2)) row(pc,"fade-after");
    if(lo==(first?0xf22d:0xf216)) {assert(fade_count==15&&state.phase==kAstTitle_ReloadBank);row(pc,"skip");++completed;assert(!ZeldaAstStepRestoredTitlePoll(host_input));}
    if(lo==(first?0xf23f:0xf228)) {assert(state.phase==kAstTitle_ReloadBank&&!saw_bank2);saw_bank2=true;row(pc,"bank2-reference-only");assert(ZeldaAstFinishRestoredTitleReloadAfterAudio());assert(!ZeldaAstFinishRestoredTitleReloadAfterAudio());}
  }
  if(pc==0xa88690 && native) {
    assert(saw_bank1&&saw_bank2&&state.phase==kAstTitle_ResumeIntro);row(pc,"resume-intro");
    assert(completed==(second_page()?2:1));assert(page_polls[0]==first_polls());
    assert(page_polls[1]==(second_page()?2:0));
    fprintf(stderr,"DONE,%u,%u,%u,%u,%u,%u,%u\n",week,policy,frame,completed,page_polls[0],page_polls[1],checks);
    // Stop at the semantic return PC before any later restoration input
    // handling or reference opcode can execute. Not a full logical frame.
    EmuShutdownReference();exit(0);
  }
  return __real_cpu_runOpcode(cpu);
}
int main(int argc,char **argv) {
  assert(argc==4);size_t size,asize;
  uint8 *rom=ReadWholeFile(argv[1],&size),*assets=ReadWholeFile(argv[2],&asize);
  assert(rom&&size==0x400000&&assets&&ZeldaInstallAssetPack(assets,asize));
  week=rom[0x7fd2]-'0';policy=atoi(argv[3]);assert(week>=1&&week<=4&&policy>=1&&policy<=16);
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(EmuInitializeAstReference(rom,size));
  assert(Sprite_ConfigureAst(rom,size,week,true)&&ZeldaConfigureAstCampaign(rom,size,week));
  assert(!ZeldaAstBeginRestoredTitleRevealAfterAudio()&&!ZeldaAstStepRestoredTitlePoll(0)&&!ZeldaAstFinishRestoredTitleReloadAfterAudio());
  assert(EmuRunReferenceFrame(0,1)&&EmuAttachAstComparison());
  assert(EmuCompareAstFrameWithIntroScratch(0).status==kAstCompare_IntroScratchOnly);
  EmuAstCompareResult r=EmuCompareAstFrameWithIntroScratch(0);
  assert(r.status==kAstCompare_IntroPresentationBoundary&&!r.count[1]&&!r.count[2]&&!r.count[3]&&!r.count[4]);
  for(unsigned i=0;i<194;++i) {
    assert(ZeldaAstStepRestoredLogo()&&EmuRunRestoredLogoReferenceStep(i,0));
    assert(!memcmp(g_zenv.ppu->vram,g_snes->ppu->vram,sizeof g_snes->ppu->vram));
    assert(!memcmp(g_zenv.ppu->cgram,g_snes->ppu->cgram,sizeof g_snes->ppu->cgram));
    assert(!memcmp(g_zenv.ppu->oam,g_snes->ppu->oam,sizeof g_snes->ppu->oam));
  }
  assert(!ZeldaAstStepRestoredLogo());native=g_zenv.ppu;
  memcpy(native_before,g_ram,sizeof native_before);watch=true;
  setvbuf(stdout,NULL,_IOLBF,0);puts("week,policy,step,page,pc,event,phase,brightness,polls,skip_flag,input,checks,wram_raw");
  for(frame=0;frame<1500;++frame) {
    host_input=policy>=5?(page_polls[1]>=1?0x108:page_polls[0]>=1?(1u<<(policy-5)):0):policy==1?(page_polls[0]>=1?0x108:0):policy==2?(page_polls[1]>=1?0x108:0):policy==3?(page_polls[1]>=1?0x108:0x80):(page_polls[0]>=47?0x108:0);
    if(!EmuRunReferenceFrame(host_input,1))return 2;

  }
  return 3;
}
