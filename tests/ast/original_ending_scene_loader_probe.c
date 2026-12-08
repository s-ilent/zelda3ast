// Original scene-loader boundaries and actual ending dialogue consumer.
// The common world/overlay/map construction between these boundaries is
// deliberately not executed or stubbed. Each isolated slice starts afresh.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ending.h"
#include "src/messaging.h"
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    return c->ram[(bank-0x10)*0x1000+addr-0x5000];
  return __real_cart_read(c,bank,addr);
}
static unsigned minsp, entry, episode, scene, fixture;
static unsigned long long steps, calls;
static void Run(Snes *sn, unsigned addr, unsigned end, bool dialogue_scratch) {
  Cpu *c=sn->cpu;c->k=addr>>16;c->pc=addr;c->db=c->k;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned n=0;entry=addr;
  while (!(c->k==(end>>16) && (end&65535?c->pc==(end&65535):c->sp==0x1ff&&snes_read(sn,(c->k<<16)|c->pc)==0x6b))) {
    assert(++n<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
  }
  steps+=n;calls++;
  assert(c->sp==0x1ff);
  for(unsigned i=0;i<0x20000;i++) {
    if((dialogue_scratch&&(i<16||(i>=0xbd&&i<=0xcd))) || (i>minsp&&i<=0x1ff))continue;
    if(g_ram[i]!=sn->ram[i]) {
      fprintf(stderr,"ep=%u scene=%u fixture=%u entry=%06x WRAM %05x native=%02x ref=%02x\n",episode,scene,fixture,entry,i,g_ram[i],sn->ram[i]);abort();
    }
  }
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
}
static void Init(Snes *sn) {
  snes_reset(sn,true);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
  ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();
  main_module_index=0x17;submodule_index=4;g_ram[0x2b2]=episode*2;g_ram[0x1e81]=scene;
  link_y_coord=fixture&1?0x20:0x90;BG2VOFS_copy2=fixture&2?0x10:0;
  memset(g_ram+0x11200,0x53+fixture,0x600);memset(g_ram+0x10000,0x49,0x800);memset(g_ram+0x14000,0x71,0x1000);
  dialogue_message_index=0x1a;memset(g_ram+0x1002,0x63+fixture,0x300);memset(g_ram+0x1300,0x22+fixture,0x100);
  g_ram[0x1cd4]=4;BGMODE_copy=7;INIDISP_copy=15;HDMAEN_copy=0x80;
}
static void CopyInitial(Snes *sn) {
  memcpy(sn->ram,g_ram,0x20000);memcpy(sn->cart->ram,g_zenv.sram,0x4000);minsp=0x1ff;
}
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;uint8 *orig=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false));assert(ZeldaConfigureAstCampaign(orig,os,week));
  AstEndingSceneMessages messages;assert(ZeldaAstExtractEndingSceneMessages(orig,os,&messages));
  AstEndingSceneMessages saved=messages;
  static const unsigned corrupt[]={0x10708,0x1070b,0x1070c,0x10711,0x10719,0x1071c};
  for(unsigned i=0;i<countof(corrupt);i++){orig[corrupt[i]]^=1;assert(!ZeldaAstExtractEndingSceneMessages(orig,os,&messages));assert(!memcmp(&saved,&messages,sizeof(saved)));orig[corrupt[i]]^=1;}
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  unsigned starts=0, finishes=0, messages_started=0, complete=0, map_tails=0;
  for(episode=0;episode<4;episode++)for(scene=0;scene<4;scene++)for(fixture=0;fixture<4;fixture++) {
    Init(sn);WORD(g_ram[0])=0x1234;WORD(g_ram[2])=0x5678;
    for(unsigned i=0;i<0x8000;i++)sn->ppu->vram[i]=g_zenv.vram[i]=i*7919+fixture*1337;
    snes_write(sn,0x2100,15);zelda_ppu_write(0x2100,15);
    CopyInitial(sn);assert(ZeldaAstEndingSceneBegin());Run(sn,0x82862a,0x828632,false);
    assert(sn->ppu->forcedBlank&&g_zenv.ppu->forcedBlank);
    if(memcmp(g_zenv.vram,sn->ppu->vram,sizeof(sn->ppu->vram))) { unsigned n=0; for(unsigned i=0;i<0x8000;i++) if(g_zenv.vram[i]!=sn->ppu->vram[i] && n++<30) fprintf(stderr,"VRAM %04x %04x != %04x\n",i,g_zenv.vram[i],sn->ppu->vram[i]); fprintf(stderr,"total diff %u\n",n); abort(); } starts++;
  }
  for(episode=0;episode<4;episode++)for(scene=0;scene<256;scene++)for(fixture=0;fixture<2;fixture++) {
    Init(sn);CopyInitial(sn);bool starts_msg=episode==3||scene==(episode==2?3:2);
    assert(ZeldaAstEndingSceneFinishGraphics(&messages));Run(sn,0x8286ec,0x82872b,starts_msg);finishes++;
    assert(subsubmodule_index==1 && BGMODE_copy==9);
    if(!starts_msg){assert(dialogue_message_index==0x1a&&text_render_state==4);continue;}
    messages_started++;assert(dialogue_message_index==messages.message[episode]&&text_render_state==0);
    // Execute actual renderer continuously after the real selection tail
    // for every used scene in which the original loader initializes text.
    if(scene>3||(episode<2&&scene>2))continue;
    unsigned n=0;while(text_render_state!=4&&n++<1000){assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd,0x8e0000,true);}
    assert(n<1000);text_render_state=sn->ram[0x1cd4]=5;
    assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd,0x8e0000,true);assert(text_render_state==6);complete++;
  }
  // The overlay/map algorithms have separate owners. Compare their actual
  // post-return continuations, with arbitrary byte state and wrap conditions.
  for(unsigned stage=1;stage<=2;stage++)for(unsigned sub=0;sub<256;sub++)for(fixture=0;fixture<4;fixture++) {
    episode=0;scene=0;Init(sn);subsubmodule_index=stage;submodule_index=sub;WORD(g_ram[0xc8])=0xffff-fixture;
    music_control=0x14+fixture;sound_effect_ambient=5+fixture;CopyInitial(sn);
    assert(ZeldaAstEndingSceneFinishMapStage());Run(sn,stage==1?0x82872f:0x82873b,stage==1?0x828737:0x828745,false);map_tails++;
  }
  Init(sn);main_module_index=0x0a;CopyInitial(sn);
  assert(!ZeldaAstEndingSceneBegin()&&!ZeldaAstEndingSceneFinishGraphics(&messages)&&!ZeldaAstEndingSceneFinishMapStage());assert(!memcmp(g_ram,sn->ram,0x20000));
  printf("week=%u starts=%u finishes=%u message_starts=%u complete=%u map_tails=%u calls=%llu instructions=%llu\n",week,starts,finishes,messages_started,complete,map_tails,calls,steps);snes_free(sn);
}
