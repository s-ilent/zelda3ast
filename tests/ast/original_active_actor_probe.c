#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
void SpriteActive_Main(int k);
static unsigned native_reads, ref_reads, seed;
static uint8 Sample(void *unused) { native_reads++; return seed; }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p,uint8_t adr) { if(adr==0x3c){ref_reads++;return seed;}return __real_ppu_read(p,adr); }

// Active original sprite dispatcher with varied interaction and AI state.
int main(int argc,char **argv) {
  assert(argc==4);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Sample,NULL);
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0, toggles=0, random_reads=0, leaps=0, bones=0, materialized=0, hits=0, switch_hits=0, sword_hits=0, contacts=0;
  const uint8 types[]={0x1e,0xa7};
  for(unsigned t=0;t<2;t++)for(unsigned k=0;k<16;k++)for(unsigned d=0;d<4;d++)for(unsigned f=0;f<(t==0?64:96);f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);
    sprite_type[k]=types[t];sprite_state[k]=9;player_is_indoors=1;main_module_index=3;
    SpritePrep_LoadProperties(k);
    submodule_index=0; sprite_D[k]=d;sprite_head_dir[k]=d;
    sprite_subtype2[k]=(f>>2)&1;
    orange_blue_barrier_state=(f>>2)&1;
    frame_counter=f*11; sprite_obj_prio[k]=0x20;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
    Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);
    link_x_coord=0x1200;link_y_coord=0x1200;link_direction_facing=d*2;
    link_sword_type=2;link_health_current=24;g_ram[0xf36f]=24;
    seed=f*29;native_reads=ref_reads=0;
    if(t==0) {
      sprite_delay_main[k]=(f&1)?8:0;
      sprite_F[k]=(f&2)?11:(f&4)?7:0;
      if(f&8){link_x_coord=0x1280;link_y_coord=0x1240;}
      if(f&16){link_x_coord=0x1280;link_y_coord=0x1254;button_b_frames=5;link_direction_facing=0;}
    } else {
      sprite_ai_state[k]=(f&1);sprite_delay_main[k]=(f&2)?8:0;
      sprite_x_vel[k]=(f&4)?16:0;sprite_y_vel[k]=(f&4)?-16:0;
      sprite_z[k]=(f&8)?16:0;sprite_z_vel[k]=(f&8)?2:0;
      if(f&16){link_x_coord=0x1280;link_y_coord=0x1254;button_b_frames=5;link_direction_facing=0;}
      if(f>=32) {
        sprite_z[k]=0;sprite_z_vel[k]=0;button_b_frames=0;
        link_x_coord=0x1200;link_y_coord=0x1200;
        switch((f>>2)&7){
        case 0:case 1: sprite_A[k]=1;break; // projectile
        case 2:case 3: sprite_E[k]=1;break; // materialization
        case 4:case 5: sprite_delay_aux3[k]=1;break; // bone throw
        case 6: sprite_F[k]=8;sprite_z[k]=16;break;
        case 7: sprite_hit_timer[k]=8;break;
        }
      }
    }
    if((t==0 && f>=32) || (t==1 && f>=64)) {
      // Place the action hitbox near the actor in several directions and
      // attack phases. No pre-seeded hit/recoil state in these fixtures.
      sprite_A[k]=sprite_E[k]=sprite_F[k]=sprite_z[k]=sprite_z_vel[k]=sprite_hit_timer[k]=sprite_delay_aux3[k]=0;
      sprite_ai_state[k]=0;sprite_delay_main[k]=16;
      link_x_coord=0x1280+(int[]){0,-8,8,0}[f&3];
      link_y_coord=0x1240+(int[]){0,0,0,8}[(f>>2)&3];
      link_direction_facing=d*2;button_b_frames=3+((f>>3)&3);
      if(t==1) {
        sprite_floor[k]=0;
        // Synthetic nonzero sword damage class, testing application rather
        // than claiming these are the original A7 damage-table contents.
        memset(enemy_damage_data+0xa7*16,2,16);
        sprite_z[k]=16; sprite_z_vel[k]=2;
        link_y_coord-=16;
      }
    }
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff) {assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    SpriteActive_Main(k);
    unsigned out=0;
    for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]) {
      if(out++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);
    }
    if(out){fprintf(stderr,"week=%u type=%02x slot=%u dir=%u fixture=%u diffs=%u\n",week,types[t],k,d,f,out);return 1;}
    assert(native_reads==ref_reads);random_reads+=native_reads;cases++;
    if(t==0) {
      toggles+=submodule_index==22;
      switch_hits+=(f>=32 && sprite_F[k]!=0);
    }
    else {
      leaps+=(f<32 && !(f&8) && sprite_z[k]!=0);
      materialized+=(f>=32 && f<64 && ((f>>2)&7)>=2 && ((f>>2)&7)<=3 && !sprite_E[k]);
      for(unsigned j=0;j<16;j++)if(j!=k && sprite_type[j]==0xa7 && sprite_A[j] && sprite_state[j]) bones++;
      hits+=sprite_hit_timer[k]!=0;
      sword_hits+=(f>=64 && (sprite_hit_timer[k] || sprite_give_damage[k]));
      contacts+=link_give_damage!=0;
    }
  }
  printf("week=%u active=%u rng=%u toggles=%u leaps=%u bones=%u materialized=%u hits=%u switch_hits=%u sword_hits=%u contacts=%u\n",week,cases,random_reads,toggles,leaps,bones,materialized,hits,switch_hits,sword_hits,contacts);snes_free(sn);return 0;
}
