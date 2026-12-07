#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
#include "src/nmi.h"
static unsigned minsp;
static void RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;minsp=sp;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
  }
}
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false)); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0, uploads=0, changed=0;
  for(unsigned color=0;color<2;color++)for(unsigned fixture=0;fixture<16;fixture++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
    submodule_index=22;orange_blue_barrier_state=color;
    for(unsigned i=0;i<0x200;i++)g_ram[0xb340+i]=i*7+fixture;
    for(unsigned i=0;i<0x2000;i++)dung_bg2_attr_table[i]=(i+fixture*17)&255;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    for(unsigned f=1;f<=16;f++) {
      memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
      ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
      RunTo(sn,0x82978c,0x828000,0,0x30,0x1fd);
      Module07_16_UpdatePegs();
      unsigned diffs=0;
      for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]) {
        if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
      if(diffs){fprintf(stderr,"week=%u color=%u fixture=%u f=%u diffs=%u\n",week,color,fixture,f,diffs);return 1;}
      if(nmi_subroutine_index==23){
        nmi_subroutine_index=ref_ram[0x17]=0;
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,0x8092b3,0x808000,0,0x30,0x1fd);NMI_UpdatePegTiles();
        assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));uploads++;
      }
      cases++;
    }
    assert(submodule_index==0&&subsubmodule_index==0);
    for(unsigned i=0;i<0x2000;i++){uint8 v=(i+fixture*17)&255; if((v&0xfe)==0x66){v^=1;changed++;}assert(dung_bg2_attr_table[i]==v);}
  }
  printf("week=%u peg_calls=%u uploads=%u changed=%u\n",week,cases,uploads,changed);snes_free(sn);return 0;
}
