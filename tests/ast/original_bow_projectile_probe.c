#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "src/ancilla.h"
#include "snes/dma.h"
static unsigned long long steps;
static unsigned RunArgs(Snes *sn,unsigned bank,unsigned pc,unsigned k,unsigned a,unsigned y,bool rtl){
 Cpu *c=sn->cpu;c->k=c->db=bank;c->pc=pc;c->dp=0;c->e=false;c->sp=rtl?0x1fc:0x1fd;cpu_setFlags(c,0x30);c->a=a;c->y=y;c->x=k;WORD(sn->ram[c->sp+1])=0x7fff;if(rtl)sn->ram[0x1ff]=bank;
 unsigned n=0,minsp=c->sp;while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}steps+=n;return minsp;
}
static unsigned Run(Snes *sn,unsigned bank,unsigned pc,unsigned k,bool rtl){return RunArgs(sn,bank,pc,k,pc==0x8348?ancilla_type[k]:0,0,rtl);}
static bool Equal(Snes *sn,unsigned sp){unsigned diff=0;for(unsigned i=16;i<0x20000;i++)if(!(i>sp&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){if(diff++<30)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));return !diff;}
static void Clear(Snes *sn){snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);}
int main(int argc,char **argv){assert(argc==4);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);unsigned init=0,chains=0,ticks=0,failed=0;
 for(unsigned k=0;k<5;k++)for(unsigned f=0;f<1024;f++){
 Clear(sn);player_is_indoors=f&1;main_module_index=player_is_indoors?3:9;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;link_is_on_lower_level=(f>>1)&1;ancilla_type[k]=9;ancilla_x_lo[k]=(uint8[]){0,8,32,128,240,255,0,255}[(f>>2)&7];ancilla_x_hi[k]=(f&32)?0x13:0x12;ancilla_y_lo[k]=128;ancilla_y_hi[k]=0x12;ancilla_x_vel[k]=(f&64)?64:0;ancilla_y_vel[k]=(f&128)?-64:0;repulsespark_timer=(f&256)?3:0;
 for(unsigned j=0;j<16;j++){sprite_state[j]=9;sprite_type[j]=0x4f;sprite_D[j]=(j+f)&3;sprite_floor[j]=(f>>4)&1;Sprite_SetX(j,0x1234+j);Sprite_SetY(j,0x1245+j);}if(!(f&512))sprite_state[(f>>3)&15]=0;
 memcpy(ref,g_ram,sizeof(ref));unsigned sp=Run(sn,0x9d,0x8040,k,true);Sprite_CreateDeflectedArrow(k);if(!Equal(sn,sp)){fprintf(stderr,"construct week=%u k=%u f=%u\n",week,k,f);return 1;}init++;
 int slot=-1;for(int j=0;j<16;j++)if(sprite_type[j]==0x1b)slot=j;
 if(slot<0){failed++;continue;}if(f%32!=0)continue;
 for(unsigned t=0;sprite_state[slot]&&t<300;t++){
  cur_object_index=ref[0xfa0]=slot;frame_counter=ref[0x1a]=t;
  Sprite_Get16BitCoords(slot);WORD(ref[0xfd8])=cur_sprite_x;WORD(ref[0xfda])=cur_sprite_y;
  Oam_ResetRegionBases();const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof(bases));oam_cur_ptr=WORD(ref[0x90])=0x800;oam_ext_cur_ptr=WORD(ref[0x92])=0xa20;memset(g_ram+0x800,0xf0,0x200);memset(ref+0x800,0xf0,0x200);
  unsigned p=Run(sn,0x86,0x84fc,slot,false);if(p<sp)sp=p;Sprite_ExecuteSingle(slot);if(!Equal(sn,sp)){fprintf(stderr,"chain week=%u k=%u f=%u slot=%d t=%u st=%u\n",week,k,f,slot,t,sprite_state[slot]);return 1;}ticks++;
 }
 assert(!sprite_state[slot]);chains++;
 }
 unsigned collisions=0,hits=0,deflections=0,damages=0;
 for(unsigned type=0;type<5;type++)for(unsigned j=0;j<16;j++)for(unsigned f=0;f<512;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
  unsigned k=4;ancilla_type[k]=9;ancilla_dir[k]=(f&3)|4;ancilla_x_lo[k]=0x80;ancilla_x_hi[k]=0x12;ancilla_y_lo[k]=0x80;ancilla_y_hi[k]=0x12;ancilla_x_vel[k]=(int8[]){0,0,-48,48}[f&3];ancilla_y_vel[k]=(int8[]){-48,48,0,0}[f&3];
  sprite_type[j]=(uint8[]){0x83,0x84,0x53,0xa7,0x1b}[type];SpritePrep_LoadProperties(j);Sprite_LoadAstDamageData();sprite_state[j]=9;Sprite_SetX(j,0x1284+(f&8?64:0));Sprite_SetY(j,0x1284);sprite_D[j]=(f>>4)&3;
  sprite_health[j]=8;sprite_flags[j]=(sprite_flags[j]&~8)|(f&4?8:0);sprite_defl_bits[j]=(sprite_defl_bits[j]&~0x10)|(f&64?0x10:0);sprite_ignore_projectile[j]=(f&128)?1:0;
  link_item_bow=f&256?4:2;frame_counter=f;memcpy(ref,g_ram,sizeof(ref));unsigned sp=Run(sn,0x88,0x8d82,k,false);int hit=Ancilla_CheckSpriteCollision(k);
  if(!Equal(sn,sp)|| (hit>=0)!=sn->cpu->c || (hit>=0&&hit!=sn->cpu->y)){fprintf(stderr,"collision week=%u type=%x j=%u f=%u native=%d ref=%u/%u\n",week,sprite_type[j],j,f,hit,sn->cpu->c,sn->cpu->y);return 1;}
  collisions++;hits+=hit>=0;deflections+=!ancilla_type[k];damages+=sprite_give_damage[j]!=0;
 }
 unsigned active=0;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<1024;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
  sprite_type[k]=0x1b;SpritePrep_LoadProperties(k);Sprite_LoadAstDamageData();sprite_state[k]=9;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1280);cur_sprite_x=0x1280;cur_sprite_y=0x1280;sprite_D[k]=f&3;sprite_A[k]=(f>>2)&3;sprite_delay_main[k]=(uint8[]){0,1,32,33,48,63,64,255}[(f>>4)&7];sprite_E[k]=f&128?1:0;sprite_x_vel[k]=(int8[]){0,0,-32,32}[f&3];sprite_y_vel[k]=(int8[]){-32,32,0,0}[f&3];sprite_obj_prio[k]=0x20;
  link_x_coord=0x1280+(f&256?64:0);link_y_coord=0x1280;g_ram[0xf36f]=40;frame_counter=f;submodule_index=f&512?1:0;sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;memset(dung_bg2_attr_table,f&8?1:0,0x2000);
  cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);memcpy(ref,g_ram,sizeof(ref));unsigned sp=Run(sn,0x86,0x91b3,k,false);SpriteActive_Main(k);
  if(!Equal(sn,sp)){fprintf(stderr,"active week=%u k=%u f=%u\n",week,k,f);return 1;}active++;
 }
 unsigned flights=0,flight_ticks=0,flight_hits=0,flight_deflections=0,flight_retire=0,ricochet_ticks=0,ricochet_retire=0,flight_damage=0;
 // Real bow constructor, then dispatch the projectile until it sticks or is
 // deflected. The target is stationary in this isolated collision fixture.
 for(unsigned type=0;type<3;type++)for(unsigned dir=0;dir<4;dir++)for(unsigned target=0;target<4;target++)for(unsigned block=0;block<2;block++){
  Clear(sn);player_is_indoors=1;main_module_index=3;BG2HOFS_copy=BG2VOFS_copy=BG2HOFS_copy2=BG2VOFS_copy2=0x1200;link_x_coord=0x1280;link_y_coord=0x1280;link_item_bow=2;link_direction_facing=dir*2;
  unsigned j=target; sprite_type[j]=(uint8[]){0x83,0x84,0x53}[type];SpritePrep_LoadProperties(j);Sprite_LoadAstDamageData();sprite_state[j]=9;sprite_health[j]=8;sprite_flags[j]=(sprite_flags[j]&~8)|(block?8:0);sprite_flags3[j]&=~0x40;sprite_defl_bits[j]&=~0x10;
  Sprite_SetX(j,link_x_coord+(int[]){4,4,-32,32}[dir]);Sprite_SetY(j,link_y_coord+(int[]){-32,40,12,12}[dir]);
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;g_ram[0xf36f]=80;
  WORD(g_ram[0x72])=link_y_coord;WORD(g_ram[0x74])=link_x_coord;memcpy(ref,g_ram,sizeof(ref));
  unsigned sp=RunArgs(sn,0x89,0x9328,dir*2,9,2,true);int k=AncillaAdd_Arrow(9,dir*2,2,link_x_coord,link_y_coord);
  if(!Equal(sn,sp)||k<0||!sn->cpu->c||k!=sn->cpu->x){fprintf(stderr,"fire week=%u type=%u dir=%u target=%u block=%u k=%d\n",week,type,dir,target,block,k);return 1;}
  bool impact=false,ricochet=false;
  for(unsigned f=0;ancilla_type[k]&&f<300;f++){
    frame_counter=ref[0x1a]=f;cur_object_index=ref[0xfa0]=k;Oam_ResetRegionBases();const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof(bases));oam_cur_ptr=WORD(ref[0x90])=0x800;oam_ext_cur_ptr=WORD(ref[0x92])=0xa20;memset(g_ram+0x800,0xf0,0x200);memset(ref+0x800,0xf0,0x200);
    unsigned p=Run(sn,0x88,0x8348,k,false);if(p<sp)sp=p;Ancilla_ExecuteOne(ancilla_type[k],k);
    if(!Equal(sn,sp)){fprintf(stderr,"flight week=%u type=%u dir=%u target=%u block=%u f=%u\n",week,type,dir,target,block,f);return 1;}flight_ticks++;
    impact|=ancilla_type[k]==10&&ancilla_S[k]==j;for(unsigned i=0;i<16;i++)ricochet|=sprite_type[i]==0x1b&&sprite_state[i]==6;
  }
  assert(!ancilla_type[k]);if(!(block?ricochet:impact)){fprintf(stderr,"miss type=%u dir=%u j=%u block=%u impact=%u ricochet=%u\n",type,dir,target,block,impact,ricochet);return 1;}flights++;flight_hits+=impact;flight_deflections+=ricochet;flight_retire++;flight_damage+=sprite_give_damage[j]!=0;
  if(ricochet){
   int slot=-1;for(int i=0;i<16;i++)if(sprite_type[i]==0x1b&&sprite_state[i]==6)slot=i;assert(slot>=0);
   for(unsigned f=0;sprite_state[slot]&&f<300;f++){
    cur_object_index=ref[0xfa0]=slot;frame_counter=ref[0x1a]=f;Sprite_Get16BitCoords(slot);WORD(ref[0xfd8])=cur_sprite_x;WORD(ref[0xfda])=cur_sprite_y;
    Oam_ResetRegionBases();const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof(bases));oam_cur_ptr=WORD(ref[0x90])=0x800;oam_ext_cur_ptr=WORD(ref[0x92])=0xa20;memset(g_ram+0x800,0xf0,0x200);memset(ref+0x800,0xf0,0x200);
    unsigned p=Run(sn,0x86,0x84fc,slot,false);if(p<sp)sp=p;Sprite_ExecuteSingle(slot);if(!Equal(sn,sp)){fprintf(stderr,"flight ricochet week=%u type=%u dir=%u target=%u f=%u\n",week,type,dir,target,f);return 1;}ricochet_ticks++;
   }
   assert(!sprite_state[slot]);ricochet_retire++;
  }
 }
 printf("flights=%u flight_ticks=%u flight_hits=%u flight_deflections=%u flight_retire=%u flight_damage=%u ricochet_ticks=%u ricochet_retire=%u\n",flights,flight_ticks,flight_hits,flight_deflections,flight_retire,flight_damage,ricochet_ticks,ricochet_retire);
 printf("active=%u\n",active);
 printf("collisions=%u hits=%u deflections=%u damage=%u\n",collisions,hits,deflections,damages);
 printf("week=%u init=%u failed=%u chains=%u ticks=%u steps=%llu\n",week,init,failed,chains,ticks,steps);snes_free(sn);return 0;}
