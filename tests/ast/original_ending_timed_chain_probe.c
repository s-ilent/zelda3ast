// Consecutive original timed ending bodies with real dialogue/actor consumers.
// Scene construction and frame postamble are explicitly outside this probe.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_broadcast.h"
#include "src/ending.h"
#include "src/messaging.h"
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    return c->ram[(bank-0x10)*0x1000+addr-0x5000];
  return __real_cart_read(c,bank,addr);
}
static uint8 radio,native_radio;
static unsigned rr,rw,nr,nw;
uint8_t __real_snes_cpuRead(Snes *,uint32_t);
void __real_snes_cpuWrite(Snes *,uint32_t,uint8_t);
uint8_t __wrap_snes_cpuRead(Snes *sn,uint32_t a) {
  if((a&0x40ffff)==0x2197){rr++;return radio;}
  return __real_snes_cpuRead(sn,a);
}
void __wrap_snes_cpuWrite(Snes *sn,uint32_t a,uint8_t v) {
  if((a&0x40ffff)==0x2197){assert(rr==rw+1);rw++;radio=v;return;}
  __real_snes_cpuWrite(sn,a,v);
}
static uint8 ReadRadio(void *ctx,uint16 a){(void)ctx;assert(a==0x2197);nr++;return native_radio;}
static void WriteRadio(void *ctx,uint16 a,uint8 v){(void)ctx;assert(a==0x2197&&nr==nw+1);nw++;native_radio=v;}
static const AstBroadcastIo io={NULL,ReadRadio,WriteRadio};
static unsigned minsp,ep,scene,fixture,tick;
static unsigned long long calls,steps,visible,hidden,initializations;
static void Run(Snes *sn,unsigned addr,unsigned end,bool local) {
  Cpu *c=sn->cpu;c->k=addr>>16;c->pc=addr;c->db=c->k;c->dp=0;c->e=false;
  c->sp=local?0x1fd:0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  if(local)WORD(sn->ram[0x1fe])=0x7fff;
  unsigned n=0;
  while(!(c->k==(end>>16)&&(end&65535?c->pc==(end&65535):c->sp==0x1ff&&snes_read(sn,(c->k<<16)|c->pc)==0x6b))) {
    assert(++n<1000000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
  }
  assert(c->sp==0x1ff);steps+=n;calls++;
  // Same pre-existing dialogue DP scratch exclusions. Persistent differences
  // in these temporaries may survive later no-op bodies in a sequence.
  for(unsigned i=0;i<0x20000;i++) {
    if(i<16||(i>=0xbd&&i<=0xcd)||(i>minsp&&i<=0x1ff))continue;
    if(g_ram[i]!=sn->ram[i]) {
      fprintf(stderr,"ep=%u scene=%u fixture=%u tick=%u entry=%06x WRAM %05x %02x != %02x sub=%02x timer=%04x\n",ep,scene,fixture,tick,addr,i,g_ram[i],sn->ram[i],submodule_index,WORD(g_ram[0x1e83]));abort();
    }
  }
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(radio==native_radio&&rr==nr&&rw==nw);
}
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  AstEndingTables tables;AstEndingSceneMessages messages;
  assert(AstBroadcast_ExtractEndingTables(rom,os,&tables));assert(ZeldaAstExtractEndingSceneMessages(rom,os,&messages));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  unsigned sequences=0,radio_cues=0;
  for(ep=0;ep<4;ep++)for(scene=0;scene<(ep<2?3:4);scene++)for(fixture=0;fixture<2;fixture++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();
    main_module_index=0x17;g_ram[0x2b2]=ep*2;g_ram[0x1e81]=scene;
    submodule_index=ep==3?(scene?0x2c+scene*8:0x2e):8+scene*8;
    link_y_coord=fixture?0x20:0x90;BG2VOFS_copy2=fixture?0x10:0;
    text_render_state=6;g_ram[0x1e8c]=ep==3&&scene==2?3:0;
    radio=native_radio=fixture?0xff:0x80;rr=rw=nr=nw=0;minsp=0x1ff;tick=0;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));memcpy(sn->cart->ram,g_zenv.sram,0x4000);
    // Execute real selector, graphics-to-dialogue tail and actor constructor
    // from independent initialized inputs. World loading between them is
    // not performed: these are explicit, independently tested scene bodies.
    assert(AstBroadcast_EndingSceneSelect(g_ram,&tables));Run(sn,0x828632,0x828656,false);
    assert(ZeldaAstEndingSceneFinishGraphics(&messages));Run(sn,0x8286ec,0x82872b,false);
    assert(AstBroadcast_EndingSpawnSceneActors(&tables));Run(sn,0x9ccf13,0x9c8000,true);
    unsigned start=submodule_index,entry=ep!=3?0xcbfb:scene?0xcd45:0xccce;
    unsigned limit=WORD(g_ram[0x1e83])+2;
    unsigned long long before=calls;
    while(submodule_index==start && tick<limit) {
      // No synthetic hide requests or timer changes; the original timed
      // bodies drive every consumer and the countdown until transition.
      tick++;
      filtered_joypad_H=ref_ram[0xf4]=fixture?0xc0:0;
      filtered_joypad_L=ref_ram[0xf6]=fixture?0xff:0;
      unsigned old_msg=dialogue_message_index,old_state=text_render_state;
      assert(ZeldaAstEndingRunTimedBody(&tables,&io));Run(sn,0x9c0000|entry,0x9c8000,true);
      visible+=text_render_state==4;hidden+=text_render_state==6;
      initializations+=text_render_state==0&&(old_state!=0||old_msg!=dialogue_message_index);
    }
    assert(submodule_index!=start&&tick<=limit&&calls>before);
    if(ep==3&&scene==0){assert(rw==1&&radio==(fixture?0x7f:0));radio_cues++;}else assert(!rw);
    printf("ep=%u scene=%u fixture=%u ticks=%u end=%02x\n",ep,scene,fixture,tick,submodule_index);fflush(stdout);sequences++;
  }
  assert(sequences==28&&radio_cues==2&&visible&&hidden&&initializations);
  printf("week=%u sequences=%u calls=%llu instructions=%llu visible=%llu hidden=%llu initializations=%llu radio_cues=%u\n",week,sequences,calls,steps,visible,hidden,initializations,radio_cues);snes_free(sn);
}
