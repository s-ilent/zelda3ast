#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"
#include "src/nmi.h"
#include "src/dungeon.h"

// Valid table indices only; this compares actual CPU routine calls and DMA,
// not physical frame timing. Both avatars and every pose index are tested.
static unsigned run_jsr(Snes *sn, unsigned start, unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=0x80;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  sn->ram[0x1fe]=0xff;sn->ram[0x1ff]=0x7f;
  unsigned steps=0;
  while(!(c->k==0x80 && c->pc==0x8000 && c->sp==0x1ff)){
    assert(++steps<200000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,avatar,pose,fixture,prepare_steps,dma_steps,wram_nonstack,vram,cgram,oam");
  for(unsigned avatar=0;avatar<2;avatar++)for(unsigned pose=0;pose<303;pose++)for(unsigned f=0;f<2;f++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
    for(unsigned i=0x800;i<0xb00;i++)g_ram[i]=(uint8)(i*13+pose*7+f);
    for(unsigned i=0;i<128;i++)bytewise_extended_oam[i]=(i+pose+f)&3;
    for(unsigned i=0x9000;i<0xc000;i++)g_ram[i]=(uint8)(i*19+(i>>8)*11+pose*5+avatar*71);
    for(unsigned i=0xc500;i<0xca00;i++)g_ram[i]=(uint8)(i*3+(i>>8)*5+pose+f);
    link_dma_graphics_index=pose*2;link_dma_var1=(pose%27)*2;link_dma_var2=((pose+9)%27)*2;
    link_dma_var3=(pose%8)*2;link_dma_var4=(pose%3)*2;link_dma_var5=pose%128;
    pushedblocks_some_index=pose%4;bg_tile_animation_countdown=f?1:2;word_7EC00F=(pose%3)*0x400;
    animated_tile_data_src=0xa680+word_7EC00F;animated_tile_vram_addr=0x3b00;
    word_7EC013=f?1:2;word_7EC015=(pose%6)*2;dma_source_addr_9=0xb280;dma_source_addr_14=0xb2e0;
    dma_var6=(pose%8)*32;dma_var7=((pose+1)%8)*32;flag_travel_bird=f?0x20:0;
    g_ram[0x1e7e]=avatar?0x98:0x90;BYTE(overlay_index)=pose&1?0xb5:0;
    flag_update_hud_in_nmi=f;flag_update_cgram_in_nmi=f;word_7E0219=0x6000;
    // Palette high bit is unused by PPU CGRAM writes; use valid BGR555.
    for(unsigned i=0;i<256;i++)main_palette_buffer[i]=(i*17+pose*3)&0x7fff;
    memcpy(ref_ram,g_ram,0x20000);
    for(unsigned i=0;i<0x8000;i++)g_zenv.ppu->vram[i]=sn->ppu->vram[i]=(uint16)(i*29+pose);
    unsigned minsp=0x1ff, prep=run_jsr(sn,0x867c,&minsp);NMI_PrepareSprites();
    unsigned steps=run_jsr(sn,0x8ba1,&minsp);NMI_DoUpdates();
    unsigned wr=0,v=0,c=0,o=0;
    for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]&&!(i>minsp&&i<=0x1ff)){if(wr<10)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);wr++;}
    for(unsigned i=0;i<0x8000;i++)if(g_zenv.ppu->vram[i]!=sn->ppu->vram[i]){if(v<10)fprintf(stderr,"VRAM %04x %04x %04x\n",i,g_zenv.ppu->vram[i],sn->ppu->vram[i]);v++;}
    for(unsigned i=0;i<0x100;i++)c+=g_zenv.ppu->cgram[i]!=sn->ppu->cgram[i];
    for(unsigned i=0;i<0x110;i++)o+=g_zenv.ppu->oam[i]!=sn->ppu->oam[i];
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,avatar,pose,f,prep,steps,wr,v,c,o);fflush(stdout);if(wr||v||c||o)return 1;
  }
  snes_free(sn);return 0;
}
