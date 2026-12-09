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
static bool exact_dp;
static bool Compare(Snes *sn,unsigned pc,unsigned k,void (*native)(int)){
  memcpy(sn->ram,g_ram,0x20000);
  Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff;
  unsigned n=0,minsp=c->sp;
  while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
  native(k);steps+=n;
  unsigned diff=0;
  for(unsigned i=exact_dp?0:16;i<0x20000;i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  if(diff||samples!=ref_samples){fprintf(stderr,"diff=%u samples=%u/%u\n",diff,samples,ref_samples);return false;}
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));return true;
}
static uint16 tile_x, tile_y;
static void Lookup(int k){uint16 x=tile_x; Sprite_GetTileAttribute(k,&x,tile_y); assert(x==tile_x);}
static void Clear(Snes *sn){snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);samples=ref_samples=0;}
int main(int argc,char **argv){
 assert(argc==4);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Counter,NULL);uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
 unsigned cases=0,wallturn=0,timeoutturn=0,starts=0,other=0;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<2048;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=0xa7;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);link_x_coord=0x1380;link_y_coord=0x1340;
  sprite_D[k]=f&3;sprite_head_dir[k]=(f>>2)&3;sprite_ai_state[k]=(f>>4)&1;sprite_delay_main[k]=(uint8[]){0,1,16,32}[(f>>5)&3];sprite_obj_prio[k]=0x20;sprite_subtype2[k]=(f>>7)&1;sprite_C[k]=(f>>8)&3;frame_counter=f;seed=f*13;byte_7E0FA1=f*7;
  sprite_x_vel[k]=(int8[]){16,-16,0,0}[f&3];sprite_y_vel[k]=(int8[]){0,0,16,-16}[f&3];
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;memset(dung_bg2_attr_table,f&1024?1:0,0x2000);g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
  unsigned old=sprite_ai_state[k],delay=sprite_delay_main[k];
  if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"stalfos w=%u k=%u f=%u old=%u delay=%u wall=%u\n",week,k,f,old,delay,sprite_wallcoll[k]);return 1;}cases++;
  if(old==1&&sprite_ai_state[k]==0){if(sprite_wallcoll[k])wallturn++;else{assert(!delay);timeoutturn++;}}
  else if(!old&&sprite_ai_state[k]==1)starts++;else other++;
 }
 unsigned lookup=0;
 exact_dp=true;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_floor[k]=(f>>6)&3;
  tile_x=(f*61)&511;tile_y=(f*39)&511;
  WORD(g_ram[0])=tile_y;WORD(g_ram[2])=tile_x;WORD(g_ram[4])=f*7;WORD(g_ram[6])=f*13;
  for(unsigned i=0;i<0x2000;i++)dung_bg2_attr_table[i]=(uint8)(i^(i>>6)^f);
  if(!Compare(sn,0xd9f6,k,Lookup)){fprintf(stderr,"tile lookup w=%u k=%u f=%u floor=%u\n",week,k,f,sprite_floor[k]);return 1;}
  lookup++;
 }
 exact_dp=false;
 printf("tile_lookup=%u\n",lookup);
 assert(wallturn && timeoutturn && starts);
 printf("week=%u cases=%u wallturn=%u timeoutturn=%u starts=%u other=%u steps=%u\n",week,cases,wallturn,timeoutturn,starts,other,steps);snes_free(sn);return 0;
}
