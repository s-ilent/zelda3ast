#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "snes/dma.h"
static unsigned samples,ref_samples,seed;
static uint8 Counter(void *p){samples++;return seed;}
uint8_t __real_ppu_read(Ppu *,uint8_t);
uint8_t __wrap_ppu_read(Ppu *p,uint8_t adr){if(adr==0x3c){ref_samples++;return seed;}return __real_ppu_read(p,adr);}
static unsigned steps;
static bool Compare(Snes *sn,unsigned pc,unsigned k,void (*native)(int)){
  memcpy(sn->ram,g_ram,0x20000);
  Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff;
  unsigned n=0,minsp=c->sp;
  while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
  native(k);steps+=n;
  unsigned diff=0;
  for(unsigned i=16;i<0x20000;i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  if(diff||samples!=ref_samples){fprintf(stderr,"diff=%u samples=%u/%u\n",diff,samples,ref_samples);return false;}
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));return true;
}
static void Prep(int k){assert(Sprite_TryInitializeAst(k));}
static void Clear(Snes *sn){snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);samples=ref_samples=0;}
int main(int argc,char **argv){
 assert(argc==4);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Counter,NULL);uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
 unsigned prep=0,active=0,aggro=0,opened=0,contact=0;
 for(unsigned t=0;t<2;t++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<64;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_state[k]=8;sprite_type[k]=t?0x53:9;
  for(unsigned j=0;j<16;j++)if(j!=k){sprite_state[j]=(f&1)?9:0;sprite_type[j]=(j+f)%0xf3;}
  Sprite_SetX(k,0x1200+(f&1?0xfd:f*4));Sprite_SetY(k,0x1300+(f&2?0xfd:f*3));dung_savegame_state_bits=f&4?0x8000:0;byte_7E0FF8=f>>3;
  if(!Compare(sn,0x8667,k,Prep)){fprintf(stderr,"prep w=%u type=%02x k=%u f=%u\n",week,t?0x53:9,k,f);return 1;}prep++;
 }
 for(unsigned t=0;t<2;t++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<512;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=0x83+t;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);link_x_coord=0x1280+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>3)&7];link_y_coord=0x1240+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>6)&7];
  sprite_D[k]=f&3;sprite_ai_state[k]=(f>>2)&3;sprite_delay_main[k]=(uint8[]){0,1,24,63}[(f>>4)&3];sprite_graphics[k]=(f>>2)%12;sprite_obj_prio[k]=0x20;sprite_subtype2[k]=f;frame_counter=f;seed=f*13;byte_7E0FA1=f*7;
  if(f&128){sprite_F[k]=8;sprite_x_recoil[k]=16;sprite_y_recoil[k]=-16;}if(f&256){submodule_index=1;}if(f&64){button_b_frames=5;link_direction_facing=(f&3)*2;link_sword_type=1;}
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;memset(dung_bg2_attr_table,f&32?1:0,0x2000);g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
  unsigned ai=sprite_ai_state[k];if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"active w=%u type=%02x k=%u f=%u ai=%u\n",week,0x83+t,k,f,ai);return 1;}active++;aggro+=ai==0&&sprite_ai_state[k]==1;opened+=ai==1&&sprite_ai_state[k]==2;contact+=link_give_damage!=0;
 }
 unsigned armos=0;
 for(unsigned k=0;k<6;k++)for(unsigned f=0;f<2048;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=0x53;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);link_x_coord=0x1280+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>3)&7];link_y_coord=0x1240+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>6)&7];
  sprite_A[k]=f&1;sprite_ai_state[k]=(f>>1)&1;sprite_delay_main[k]=(uint8[]){0,1,16,64}[(f>>4)&3];sprite_graphics[k]=(f>>2)%6;sprite_obj_prio[k]=0x20;frame_counter=f;seed=f*13;byte_7E0FA1=f*7;byte_7E0FF8=f&512?1:6;sprite_G[k]=(f>>7)&3;
  if(f&128){sprite_F[k]=8;sprite_x_recoil[k]=16;sprite_y_recoil[k]=-16;}if(f&256){submodule_index=1;}if(f&64){button_b_frames=5;link_direction_facing=(f&3)*2;link_sword_type=1;}
  if(f&1024){sprite_state[k]=6;sprite_delay_main[k]=(uint8[]){0,1,16,32}[(f>>4)&3];}
  if(sprite_A[k]){sprite_flags2[k]=(sprite_flags2[k]&0x7f)-2;sprite_defl_bits[k]&=~4;sprite_flags3[k]&=~0x40;}
  for(unsigned j=0;j<6;j++){if(j!=k && !(f&512)){sprite_type[j]=0x53;sprite_state[j]=9;SpritePrep_LoadProperties(j);Sprite_SetX(j,0x1280);Sprite_SetY(j,0x1240);}overlord_x_hi[j]=0x90;overlord_y_hi[j]=0x12;overlord_gen2[j]=0x60;overlord_floor[j]=0x12;}
  sprite_x_vel[k]=f&32?8:0;sprite_y_vel[k]=f&16?8:0;sprite_z[k]=f&8?16:0;sprite_z_vel[k]=f&4?8:0;
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
  if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"armos w=%u k=%u f=%u\n",week,k,f);return 1;}armos++;
 }
  unsigned c5=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<512;f++){
   Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=0xc5;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
   BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);link_x_coord=0x1280;link_y_coord=0x1240;
   sprite_subtype2[k]=f;sprite_floor[k]=(f>>1)&1;link_is_on_lower_level=(f>>2)&1;sprite_delay_main[k]=(uint8[]){0,1,24,63}[(f>>4)&3];
   sprite_graphics[k]=(f>>2)%12;sprite_obj_prio[k]=0x20;frame_counter=f;seed=f*13;byte_7E0FA1=f*7;
   if(f&128){sprite_F[k]=8;sprite_x_recoil[k]=16;sprite_y_recoil[k]=-16;}
   sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
   if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"c5 w=%u k=%u f=%u\n",week,k,f);return 1;}c5++;
  }
 printf("week=%u prep=%u active=%u armos=%u c5=%u aggro=%u opened=%u contact=%u steps=%u\n",week,prep,active,armos,c5,aggro,opened,contact,steps);snes_free(sn);return 0;
}
