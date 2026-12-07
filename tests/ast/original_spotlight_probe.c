#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/load_gfx.h"
#include "snes/dma.h"

static unsigned RunSpotlight(Snes *sn, unsigned addr, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=0x80;c->pc=addr;c->db=0x80;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  // Routine waits for the vertical counter to reach scanline 192.
  // Isolated routine fixture, not a real-time frame or IRQ test.
  sn->vPos=200; sn->hPos=0;
  unsigned steps=0;
  while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x6b)) {
    assert(++steps<300000);cpu_runOpcode(c);
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
int main(int argc,char **argv) {
  assert(argc==4); size_t os,as;
  uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(os==0x100000 && week>=1 && week<=4);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false)); assert(ZeldaConfigureAstCampaign(orig,os,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,x,y,fixture,step,radius,ref_steps,wram_raw,wram_non_scratch,dma_config,vram,cgram,oam");
  for(unsigned f=0;f<2;f++) for(unsigned x=0;x<5;x++) for(unsigned y=0;y<5;y++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);dma_reset(g_zenv.dma);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    // Nonzero sentinels around both buffers catch overly broad copies/clears.
    memset(g_ram+0x1af0,0x52,0x200);memset(g_ram+0x16ff0,0x73,0x200);memset(g_ram+0x1dba0,0xa7,480);
    main_module_index=3;submodule_index=15;saved_module_for_menu=3;player_is_indoors=1;
    BG2HOFS_copy2=0x200;BG2VOFS_copy2=0x600;
    link_x_coord=0x200+x*56;link_y_coord=0x600+y*50;
    TM_copy=0x17;TS_copy=2;queued_music_control=f?0x15:0xff;music_control=0x66;
    memcpy(ref_ram,g_ram,0x20000);
    unsigned minsp=0x1ff;
    for(unsigned step=0;step<18;step++) {
      unsigned steps=RunSpotlight(sn,step?0xdb3e:0xdac1,&minsp);
      if(step)IrisSpotlight_ConfigureTable();else Spotlight_open();
      unsigned raw=0,out=0;
      for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=ref_ram[i]) {
        raw++;if(i>=16 && !(i>minsp && i<=0x1ff)){out++;if(out<=20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
      }
      unsigned dma=0;
      for(unsigned ch=6;ch<=7;ch++)for(unsigned reg=0;reg<8;reg++) {
        // DAS0/1 are not configured by the spotlight routine; the other
        // HDMA registers are compared directly through the DMA interface.
        if(reg==5 || reg==6)continue;
        unsigned adr=0x4300+ch*16+reg;
        if(dma_read(g_zenv.dma,adr)!=dma_read(sn->dma,adr)) {dma++;fprintf(stderr,"DMA %04x %02x %02x\n",adr,dma_read(g_zenv.dma,adr),dma_read(sn->dma,adr));}
      }
      unsigned vram=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
      unsigned cgram=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
      unsigned oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
      printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,x,y,f,step,spotlight_var1,steps,raw,out,dma,vram,cgram,oam);fflush(stdout);
      if(out||dma||vram||cgram||oam)return 1;
    }
    assert(!submodule_index && spotlight_var1==126 && music_control==0x66);
  }
  snes_free(sn);return 0;
}
