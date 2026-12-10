#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
static bool original_map;
uint8_t __real_cart_read(Cart *,uint8_t,uint16_t);
void __real_cart_write(Cart *,uint8_t,uint16_t,uint8_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t bank,uint16_t addr) {
  if(original_map && bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) return c->ram[(bank-0x10)*0x1000+addr-0x5000];
  return __real_cart_read(c,bank,addr);
}
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t v) {
  if(original_map && bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) {c->ram[(bank-0x10)*0x1000+addr-0x5000]=v;return;}
  __real_cart_write(c,bank,addr,v);
}
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;original_map=true;
  unsigned cases=0,offer=0,paid=0,refused=0,declined=0,maxed=0;unsigned long long steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned side=0;side<2;side++)for(unsigned ai=0;ai<4;ai++)for(unsigned f=0;f<1024;f++) {
    memset(g_ram,0,sizeof ref);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    sprite_type[k]=0xd3;sprite_state[k]=9;SpritePrep_LoadProperties(k);player_is_indoors=1;main_module_index=3;g_ram[0x2b2]=(week-1)*2;
    sprite_subtype2[k]=side;sprite_ai_state[k]=ai;sprite_graphics[k]=0;sprite_ignore_projectile[k]=1;sprite_oam_flags[k]=7;
    sprite_head_dir[k]=(f>>4)&3; frame_counter=f; sprite_floor[k]=(f>>8)&1;link_is_on_lower_level=0;
    Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);BG2HOFS_copy=BG2HOFS_copy2=0x1200;BG2VOFS_copy=BG2VOFS_copy2=0x1200;
    link_x_coord=0x1280+(int[]){-16,-8,0,8,16,64,-64,120}[f&7];link_y_coord=0x1240+(int[]){-16,-8,0,8,16,64,-64,120}[(f>>3)&7];
    link_x_coord_prev=link_x_coord-1;link_y_coord_prev=link_y_coord;link_direction_facing=(f>>6&3)*2;filtered_joypad_L=(f&0x80)?0x80:0;
    sprite_delay_aux4[k]=(f>>9)&1;submodule_index=(f>>7)&1 && (f&0x10);sprite_defl_bits[k]|=0x80;
    unsigned level=(f>>2)%8;g_ram[0xf372]=g_ram[0xf373]=level; if(level>6)g_ram[0xf372]=g_ram[0xf373]=week==4?7:0;
    sprite_A[k]=level;sprite_B[k]=(f>>5)&3;sprite_C[k]=32;sprite_E[k]=22;choice_in_multiselect_box=(f>>8)&1;
    WORD(g_ram[0xf360])=(f&0x40)?1000:10;g_ram[0xf362]=(f>>9)&1;
    if (ai==0 && f<8) {
      unsigned cap=(unsigned[]){2,4,6,7}[week-1];
      g_ram[0xf372]=g_ram[0xf373]=f>cap?cap:f;
      sprite_floor[k]=link_is_on_lower_level=0;
      link_x_coord=0x1278;link_y_coord=0x1238;link_x_coord_prev=link_x_coord;link_y_coord_prev=link_y_coord;
      link_direction_facing=6;filtered_joypad_L=0x80;sprite_delay_aux4[k]=0;submodule_index=0;
    }
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref,g_ram,sizeof ref);Cpu*c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;WORD(ref[0x1fe])=0x7fff;
    unsigned n=0,low=c->sp;while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<1000000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;while(sn->dma->dmaBusy)dma_doDma(sn->dma);}
    SpriteActive_Main(k);unsigned diff=0;for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){if(diff++<30)fprintf(stderr,"%05x %02x %02x\n",a,g_ram[a],ref[a]);}
    if(diff||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))){fprintf(stderr,"week=%u k=%u side=%u ai=%u f=%u diff=%u\n",week,k,side,ai,f,diff);return 1;}
    cases++;steps+=n;offer+=ai==0&&sprite_ai_state[k]==1;maxed+=ai==0&&sprite_ai_state[k]==3;paid+=ai==2&&WORD(g_ram[0x2b4])!=0;refused+=ai==2&&main_module_index==10;declined+=ai==2&&sprite_ai_state[k]==0&&main_module_index==3&&!choice_in_multiselect_box;
  }
  assert(offer&&paid&&refused&&declined&&maxed);
  printf("week=%u cases=%u offer=%u paid=%u refused=%u declined=%u maxed=%u instructions=%llu\n",week,cases,offer,paid,refused,declined,maxed,steps);return 0;
}
