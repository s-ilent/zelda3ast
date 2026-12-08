#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/hud.h"
#include "src/ancilla.h"
static unsigned native_reads, reference_reads;
static uint8 Counter(void *unused) { return (uint8)(native_reads++ * 73 + 29); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  if(adr==0x3c) return (uint8)(reference_reads++ * 73 + 29);
  return __real_ppu_read(p,adr);
}

// Synthetic inventory/actor fixtures. Independent Y and auxiliary-object calls
// interleave, with identical externally supplied input/counter/OAM setup. No
// complete game frames or live sprite scheduling claimed.
int main(int argc, char **argv) {
  assert(argc == 5);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  assert(Sprite_ConfigureAst(rom,rs,week,false));
  Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned cases=0, frames=0, spawned=0, calls=0, removed=0, embedded=0, explosions=0, hits=0, rng=0, spent=0;
  unsigned item=atoi(argv[4]); assert(item>=1&&item<=3);
  for(unsigned d=0;d<4;d++)for(unsigned ammo=0;ammo<3;ammo++)for(unsigned flags=0;flags<4;flags++)for(unsigned occupied=0;occupied<2;occupied++)for(unsigned variant=0;variant<8;variant++){
    memset(g_ram,0,sizeof(ref_ram)); native_reads=reference_reads=0;
    current_item_y=0;current_item_active=0;
    hud_cur_item=item==1?3:item==2?2:1;
    link_direction_facing=d*2;link_x_coord=link_y_coord=0x1280;
    BG2HOFS_copy=BG2VOFS_copy=BG2HOFS_copy2=BG2VOFS_copy2=0x1200;player_is_indoors=1;
    main_module_index=3;tilemap_location_calc_mask=0x1ff;
    g_ram[0xf340]=ammo?2:1;g_ram[0xf341]=ammo==2?2:1;g_ram[0xf342]=ammo;g_ram[0xf379]=ammo;
    g_ram[0xf343]=0;g_ram[0xf377]=0;
    is_standing_in_doorway=flags&1;
    g_ram[0xf3ce]=flags&2?13:0;
    follower_indicator=flags&2?0:13;
    if(occupied)memset(ancilla_type,0x20,5);
    if(variant==1) memset(dung_bg2_attr_table,1,0x2000);
    if(variant==2) {
      for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++)if(x==10||x==22||y==10||y==22) dung_bg2_attr_table[y*64+x]=1;
    }
    if(variant==3||variant==4){g_ram[0x2b2]=variant==3?2:6;g_ram[0x1e08]=g_ram[0x1e0c]=g_ram[0x1e1e]=1;g_ram[0xf340]=ammo?4:3;}
    if(variant==5) g_ram[0xf35b]=2;
    if(variant>=6){
      Sprite_LoadAstDamageData();
      unsigned k=7; sprite_state[k]=9;sprite_type[k]=variant==6?0x4f:0xa7;SpritePrep_LoadProperties(k);
      Sprite_SetX(k,link_x_coord+(int[]){0,0,-24,24}[d]);Sprite_SetY(k,link_y_coord+(int[]){-24,24,0,0}[d]);
    }
    // Load the canonical Y action from the actual original HUD selection table.
    Hud_UpdateEquippedItem();
    assert(current_item_y==item);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    unsigned initial_ammo = item==1 ? g_ram[0xf342] : g_ram[0xf379];
    bool launched=false, exploded=false, stuck=false, hit=false;
    for(unsigned frame=0;frame<240;frame++){
      joypad1H_last=ref_ram[0xf0]=frame<3?(kJoypadH_Y|(variant==5&&item==2?(uint8[]){9,5,10,6}[d]:0)):0;
      filtered_joypad_H=ref_ram[0xf4]=frame==0?kJoypadH_Y:0;
      Cpu *c=sn->cpu;c->k=c->db=0x87;c->pc=0x9d25-(week>=3?5:0);c->dp=0;c->e=false;c->sp=0x1fd;
      cpu_setFlags(c,0x30);c->a=c->x=c->y=0;ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
      unsigned steps=0,minsp=c->sp; memset(g_ram+0x1c0,0,0x40); memset(ref_ram+0x1c0,0,0x3e);
      while(c->k!=0x87||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
      Link_HandleYItem();
      unsigned out=0;
      if(memcmp(g_ram+16,ref_ram+16,minsp+1-16)||memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(out++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
      if(out){fprintf(stderr,"week=%u item=%u d=%u ammo=%u flags=%u occupied=%u frame=%u variant=%u diff=%u\n",week,item,d,ammo,flags,occupied,frame,variant,out);return 1;}
      frames++;
      for(unsigned k=0;k<5;k++) launched |= ancilla_type[k]==(item==1?7:item==2?5:9);
      frame_counter=ref_ram[0x1a]=frame;
      Oam_ResetRegionBases(); oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
      memset(ref_ram+0x800,0xf0,0x200);
      WORD(ref_ram[0x90])=0x800;WORD(ref_ram[0x92])=0xa20;
      const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref_ram+0xfe0,bases,sizeof(bases));
      // Same external OAM-region setup: the reference gets separately initialized region base values.
      for(int k=9;k>=0;k--){
        uint8 type=ancilla_type[k];
        assert(type==ref_ram[0xc4a+k]);
        if(type!=(item==1?7:item==2?5:9) && type!=10 && type!=6 && type!=0x3c) continue;
        cur_object_index=ref_ram[0xfa0]=k;
        c->k=c->db=0x88;c->pc=0x8348;c->dp=0;c->e=false;c->sp=0x1fd;
        cpu_setFlags(c,0x30);c->a=type;c->x=k;c->y=0;
        memset(g_ram+0x1c0,0,0x40);memset(ref_ram+0x1c0,0,0x3e);ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        steps=0;minsp=c->sp;
        while(c->k!=0x88||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
        Ancilla_ExecuteOne(type,k);
        out=0;
        if(memcmp(g_ram+16,ref_ram+16,minsp+1-16)||memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(out++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
        if(out || native_reads!=reference_reads){fprintf(stderr,"projectile week=%u item=%u d=%u ammo=%u flags=%u occupied=%u frame=%u slot=%u type=%u variant=%u diff=%u reads=%u/%u\n",week,item,d,ammo,flags,occupied,frame,k,type,variant,out,native_reads,reference_reads);return 1;}
        calls++; removed+=ancilla_type[k]==0;
        if(item==1 && type==7 && ancilla_item_to_link[k]) exploded=true;
        if(item==3 && ancilla_type[k]==10) stuck=true;
        if(variant>=6 && (sprite_hit_timer[7] || sprite_give_damage[7] || sprite_unk2[7])) hit=true;
      }

    }
    cases++;
    spawned+=launched; explosions+=exploded; embedded+=stuck; hits+=hit; rng+=native_reads;
    if(item!=2) spent+=initial_ammo-(item==1?g_ram[0xf342]:g_ram[0xf379]);
    assert(!link_item_in_hand && !(button_mask_b_y&0x40));
    for(unsigned k=0;k<10;k++) assert(ancilla_type[k]==0 || (occupied && k<5 && ancilla_type[k]==0x20));
  }
  printf("week=%u item=%u cases=%u frames=%u spawned=%u calls=%u removed=%u embedded=%u explosions=%u hits=%u rng=%u spent=%u\n",week,item,cases,frames,spawned,calls,removed,embedded,explosions,hits,rng,spent);snes_free(sn);return 0;
}
