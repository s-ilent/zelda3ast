#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "src/overworld.h"
#include "snes/dma.h"

static unsigned RunOriginal(Snes *sn, unsigned k, unsigned *minsp) {
  Cpu *c=sn->cpu; c->k=c->db=0x86; c->pc=0x91b3; c->dp=0; c->e=false; c->sp=0x1fd;
  cpu_setFlags(c,0x30); c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff; *minsp=c->sp;
  unsigned steps=0;
  while(c->k!=0x86 || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++steps<200000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
int main(int argc,char **argv) {
  assert(argc==4);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned w=atoi(argv[3]);assert(w>=1&&w<=4&&rs==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,w,false));assert(ZeldaConfigureAstCampaign(rom,rs,w));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,transforms=0,wraps=0,active=0,paused=0;uint64_t steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<4096;f++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref_ram));memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    ZeldaSetMainModule(9);sprite_type[k]=0xc5;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    submodule_index=(f&1)?6:0;flag_unk1=(f>>1)&1;
    BG2HOFS_copy2=0x600; BG2VOFS_copy2=0x400;
    sprcoll_x_base=0x600;sprcoll_y_base=0x400;sprcoll_x_size=sprcoll_y_size=0x200;
    overworld_offset_base_x=0xc0;overworld_offset_base_y=0x400;overworld_offset_mask_x=0x3e;overworld_offset_mask_y=0x1f0;
    Sprite_SetX(k,0x600+(int[]){0x40,0x80,0x1c0,-0x30,0xf6,0xf7,0xf8,0xff}[(f>>2)&7]);Sprite_SetY(k,0x400+((f&32)?0x1c0:0x80));
    cur_object_index=k;Sprite_Get16BitCoords(k);WORD(g_ram[4])=0x009a;
    sprite_E[k]=7;sprite_x_vel[k]=2;sprite_subtype[k]=5;
    link_x_coord=0x680;link_y_coord=0x480;
    Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;
    unsigned tile=((f>>6)*65 + k*17) & 4095;for(unsigned i=0;i<0x1000;i++)dung_bg2[i]=tile;
    unsigned old_x=sprite_x_lo[k]; memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;steps+=RunOriginal(sn,k,&minsp);
    SpriteActive_Main(k);
    unsigned diff=0;
    assert(minsp>=16 && minsp<=0x1ff);
    if(memcmp(g_ram+16,ref_ram+16,minsp-15)||memcmp(g_ram+0x200,ref_ram+0x200,sizeof(ref_ram)-0x200))
      for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]) {
      if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);
    }
    if(diff||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))) {
      fprintf(stderr,"week=%u slot=%u fixture=%u diff=%u type=%02x ref=%02x\n",w,k,f,diff,sprite_type[k],ref_ram[0xe20+k]);return 1;
    }
    cases++;transforms+=sprite_type[k]==0x19; wraps+=sprite_type[k]==0x19 && old_x+9>=256; active+=!submodule_index&&!flag_unk1;paused+=submodule_index||flag_unk1;
  }
  assert(transforms && wraps && active && paused); printf("week=%u cases=%u transformations=%u carry_wrap=%u active=%u paused=%u steps=%llu\n",w,cases,transforms,wraps,active,paused,(unsigned long long)steps);snes_free(sn);return 0;
}
