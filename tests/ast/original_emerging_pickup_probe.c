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
static void Clear(Snes *sn){snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);samples=ref_samples=0;}
int main(int argc,char **argv){
 assert(argc==4);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Counter,NULL);uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
 unsigned pickups=0, supplies=0;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<128;f++){
 // Independently compare the active pickup body from a shared initial fixture;
 // this is not claiming a chained frame sequence.
 Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=0xe4;SpritePrep_LoadProperties(k);sprite_state[k]=9;sprite_die_action[k]=f&1;sprite_subtype[k]=f>>3; sprite_N[k]=255;sprite_z[k]=f&2?8:0;sprite_z_vel[k]=f&2?16:0; sprite_delay_aux4[k]=f&8?21:0;sprite_delay_aux2[k]=(f&1)?1:16;sprite_stunned[k]=255;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);link_x_coord=0x1280+(f&4?64:0);link_y_coord=0x1240;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;g_ram[0xf371]=f&7;g_ram[0x2b2]=(week-1)*2;dungeon_room_index=dungeon_room_index2=0x51;dung_savegame_state_bits=f&16?(f&1?0x2000:0x4000):0;
 sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
 if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"pickup f=%u k=%u\n",f,k);return 1;}pickups++;
 }
 for(unsigned t=0xd8;t<=0xe2;t++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<64;f++){
 Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=t;SpritePrep_LoadProperties(k);sprite_state[k]=9;sprite_N[k]=255;sprite_z[k]=f&2?8:0;sprite_z_vel[k]=f&2?16:0;sprite_delay_aux4[k]=f&8?21:0;sprite_delay_aux2[k]=(f&1)?1:16;sprite_stunned[k]=255;sprite_head_dir[k]=f&16?7:0;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);link_x_coord=0x1280+(f&4?64:0);link_y_coord=0x1240;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;g_ram[0x2b2]=(week-1)*2;dungeon_room_index=dungeon_room_index2=0x51;
 sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
 if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"supply t=%02x k=%u f=%u\n",t,k,f);return 1;}supplies++;
 }
 printf("week=%u pickups=%u supplies=%u steps=%u\n",week,pickups,supplies,steps);snes_free(sn);return 0;
}
