// Original weather module $9C:C89D; independent native/reference frames.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/misc.h"
#include "src/nmi.h"
#include "src/sprite.h"
#include "snes/dma.h"
static unsigned Run(Snes *sn, unsigned bank, unsigned entry, unsigned end, unsigned *sp) {
  Cpu *c=sn->cpu; c->k=c->db=bank; c->pc=entry; c->dp=0; c->e=false;
  c->sp=0x1ff; cpu_setFlags(c,0x30); c->a=c->x=c->y=0;
  unsigned n=0;
  while(c->k!=bank || c->pc!=end || c->sp!=0x1ff) {
    assert(++n<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*sp)*sp=c->sp;
  }
  return n;
}
static void Check(Snes *sn,unsigned sp,unsigned sc,unsigned mode,unsigned f,unsigned phase,unsigned frame) {
  unsigned diff=0;
  for(unsigned i=0;i<0x20000;i++) {
    // Existing original map probe DP and actually used stack exclusions.
    if(i<16 || (i>=0xbd&&i<=0xcd) || (i>sp&&i<=0x1ff))continue;
    if(g_ram[i]!=sn->ram[i]) {
      if(diff++<20)fprintf(stderr,"screen=%02x mode=%u fixture=%u phase=%u frame=%u WRAM %05x native=%02x ref=%02x\n",sc,mode,f,phase,frame,i,g_ram[i],sn->ram[i]);
    }
  }
  assert(!diff);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  for(unsigned i=0;i<4;i++) {
    BgLayer *a=&g_zenv.ppu->bgLayer[i],*b=&sn->ppu->bgLayer[i];
    assert(a->tilemapWider==b->tilemapWider&&a->tilemapHigher==b->tilemapHigher&&a->tilemapAdr==b->tilemapAdr&&a->tileAdr==b->tileAdr);
  }
}
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); size_t os,as;
  uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  unsigned long long steps=0,frames=0,uploads=0;unsigned fixtures=0;
  for(unsigned sc=0;sc<64;sc++)for(unsigned mode=0;mode<3;mode++)for(unsigned f=0;f<2;f++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    main_module_index=0x16;submodule_index=0;WORD(g_ram[0x4db])=mode;
    WORD(g_ram[0x4dd])=f?0x0a:5;WORD(g_ram[0x4df])=f?2:0;
    WORD(g_ram[0x2b2])=(week-1)*2;g_ram[0xf359]=1;
    overworld_screen_index=sc;link_x_coord=0x70;link_y_coord=0x78;sort_sprites_setting=0;
    for(unsigned i=0;i<256;i++)aux_palette_buffer[i]=main_palette_buffer[i]=(i*113+f*123)&0x7fff;
    for(unsigned i=0;i<0x1000;i++)dung_bg1[i]=f?i&0xff:0;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp=0x1ff,frame=0;
    while(main_module_index==0x16) {
      assert(++frame<=80);unsigned phase=submodule_index;
      frame_counter++;ref_ram[0x1a]++;
      Module_MainRouting();steps+=Run(sn,0x9c,0xc89d,0xc8ae,&sp);frames++;
      Check(sn,sp,sc,mode,f,phase,frame);
      if(phase==4) {
        NMI_UpdateSubscreenOverlay();steps+=Run(sn,0x80,0x8f8a,0x9030,&sp);uploads++;
        Check(sn,sp,sc,mode,f,phase,frame);
      }
    }
    assert(main_module_index==(f?0x0a:5)&&submodule_index==(f?2:0));
    assert(frame==70);fixtures++;
  }
  printf("week=%u fixtures=%u frames=%llu uploads=%llu instructions=%llu\n",week,fixtures,frames,uploads,steps);
  snes_free(sn);free(rom);free(assets);return 0;
}
