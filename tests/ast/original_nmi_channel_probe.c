#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/nmi.h"
#include "snes/dma.h"

int main(int argc,char **argv) {
  assert(argc==4); size_t os,as; unsigned week=atoi(argv[3]);
  uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000 && week>=1 && week<=4 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,prior_oam,subroutine,fixture,steps,wram_nonstack,vram,cgram,oam,channel_match");
  for(unsigned prior=0;prior<2;prior++)for(unsigned text=0;text<2;text++)for(unsigned f=0;f<16;f++) {
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); dma_reset(g_zenv.dma); memset(g_ram,0,0x20000);
    for(unsigned i=0;i<0x220;i++)g_ram[0x800+i]=(i*29+f*11)&255;
    for(unsigned i=0;i<398;i++)g_ram[0xc780+i]=(i*13+f*23)&255;
    for(unsigned i=0;i<0x7e0;i++)g_ram[0x10000+i]=(i*7+f)&255;
    for(unsigned i=0;i<0x8000;i++)sn->ppu->vram[i]=g_zenv.ppu->vram[i]=(uint16)(i*11+0x4321);
    for(unsigned i=0;i<256;i++)main_palette_buffer[i]=(i*13+f*17)&0x7fff;
    flag_update_hud_in_nmi=f&3; flag_update_cgram_in_nmi=(f>>2)&1; word_7E0219=0x6000;
    nmi_disable_core_updates=2; nmi_subroutine_index=text?2:0;
    memcpy(ref_ram,g_ram,0x20000);
    snes_write(sn,0x2115,0x80);snes_write(sn,0x4300,prior?0:1);snes_write(sn,0x4301,prior?4:0x18);
    dma_write(g_zenv.dma,0x4300,prior?0:1);dma_write(g_zenv.dma,0x4301,prior?4:0x18);
    Cpu *c=sn->cpu;c->k=0x80;c->pc=0x8ba1;c->db=0;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    unsigned steps=0,minsp=c->sp;
    while(!(c->k==0x80&&c->pc==0x8000&&c->sp==0x1ff)) {assert(++steps<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
    NMI_DoUpdates();
    unsigned wr=0,v=0,cg=0,o=0;
    for(unsigned i=0;i<0x20000;i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i])wr++;
    for(unsigned i=0;i<0x8000;i++)v+=sn->ppu->vram[i]!=g_zenv.ppu->vram[i];
    for(unsigned i=0;i<256;i++)cg+=sn->ppu->cgram[i]!=g_zenv.ppu->cgram[i];
    for(unsigned i=0;i<0x110;i++)o+=sn->ppu->oam[i]!=g_zenv.ppu->oam[i];
    unsigned same=sn->dma->channel[0].mode==g_zenv.dma->channel[0].mode && sn->dma->channel[0].bAdr==g_zenv.dma->channel[0].bAdr;
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,prior,text?2:0,f,steps,wr,v,cg,o,same);fflush(stdout);if(wr||v||cg||o||!same)return 1;
  }
  snes_free(sn);return 0;
}
