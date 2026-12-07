#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); assert(week>=1&&week<=4);
  size_t os,as; uint8 *rom=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); cart_load(sn->cart,1,rom,os,0x4000);
  static const uint8 variants[]={0,1,0x80}, entrances[]={0,1,0xff};
  puts("week,route_flag,indoors,mosaic,resume_flag,reset_flag,entrance,steps,ref_pc,route,raw_wram_differences,nonstack_wram_differences,ref_stack_bytes,previous_entrance,active_entrance");
  for(unsigned a=0;a<3;a++) for(unsigned bits=0;bits<16;bits++) for(unsigned e=0;e<3;e++) {
    snes_reset(sn,true); memset(g_ram,0x5a,0x20000);
    main_module_index=1;g_ram[0xf3cc]=variants[a];player_is_indoors=bits&1;mosaic_level=(bits>>1)&1;death_var5=(bits>>2)&1;death_var4=(bits>>3)&1;g_ram[0xf3ca]=entrances[e];
    memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=0x82;c->pc=0x81e2;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0;while(c->k!=0x82||(c->pc!=0x81ec&&c->pc!=0x8240)){assert(++steps<64);cpu_runOpcode(c);}
    assert(c->sp==0x1ff||c->sp==0x1fb);
    AstWorldLoadRoute expected=c->pc==0x81ec?kAstWorldLoad_Overworld:c->sp==0x1fb?kAstWorldLoad_DungeonTemporaryEntrance:kAstWorldLoad_Dungeon;
    uint8 previous=0x7d; AstWorldLoadRoute route=ZeldaAstWorldLoadPrepareRoute(&previous); assert(route==expected);
    if(route==kAstWorldLoad_DungeonTemporaryEntrance){assert(previous==ref_ram[0x1ff] && previous==entrances[e]);}
    else assert(previous==0x7d);
    unsigned raw=0,out=0;for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]){raw++;if(!(i>c->sp&&i<=0x1ff)){out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
    printf("%u,%u,%u,%u,%u,%u,%u,%u,82%04x,%u,%u,%u,%u,%u,%u\n",week,variants[a],bits&1,(bits>>1)&1,(bits>>2)&1,(bits>>3)&1,entrances[e],steps,c->pc,route,raw,out,0x1ff-c->sp,previous,g_ram[0xf3ca]);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
