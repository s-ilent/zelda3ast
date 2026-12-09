#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/load_gfx.h"
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,instructions=0;
  for(unsigned gfx=0;gfx<57;gfx++)for(unsigned f=0;f<4;f++) {
    memset(g_ram,0,sizeof(ref_ram));
    for(unsigned i=16;i<sizeof(ref_ram);i++)g_ram[i]=i*17+(i>>8)*29+f*31;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x8e;c->pc=0x856d;c->dp=0;c->e=false;c->sp=0x1fc;
    cpu_setFlags(c,0x30);c->a=gfx;c->x=c->y=0;ref_ram[0x1fd]=0xff;ref_ram[0x1fe]=0x7f;ref_ram[0x1ff]=0x8e;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x8e||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<100000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    DecodeAnimatedSpriteTile_variable(gfx);
    // Original decompression source/destination CPU temporaries $C8-$CD
    // are not used by the native decompressor (existing loader exclusion).
    unsigned diffs=0;
    for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&!(j>=0xc8&&j<=0xcd)&&g_ram[j]!=ref_ram[j]){
      if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
    }
    if(diffs){fprintf(stderr,"week=%u gfx=%u fixture=%u diffs=%u\n",week,gfx,f,diffs);return 1;}
    cases++;instructions+=steps;
  }
  printf("week=%u graphics=%u instructions=%u\n",week,cases,instructions);snes_free(sn);return 0;
}
