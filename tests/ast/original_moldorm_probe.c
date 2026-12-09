#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "snes/dma.h"
static unsigned samples,ref_samples,seed;
static uint8 Counter(void *p){samples++;return seed;}
uint8_t __real_ppu_read(Ppu *,uint8_t);
uint8_t __wrap_ppu_read(Ppu *p,uint8_t adr){if(adr==0x3c){ref_samples++;return seed;}return __real_ppu_read(p,adr);}
static unsigned steps, min_stack;
static bool chained;
static bool Compare(Snes *sn,unsigned pc,unsigned k,void (*native)(int)){
  if (!chained) { memcpy(sn->ram,g_ram,0x20000); min_stack=0x1ff; }
  Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff;
  unsigned n=0,minsp=c->sp;
  while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
  native(k);steps+=n;
  if(minsp<min_stack)min_stack=minsp;
  minsp=min_stack;
  unsigned diff=0;
  if(memcmp(g_ram+16,sn->ram+16,minsp+1-16)||memcmp(g_ram+0x200,sn->ram+0x200,0x1fe00))
  for(unsigned i=16;i<0x20000;i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  if(diff||samples!=ref_samples){fprintf(stderr,"diff=%u samples=%u/%u\n",diff,samples,ref_samples);return false;}
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));return true;
}
static void Clear(Snes *sn){snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);samples=ref_samples=0;}
int main(int argc,char **argv){
 assert(argc==4);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Counter,NULL);uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
 unsigned cases=0, tail_damage=0, head_deflect=0, contacts=0;
 for(unsigned k=0;k<16;k++)for(unsigned v=0;v<1024;v++){
  unsigned f=(v*4)+(k&3);
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=9;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
  link_x_coord=0x1280+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>3)&7];link_y_coord=0x1240+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>6)&7];
  sprite_D[k]=f&15;sprite_ai_state[k]=(f>>4)&3;sprite_delay_main[k]=(uint8[]){0,1,24,63}[(f>>6)&3];sprite_obj_prio[k]=0x20;sprite_subtype2[k]=f;frame_counter=f;seed=f*13;byte_7E0FA1=f*7;
  sprite_health[k]=f&256?2:6;sprite_head_dir[k]=f&512?1:255;sprite_G[k]=f%3;
  sprite_delay_aux4[k]=sprite_ai_state[k]==3?(uint8[]){0,1,16,64}[(f>>6)&3]:0;
  if(f&128){sprite_F[k]=8;sprite_x_recoil[k]=16;sprite_y_recoil[k]=-16;}if(f&1024){submodule_index=1;}if(f&2048){button_b_frames=5;link_direction_facing=(f&3)*2;link_sword_type=1;}
  sprite_delay_aux2[k]=f&32?0:32;sprite_B[k]=sprite_ai_state[k]==3?f%5:0;
  for(unsigned i=0;i<128;i++){g_ram[0x1fc00+i]=0x80-((i&7)*4);g_ram[0x1fc80+i]=0x12;g_ram[0x1fd00+i]=0x40+(i&15);g_ram[0x1fd80+i]=0x12;}
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;memset(dung_bg2_attr_table,f&64?1:0,0x2000);g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
  if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"moldorm w=%u k=%u f=%u ai=%u\n",week,k,f,sprite_ai_state[k]);return 1;}cases++;
  tail_damage+=sprite_give_damage[k]!=0;head_deflect+=set_when_damaging_enemies==144;contacts+=link_give_damage!=0;
 }
 // Separate the head and tail to prove actual weak-point damage and
 // head deflection, including sword swings in all four directions.
 unsigned weak_cases=0, weak_hits=0;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=9;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1240);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
  link_x_coord=0x12a0+(int[]){0,12,-12,20,-20,32,-32,4}[(f>>2)&7];link_y_coord=0x12a0+(int[]){0,12,-12,20,-20,32,-32,4}[(f>>5)&7];
  sprite_D[k]=f&15;sprite_delay_main[k]=16;sprite_subtype2[k]=f;sprite_health[k]=6;frame_counter=f;seed=f*13;
  button_b_frames=(f&1)?5:0x80;link_direction_facing=(f&3)*2;link_sword_type=1+(f>>7);
  sprite_delay_aux2[k]=(f&0x40)?0:32;
  for(unsigned i=0;i<128;i++){g_ram[0x1fc00+i]=0xa0;g_ram[0x1fc80+i]=0x12;g_ram[0x1fd00+i]=0xa0;g_ram[0x1fd80+i]=0x12;}
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
  if(!Compare(sn,0x91b3,k,SpriteActive_Main)){fprintf(stderr,"weak point w=%u slot=%u variant=%u\n",week,k,f);return 1;}
  if(sprite_give_damage[k]){assert(f&0x40);weak_hits++;}weak_cases++;
 }
 assert(weak_hits);
 unsigned explosions=0;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<320;f++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=9;SpritePrep_LoadProperties(k);sprite_state[k]=4;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
  link_x_coord=0x1280+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>3)&7];link_y_coord=0x1240+(int[]){0,12,-12,64,-64,127,-128,16}[(f>>6)&7];
  sprite_D[k]=f&15;sprite_ai_state[k]=(f>>4)&3;sprite_delay_main[k]=(uint8[]){0,1,24,63}[(f>>6)&3];sprite_obj_prio[k]=0x20;sprite_subtype2[k]=f;frame_counter=f;seed=f*13;byte_7E0FA1=f*7;
  sprite_health[k]=f&256?2:6;sprite_head_dir[k]=f&512?1:255;sprite_G[k]=f%3;
  sprite_delay_aux4[k]=sprite_ai_state[k]==3?(uint8[]){0,1,16,64}[(f>>6)&3]:0;
  if(f&128){sprite_F[k]=8;sprite_x_recoil[k]=16;sprite_y_recoil[k]=-16;}if(f&1024){submodule_index=1;}if(f&2048){button_b_frames=5;link_direction_facing=(f&3)*2;link_sword_type=1;}
  sprite_delay_aux2[k]=f&32?0:32;sprite_B[k]=sprite_ai_state[k]==3?f%5:0;
  for(unsigned i=0;i<128;i++){g_ram[0x1fc00+i]=0x80-((i&7)*4);g_ram[0x1fc80+i]=0x12;g_ram[0x1fd00+i]=0x40+(i&15);g_ram[0x1fd80+i]=0x12;}
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;memset(dung_bg2_attr_table,f&64?1:0,0x2000);g_ram[0xf36f]=40;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
  sprite_delay_main[k]=f; sprite_ai_state[k]=3; sprite_B[k]=4; sprite_delay_aux4[k]=0;
  if(f>=256){sprite_type[k]=f&32?0:0x1c;sprite_A[k]=31;sprite_delay_main[k]=f&31;}
  if(!Compare(sn,0x84fc,k,Sprite_ExecuteSingle)){fprintf(stderr,"explosion w=%u k=%u f=%u ai=%u\n",week,k,f,sprite_ai_state[k]);return 1;}explosions++;
 }
 unsigned chains=0, ticks=0, rewards=0, spawned=0;
 for(unsigned k=0;k<16;k++){
  Clear(sn);player_is_indoors=1;main_module_index=3;sprite_type[k]=9;SpritePrep_LoadProperties(k);sprite_state[k]=9;Sprite_LoadAstDamageData();
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
  link_x_coord=0x1280;link_y_coord=0x1240;link_z_coord=0xffff;g_ram[0xf36f]=80;g_ram[0xf36e]=80;WORD(g_ram[0x2b2])=(week-1)*2;
  dungeon_room_index=dungeon_room_index2=0x15;cur_palace_index_x2=4; sprite_health[k]=1;sprite_give_damage[k]=1;sprite_hit_timer[k]=24; sprite_F[k]=20;
  for(unsigned i=0;i<128;i++){g_ram[0x1fc00+i]=0x80;g_ram[0x1fc80+i]=0x12;g_ram[0x1fd00+i]=0x40;g_ram[0x1fd80+i]=0x12;}
  sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;seed=k*13;memcpy(ref,g_ram,sizeof(ref));min_stack=0x1ff;chained=true;
  unsigned n=0, reward=0, bursts=0;
  while(n<600 && !item_receipt_method){
    frame_counter=ref[0x1a]=++n;Oam_ResetRegionBases();const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof(bases));
    for(int j=15;j>=0;j--){
      if(!sprite_state[j])continue;
      cur_object_index=ref[0xfa0]=j;
      if(sprite_type[j]==0xea)reward=1;
      if(!Compare(sn,0x84fc,j,Sprite_ExecuteSingle)){fprintf(stderr,"chain w=%u slot=%u tick=%u actor=%d type=%02x state=%u\n",week,k,n,j,sprite_type[j],sprite_state[j]);return 1;}ticks++;
      bursts+=sprite_state[j]==4 && sprite_A[j]!=0;
      if(sprite_state[j] && sprite_type[j]==0xea)reward=1;
    }
  }
  if(!reward || !item_receipt_method){fprintf(stderr,"no reward w=%u k=%u n=%u\n",week,k,n);return 1;}
  assert(item_receipt_method==2 && (dung_savegame_state_bits&0x8000));assert(!sprite_state[k] || sprite_type[k]==0xea);assert(bursts);chains++;rewards+=reward;spawned+=bursts;chained=false;
 }
 printf("week=%u cases=%u tail_damage=%u head_deflect=%u contacts=%u weak_cases=%u weak_hits=%u explosions=%u chains=%u ticks=%u rewards=%u burst_ticks=%u steps=%u\n",week,cases,tail_damage,head_deflect,contacts,weak_cases,weak_hits,explosions,chains,ticks,rewards,spawned,steps);snes_free(sn);return 0;}
