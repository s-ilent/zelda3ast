// Original active dispatcher, independently executed against the shared native path.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite.h"
#include "src/sprite_main.h"
int main(int argc,char **argv) {
  assert(argc==4); size_t os,as; uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as); unsigned week=atoi(argv[3]);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref[0x20000]; Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,os,0x4000);unsigned cases=0,steps=0,active=0,rollbacks=0,heals=0;
  for(unsigned mode=0;mode<2;mode++)for(unsigned k=0;k<16;k++)for(unsigned t=0;t<=6;t++)if(t!=1&&t!=5&&(!mode||t!=6))for(unsigned f=0;f<256;f++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    player_is_indoors=1;main_module_index=7;submodule_index=mode?0:15;
    sprite_type[k]=0xe9;SpritePrep_LoadProperties(k);sprite_state[k]=9;sprite_subtype2[k]=t;sprite_flags4[k]=3;sprite_defl_bits[k]|=0x20;
    sprite_graphics[k]=f&1; sprite_B[k]=f&2?7:0;
    g_ram[0x2b2]=(f&1)?4:0;g_ram[0x1e02]=(f>>1)&1;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    static const int16 coords[]={-65,-64,0,4,64,240,303,304};
    Sprite_SetX(k,0x400+coords[(f>>2)&7]);Sprite_SetY(k,0x600+coords[(f>>5)&7]);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=Sprite_GetX(k)+((f&2)?4:64);link_y_coord=Sprite_GetY(k)+((f&4)?-4:4);
    for(unsigned i=0;i<6;i++)oam_region_base[i]=(uint16[]){0x30,0x50,0x80,0xb0,0xe0,0x110}[i];
    sprite_oam_flags[k]=(f*17)&0xff;sprite_obj_prio[k]=0x30;sprite_z[k]=f&7;
    cur_object_index=k;oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    if (mode) {
      link_x_coord_prev=link_x_coord-1; link_y_coord_prev=link_y_coord;
      link_bottle_info[0]=(f&1)?2:0; sprite_delay_main[k]=(f&2)?5:0;
      frame_counter=f; flag_overworld_area_did_change=(f&4)!=0;
      if (t==0) sprite_ai_state[k]=(f>>3)&1;
    }
    uint16 before_x=link_x_coord, before_y=link_y_coord;
    memcpy(ref,g_ram,sizeof ref);Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;WORD(ref[0x1fe])=0x7fff;
    unsigned n=0,low=c->sp;while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<100000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    SpriteActive_Main(k);
    unsigned diff=0;for(unsigned a=0;a<sizeof ref;a++)if(a>=16&&!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){if(diff++<20)fprintf(stderr,"%05x %02x %02x\n",a,g_ram[a],ref[a]);}
    if(diff||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))){fprintf(stderr,"week=%u slot=%u t=%u f=%u diff=%u\n",week,k,t,f,diff);return 1;}
    cases++;steps+=n; active+=mode; rollbacks+=mode&&(before_x!=link_x_coord||before_y!=link_y_coord); heals+=mode&&g_ram[0xf374]==160;
  }
  printf("week=%u cases=%u active=%u rollbacks=%u heals=%u steps=%u\n",week,cases,active,rollbacks,heals,steps);snes_free(sn);return 0;
}
