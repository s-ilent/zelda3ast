#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"

// Original bottled-item insertion, not drinking or the enclosing receipt.
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,changed=0,new_bottles=0,filled=0,instructions=0;
  const uint8 contents[]={0,1,2,3,9};
  for(unsigned item=0;item<0x50;item++)for(unsigned fixture=0;fixture<625;fixture++) {
    memset(g_ram,0,sizeof(ref_ram));
    unsigned n=fixture;
    uint8 before[4];
    for(unsigned k=0;k<4;k++){before[k]=contents[n%5];link_bottle_info[k]=before[k];n/=5;}
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x89;c->pc=0x8946;c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0x30);c->a=c->x=0;c->y=item;ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x89||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    ItemReceipt_GiveBottledItem(item);
    if(memcmp(g_ram+16,ref_ram+16,minsp+1-16)||memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00)) {
      fprintf(stderr,"week=%u item=%02x fixture=%u WRAM mismatch\n",week,item,fixture);return 1;
    }
    unsigned writes=0;
    for(unsigned k=0;k<4;k++)if(before[k]!=link_bottle_info[k]){writes++;new_bottles+=before[k]<2;filled+=before[k]==2;}
    assert(writes<=1);changed+=writes;cases++;instructions+=steps;
  }
  printf("week=%u bottles=%u changed=%u allocated=%u filled=%u instructions=%u\n",week,cases,changed,new_bottles,filled,instructions);snes_free(sn);return 0;
}
