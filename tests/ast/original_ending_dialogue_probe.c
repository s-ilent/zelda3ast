// Original ending dialogue wrappers, independent initialization and consecutive
// rendering calls. No scene loader, actor postamble, NMI or physical pixels.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/messaging.h"
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    return c->ram[(bank-0x10)*0x1000+addr-0x5000];
  return __real_cart_read(c,bank,addr);
}
static unsigned minsp, message, fixture, frame;
static unsigned long long steps, calls;
static void Run(Snes *sn, unsigned addr) {
  Cpu *c=sn->cpu;c->k=addr>>16;c->pc=addr;c->db=c->k;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned n=0;
  while (!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x6b)) {
    assert(++n<1000000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
  }
  steps+=n;calls++;
  for(unsigned i=0;i<0x20000;i++) {
    // Existing original dialogue test excludes these CPU scratch regions.
    if(i<16 || (i>=0xbd && i<=0xcd) || (i>minsp && i<=0x1ff))continue;
    if(g_ram[i]!=sn->ram[i]) {
      fprintf(stderr,"msg=%03x fixture=%u frame=%u entry=%06x WRAM %05x native=%02x ref=%02x state=%u/%u\n",message,fixture,frame,addr,i,g_ram[i],sn->ram[i],text_render_state,sn->ram[0x1cd4]);abort();
    }
  }
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
}
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;uint8 *orig=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false));assert(ZeldaConfigureAstCampaign(orig,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  static const unsigned messages[]={0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xeb,0x14a,0x13b,0x13c,0x13d,0x13e,0x13f,0x140,0x14b,0x160};
  unsigned sequences=0;
  for(unsigned m=0;m<countof(messages);m++)for(fixture=0;fixture<4;fixture++) {
    message=messages[m];frame=0;
    snes_reset(sn,true);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();main_module_index=0x17;submodule_index=0x2e;
    link_y_coord=fixture&1?0x20:0x90;BG2VOFS_copy2=fixture&2?0x10:0;
    memset(g_ram+0x11200,0x53+fixture,0x600);memset(g_ram+0x10000,0x49,0x800);memset(g_ram+0x14000,0x71,0x1000);
    dialogue_message_index=message;memset(g_ram+0x1002,0x63+fixture,0x300);memset(g_ram+0x1300,0x22+fixture,0x100);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));memcpy(sn->cart->ram,g_zenv.sram,0x4000);minsp=0x1ff;
    assert(ZeldaAstInitializeEndingDialogue());Run(sn,0x8e9bd5);
    for(frame=1;frame<=1000 && text_render_state!=4;frame++) {
      filtered_joypad_H=ref_ram[0xf4]=fixture&2?0xc0:0;
      filtered_joypad_L=ref_ram[0xf6]=fixture&2?0xff:0;
      assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd);
    }
    assert(text_render_state==4 && frame<=1000);
    for(unsigned j=0;j<3;j++,frame++){assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd);}
    text_render_state=ref_ram[0x1cd4]=5;
    assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd);assert(text_render_state==6);
    for(unsigned j=0;j<3;j++,frame++){assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd);}
    assert(main_module_index==0x17 && submodule_index==0x2e);sequences++;
  }
  // Original valid no-op state 1, invalid dispatch/context rejected unchanged.
  text_render_state=ref_ram[0x1cd4]=1;assert(ZeldaAstRenderEndingDialogue());Run(sn,0x8e9bdd);
  text_render_state=ref_ram[0x1cd4]=7;assert(!ZeldaAstRenderEndingDialogue());
  // Scratch differs after independent calls; test guards against local snapshot.
  memcpy(ref_ram,g_ram,sizeof(ref_ram));assert(!ZeldaAstRenderEndingDialogue());assert(!memcmp(ref_ram,g_ram,sizeof(ref_ram)));
  main_module_index=0x0a;memcpy(ref_ram,g_ram,sizeof(ref_ram));assert(!ZeldaAstInitializeEndingDialogue()&&!ZeldaAstRenderEndingDialogue());assert(!memcmp(ref_ram,g_ram,sizeof(ref_ram)));
  printf("week=%u sequences=%u calls=%llu instructions=%llu\n",week,sequences,calls,steps);snes_free(sn);
}
