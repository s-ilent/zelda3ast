#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "snes/dma.h"
#include "src/nmi.h"
static unsigned RunReturn(Snes *sn,unsigned k,unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;
  c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff;*minsp=c->sp;
  unsigned steps=0;
  while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++steps<10000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  assert(c->db==0x86 && (cpu_getFlags(c)&0x30)==0x30);return steps;
}
// Existing original NMI stripe consumer, stopping before the next task.
static unsigned Upload(Snes *sn,unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=c->db=0x80;c->pc=0x8d91;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;*minsp=c->sp;
  unsigned steps=0;
  while(c->k!=0x80||c->pc!=0x8db5||c->sp!=0x1ff) {
    assert(++steps<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  HandleStripes14(g_ram+0x1002);vram_upload_offset=0;nmi_load_bg_from_vram=0;
  return steps;
}
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  unsigned long long steps=0, upload_steps=0; unsigned cases=0, changed=0;
  for(unsigned k=0;k<16;k++)for(unsigned mode=0;mode<2;mode++)for(unsigned tile=0;tile<4096;tile++) {
    unsigned f=tile; snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    sprite_type[k]=0x36;cur_object_index=k;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    main_module_index=5; unsigned ai=2+mode*4;sprite_ai_state[k]=ai;g_ram[0x4db]=2;
    sprite_graphics[k]=f%26;sprite_D[k]=f&3;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,BG2HOFS_copy2+(int[]){0x80,0xff,-0x20,0x140}[(f>>4)&3]);
    Sprite_SetY(k,BG2VOFS_copy2+(int[]){0x70,0xf8,0x140,-0x30}[(f>>6)&3]);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);sprite_z[k]=f&0x100?7:0;
    link_x_coord=0x100;link_y_coord=0x100;link_is_on_lower_level=0;
    sprite_floor[k]=0;sprite_defl_bits[k]|=0x80;sprite_oam_flags[k]=0x20|(f&0xe);sprite_obj_prio[k]=0x10;
    sprite_A[k]=2*(mode?4:2)+1;sprite_B[k]=(f>>3);frame_counter=f;sprite_delay_aux1[k]=1;
    sound_effect_2=(f&64)?0x19:0;
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    dung_bg2[0xa98/2]=tile;dung_bg2[0xa9a/2]=(tile+37)&4095;
    // A valid pre-existing queue of horizontal two-word stripes.
    vram_upload_offset=(f&3)*16;
    for(unsigned j=0;j<vram_upload_offset/8;j++) {
      uint16 *dst=vram_upload_data+j*4;
      dst[0]=swap16(0x200+j*2);dst[1]=0x300;dst[2]=0x1234+j;dst[3]=0x5678+j;
    }
    vram_upload_data[vram_upload_offset/2]=0xffff;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,k,&sp);SpriteActive_Main(k);
    if(memcmp(sn->ram+16,g_ram+16,sp-15) || memcmp(sn->ram+0x200,g_ram+0x200,0x1fe00))
      for(unsigned i=0;i<0x20000;i++) {
        if(i<16 || (i>sp&&i<=0x1ff))continue;
        if(sn->ram[i]!=g_ram[i]) {fprintf(stderr,"door slot=%u ai=%u tile=%u WRAM %05x native=%02x ref=%02x\n",k,ai,tile,i,g_ram[i],sn->ram[i]);abort();}
      }
    assert(WORD(g_ram[4])==WORD(ref_ram[4]));
    assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
    assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
    assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
    assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
    cases++;
    if(nmi_load_bg_from_vram) {
      changed++;unsigned usp;
      upload_steps+=Upload(sn,&usp);
      // Same comparison exclusions, with the union of actual stack writes.
      if(usp<sp)sp=usp;
      for(unsigned i=16;i<0x20000;i++) {
        if(i>sp&&i<=0x1ff)continue;
        if(sn->ram[i]!=g_ram[i]) {fprintf(stderr,"upload slot=%u ai=%u tile=%u WRAM %05x native=%02x ref=%02x\n",k,ai,tile,i,g_ram[i],sn->ram[i]);abort();}
      }
      assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
      assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
      assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
      assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
    }
  }
  printf("%u,route_door36,%u,%llu\n%u,route_door_upload36,%u,%llu\n",week,cases,steps,week,changed,upload_steps);snes_free(sn);return 0;
}
