// Live original scheduler -> ending main-loop -> NMI -> terminal boundary.
// Synthetic pre-ending inputs, not a complete playable-hour fixture.
#define AST_ENDING_SCENE_NO_MAIN
#include "original_ending_scene_position_probe.c"
#include "src/audio.h"
#include "snes/dma.h"

static unsigned RunTo(Snes *sn, unsigned bank, unsigned pc, unsigned limit) {
  Cpu *c=sn->cpu;unsigned n=0;
  while(c->k!=bank||c->pc!=pc) {
    assert(++n<limit);cpu_runOpcode(c);
    if(c->sp<minsp)minsp=c->sp;
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
  return n;
}
static unsigned MainLoop(Snes *sn, bool terminal) {
  Cpu *c=sn->cpu;c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;
  c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  return terminal?RunTo(sn,0x7f,0xc000,2000000):RunTo(sn,0x80,0x8088,2000000);
}
static unsigned Nmi(Snes *sn) {
  Cpu *c=sn->cpu;c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;
  c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  sn->ram[0x1fc]=0x30;sn->ram[0x1fd]=0x88;sn->ram[0x1fe]=0x80;sn->ram[0x1ff]=0x80;
  return RunTo(sn,0x80,0x8088,2000000);
}
int main(int argc,char **argv) {
  assert(argc>=4&&argc<=6);size_t os,as;
  uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(os==0x100000&&week>=1&&week<=4);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  AstEndingExitProgram exit;assert(AstBroadcast_ExtractEndingExit(rom,os,&exit));
  Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  unsigned variant=argc>=5?atoi(argv[4]):0;
  unsigned minute=argc>=6?atoi(argv[5]):57;assert(minute==56||minute==57);
  assert(variant==0||(variant==1&&week==4));
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);sn->astReference=true;
  memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
  main_module_index=5;WORD(g_ram[0x2b2])=(week-1)*2;
  g_ram[0xf0b5]=variant?8:0;g_zenv.sram[0x2412]=week*29;link_sword_type=1;link_shield_type=1;
  g_ram[0x1e7e]=0x90;dma_source_addr_9=0xb280;dma_source_addr_14=0xb2e0;animated_tile_data_src=0xa680;animated_tile_vram_addr=0x3b00;
  g_ram[0x1fff9]=0;g_ram[0x1ffff]=minute;WORD(g_ram[0x1fffa])=3600;WORD(g_ram[0x4d5])=minute==56?0x55:0x56;
  ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();text_render_state=6;
  g_zenv.ast_reference_seeded=true;CopyFixture(sn);map_scratch=true;
  unsigned frame=0;
  while(!ZeldaAstEpisodeCompleted()) {
    assert(frame++<30000);
    bool terminal=main_module_index==0x17&&submodule_index==0x24;
    if(terminal){nn=rn=0;terminal_active=true;}
    unsigned old=submodule_index;
    steps+=MainLoop(sn,terminal);
    if(!terminal)steps+=Nmi(sn);
    assert(!ZeldaRunFrame(0));
    if(frame<5||old!=submodule_index||terminal)fprintf(stderr,"live week=%u variant=%u frame=%u module=%02x sub=%02x->%02x\n",week,variant,frame,main_module_index,old,submodule_index);
    if(memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))) {
      unsigned count=0;for(unsigned i=0;i<0x8000;i++)if(g_zenv.ppu->vram[i]!=sn->ppu->vram[i]){
        if(count++<24)fprintf(stderr,"VRAM %04x %04x != %04x\n",i,g_zenv.ppu->vram[i],sn->ppu->vram[i]);}
      fprintf(stderr,"VRAM mismatches %u; dma src %04x %04x %04x %04x; animation %04x %04x\n",count,dma_source_addr_0,dma_source_addr_1,dma_source_addr_2,dma_source_addr_3,animated_tile_data_src,animated_tile_vram_addr);
    }
    Compare(sn,0x808d,terminal?0xc000:0x8088);cases++;
    assert(ZeldaAstEpisodeCompleted()==terminal);
    if(terminal){
      assert(!memcmp(g_ram,sn->ram,4));
      assert(rn==4&&refwrites[0].address==0x4200&&refwrites[0].value==0);
      assert(refwrites[1].address==0x2100&&refwrites[1].value==0x80);
      assert(refwrites[2].address==0x420c&&refwrites[2].value==0);
      assert(refwrites[3].address==0x420b&&refwrites[3].value==0);
      assert(g_zenv.ppu->forcedBlank&& !g_zenv.dma->dmaBusy);
      for(unsigned i=0;i<8;i++)assert(!g_zenv.dma->channel[i].hdmaActive&&!g_zenv.dma->channel[i].dmaActive);
      steps+=RunTo(sn,0,0xff40,1000000);assert(rn==18);
      for(unsigned i=0;i<14;i++) {
        unsigned k=2+i*4+(i>=8?2:0);
        assert(refwrites[4+i].address==((uint32_t)exit.code[k+3]<<16|0x5000));
        assert(refwrites[4+i].value==(i>=8?0x80:0));
      }
      terminal_active=false;
    }
  }
  uint8 before[0x20000],save[0x4000];memcpy(before,g_ram,sizeof(before));memcpy(save,g_zenv.sram,sizeof(save));
  int debug_frames=frame_ctr_dbg;
  ZeldaRunFrameInternal(0,1);assert(!ZeldaRunFrame(0));assert(frame_ctr_dbg==debug_frames);
  assert(!memcmp(before,g_ram,sizeof(before))&&!memcmp(save,g_zenv.sram,sizeof(save)));
  ZeldaReset(true);assert(!ZeldaAstEpisodeCompleted());
  assert(!memcmp(save,g_zenv.sram,sizeof(save)));
  printf("live week=%u variant=%u minute=%u frames=%u cpu_steps=%llu\n",week,variant,minute,cases,steps);
  snes_free(sn);free(rom);free(assets);return 0;
}
