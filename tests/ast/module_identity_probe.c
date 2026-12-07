#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"

// All raw byte values, including invalid values, must have a deliberate result.
// This oracle is independent of the runtime formula: enumerated routing IDs.
static const uint8 ast_semantic[] = {
  0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
  0xff, 21, 22, 23, 24, 0xff, 0xff, 0xff,
};
static void check_codec(void) {
  for(unsigned original=0;original<2;original++) {
    for(unsigned i=0;i<256;i++) {
      uint8 expect=original ? (i<sizeof(ast_semantic)?ast_semantic[i]:0xff) : (i<28?i:0xff);
      assert(ZeldaDecodeMainModule(i,original)==expect);
      if(expect!=0xff) assert(ZeldaEncodeMainModule(expect,original)==i);
      uint8 reverse=0xff;
      if(original) { for(unsigned j=0;j<sizeof(ast_semantic);j++) if(i!=0xff && ast_semantic[j]==i) reverse=j; }
      else if(i<28) reverse=i;
      assert(ZeldaEncodeMainModule(i,original)==reverse);
    }
  }
}
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); assert(week<=4);
  size_t os,as; uint8 *rom=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000 && ZeldaInstallAssetPack(assets,as));
  if(week) { ZeldaInitializeAst(); assert(ZeldaConfigureAstCampaign(rom,os,week)); }
  else ZeldaInitialize();
  ZeldaSetLanguage(NULL); assert(ZeldaAstOriginalCampaign()==(week!=0));
  check_codec();
  unsigned limit=week?24:28;
  for(unsigned i=0;i<limit;i++) {
    uint8 canonical=week?ast_semantic[i]:i;
    if(canonical==0xff) continue;
    memset(g_ram,0x5a,0x20000);
    ZeldaSetMainModule(canonical); ZeldaSetSavedMainModule(canonical);
    assert(ZeldaGetMainModule()==canonical);
    for(unsigned j=0;j<0x20000;j++) assert(g_ram[j]==((j==0x10||j==0x10c)?i:0x5a));
  }
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); cart_load(sn->cart,1,rom,os,week?0x4000:0x2000);
  unsigned bank=week?0x9d:0x8f, start=week?0xf762:0xfdaa;
  unsigned off=((bank&127)*32768)+(start&32767),end=start+(week?29:25);
  assert(rom[off+end-start]==0x6b);
  puts("week,wire,pattern,steps,raw_wram_differences,output_wire,saved_wire,submodule");
  // Every actual dispatcher slot, not just the mapped ones. The AST routine
  // excludes spotlight-open and interface, unlike ALTTP's interface-only guard.
  for(unsigned i=0;i<limit;i++) for(unsigned f=0;f<3;f++) {
    snes_reset(sn,true); memset(g_ram,f==0?0:f==1?0x5a:0xff,0x20000);
    g_ram[0x10]=i; memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=bank;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0;while(c->k!=bank||c->pc!=end){assert(++steps<64);cpu_runOpcode(c);}
    Main_ShowTextMessage(); unsigned diff=0;
    for(unsigned j=0;j<0x20000;j++) if(g_ram[j]!=ref_ram[j]){diff++;fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);}
    printf("%u,%u,%u,%u,%u,%u,%u,%u\n",week,i,f,steps,diff,g_ram[0x10],g_ram[0x10c],g_ram[0x11]);fflush(stdout);if(diff)return 1;
  }
  snes_free(sn);return 0;
}
