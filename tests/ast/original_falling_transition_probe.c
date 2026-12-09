#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t value) { __real_cart_write(c,bank,addr,value); }
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x4a && bank <= 0x4f && addr >= 0x8000)
    return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  return __real_cart_read(c,bank,addr);
}
static void RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
}
static unsigned Call(Snes *sn, unsigned address, unsigned flags, unsigned *low) {
  Cpu *c=sn->cpu;c->k=address>>16;c->db=0x00;c->pc=address;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,flags);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(!(c->sp==0x1ff && c->k==(address>>16) && snes_read(sn,(c->k<<16)|c->pc)==0x60)) {
    assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*low)*low=c->sp;
  }
  return steps;
}
static bool Compare(Snes *sn,unsigned low) {
  unsigned n=0;for(unsigned i=16;i<0x20000;i++) {
    if((i>=0xbd&&i<=0xcd)||(i>=0x7c&&i<=0x7f)||(i>=0xb7&&i<=0xb9)||(i>low&&i<0x200))continue;
    if(g_ram[i]!=sn->ram[i]) {if(n++<30)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  }
  unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
  unsigned c=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
  unsigned o=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  unsigned s=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0;
  if(n||v||c||o||s)fprintf(stderr,"DIFF wram=%u vram=%u cgram=%u oam=%u sram=%u\n",n,v,c,o,s);
  return !(n||v||c||o||s);
}
static int RunRoom(Snes *sn,const uint8 *rom,uint8 *ref_ram,unsigned week,unsigned room,unsigned follower,unsigned palace,unsigned health,bool *present) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
  dungeon_room_index=dungeon_room_index_prev=dungeon_room_index2=room;player_is_indoors=1;main_module_index=3;
  WORD(g_ram[0x2b2])=(week-1)*2;
  static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
  for(unsigned i=0;i<7;i++){const uint8 *op=rom+0x10000+(operands[i]&0x7fff);unsigned a=op[0]|op[1]<<8|op[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
  memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
  memcpy(ref_ram,g_ram,0x20000);
  RunTo(sn,0x82c1b9,0x82c1ef,0,0x34,0x1ff);
  RunTo(sn,0x8eafa8,0x8eafd6,0,0x34,0x1ff);
  RunTo(sn,0x81b962,0x81b985,0,0x34,0x1ff);
  Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
  bool harmful=Dungeon_IsPitThatHurtsPlayer();
  unsigned pos=0;
  for(unsigned p=0;p<0x2000-0x81;p++) {
    unsigned at=dung_bg2_attr_table[p];
    if(at==0x20 || (at>=0xb0&&at<=0xbd)){pos=p;break;}
  }
  *present=pos!=0;
  if(!pos)return 0;
  assert(ref_ram[0x12000+pos]==dung_bg2_attr_table[pos]);
  uint16 x=(room&15)*512+((pos&63)*8),y=(room>>4)*512+(((pos>>6)&63)*8);
  link_x_coord=WORD(ref_ram[0x22])=x;link_y_coord=WORD(ref_ram[0x20])=y;
  link_is_on_lower_level=ref_ram[0xee]=pos>=0x1000;
  BG1HOFS_copy2=BG2HOFS_copy2=(room&15)*512;BG1VOFS_copy2=BG2VOFS_copy2=(room>>4)*512;
  room_bounds_x.a0=room_bounds_x.b0=BG2HOFS_copy2;room_bounds_x.a1=room_bounds_x.b1=BG2HOFS_copy2+256;
  room_bounds_y.a0=room_bounds_y.b0=BG2VOFS_copy2;room_bounds_y.a1=room_bounds_y.b1=BG2VOFS_copy2+256;
  // These camera bounds are fixture inputs, initialized identically (not reference output).
  // Copy only the listed camera fields; the room and PPU states remain independently constructed.
  memcpy(ref_ram+((uint8*)&room_bounds_x-g_ram),&room_bounds_x,sizeof(room_bounds_x));
  memcpy(ref_ram+((uint8*)&room_bounds_y-g_ram),&room_bounds_y,sizeof(room_bounds_y));
  // use direct fixture setter offsets from the actual native variable addresses
#define SETREF(v) memcpy(ref_ram+((uint8*)&(v)-g_ram),&(v),sizeof(v))
  SETREF(BG1HOFS_copy2);SETREF(BG2HOFS_copy2);SETREF(BG1VOFS_copy2);SETREF(BG2VOFS_copy2);
  // Original sprite themes can retain a pack from the previous room. Seed a
  // valid previous theme, then apply the source room's nonzero selectors.
  const uint8 *themes=rom+14*0x8000+0xbd7;
  for(unsigned j=0;j<4;j++) {
    uint8 pack=themes[sprite_graphics_index*4+j];
    if(!pack) pack=themes[0x40*4+j];
    assert(pack);g_ram[0xc2fc+j]=ref_ram[0xc2fc+j]=pack;
  }
  // Start the comparison at a fresh direct-call boundary after source construction.
  memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
  g_ram[0xf3ce]=ref_ram[0xf3ce]=follower;
  if(follower==13){
    g_ram[0xf3d5]=ref_ram[0xf3d5]=1;
    super_bomb_indicator_unk1=2;SETREF(super_bomb_indicator_unk1);
    super_bomb_indicator_unk2=3;SETREF(super_bomb_indicator_unk2);
  }
  cur_palace_index_x2=palace;SETREF(cur_palace_index_x2);
  g_ram[0xf36f]=ref_ram[0xf36f]=health;
  // Opposite stale ALTTP health proves that the relocated field is used.
  link_health_current=health?0:8;SETREF(link_health_current);
  if(harmful) {
    // Seed cached safe position/camera and post-damage state independently.
    // The original player handler is not included in this test.
    BG2HOFS_copy2_cached=BG2HOFS_copy2;SETREF(BG2HOFS_copy2_cached);
    BG2VOFS_copy2_cached=BG2VOFS_copy2;SETREF(BG2VOFS_copy2_cached);
    BG2HOFS_copy2+=11;SETREF(BG2HOFS_copy2);
    BG2VOFS_copy2+=(BG2VOFS_copy2<7?7:-7);SETREF(BG2VOFS_copy2);
    BG1HOFS_copy2=BG2HOFS_copy2;SETREF(BG1HOFS_copy2);
    BG1VOFS_copy2=BG2VOFS_copy2;SETREF(BG1VOFS_copy2);
    link_x_coord_cached=x-8;SETREF(link_x_coord_cached);
    link_y_coord_cached=y-8;SETREF(link_y_coord_cached);
    room_scroll_vars_y_vofs1_cached=room_bounds_y.a0;SETREF(room_scroll_vars_y_vofs1_cached);
    room_scroll_vars_y_vofs2_cached=room_bounds_y.a1;SETREF(room_scroll_vars_y_vofs2_cached);
    room_scroll_vars_x_vofs1_cached=room_bounds_x.a0;SETREF(room_scroll_vars_x_vofs1_cached);
    room_scroll_vars_x_vofs2_cached=room_bounds_x.a1;SETREF(room_scroll_vars_x_vofs2_cached);
    camera_x_coord_scroll_low_cached=x;SETREF(camera_x_coord_scroll_low_cached);
    camera_y_coord_scroll_low_cached=y;SETREF(camera_y_coord_scroll_low_cached);
    link_is_on_lower_level_cached=pos>=0x1000;SETREF(link_is_on_lower_level_cached);
    link_is_on_lower_level_mirror_cached=pos>=0x1000;SETREF(link_is_on_lower_level_mirror_cached);
    link_direction_facing_cached=2;SETREF(link_direction_facing_cached);
    dung_cur_floor_cached=2;SETREF(dung_cur_floor_cached);
    submodule_index=20;SETREF(submodule_index);
    link_player_handler_state=kPlayerState_FallingIntoHole;SETREF(link_player_handler_state);
    link_visibility_status=12;SETREF(link_visibility_status);
    player_near_pit_state=3;SETREF(player_near_pit_state);
    link_disable_sprite_damage=1;SETREF(link_disable_sprite_damage);
    unsigned low=0x1ff,total_steps=0,stage_mask=0;
    for(unsigned tick=1;tick<=20;tick++) {
      unsigned stage=subsubmodule_index;assert(stage<2);stage_mask|=1u<<stage;
      total_steps+=Call(sn,0x829589,0x30,&low);Module07_14_RecoverFromFall();
      if(!Compare(sn,low)){fprintf(stderr,"recover week=%u room=%02x pos=%04x follower=%u palace=%u health=%u tick=%u stage=%u\n",week,room,pos,follower,palace,health,tick,stage);return -1;}
      if(submodule_index!=20){assert(stage_mask==3&&link_x_coord==x-8&&link_y_coord==y-8);assert(main_module_index==(health?3:0xe));printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,room,pos,follower,palace,health,room,tick,total_steps,stage_mask);return 1;}
    }
    fprintf(stderr,"recover timeout week=%u room=%02x stage=%u\n",week,room,subsubmodule_index);return -1;
  }
  if(!health)return 0;
  // Both fixtures start at the post-trigger world transition boundary. The
  // actual player fall handler is separately owned by Track B.
  uint16 dest=dung_hdr_travel_destinations[0];assert(dest<144);
  dungeon_room_index=dest;SETREF(dungeon_room_index);
  submodule_index=7;SETREF(submodule_index);
  link_player_handler_state=kPlayerState_FallingIntoHole;SETREF(link_player_handler_state);
  link_this_controls_sprite_oam=6;SETREF(link_this_controls_sprite_oam);
  player_near_pit_state=3;SETREF(player_near_pit_state);
  link_visibility_status=12;SETREF(link_visibility_status);
  link_speed_modifier=16;SETREF(link_speed_modifier);
  link_disable_sprite_damage=1;SETREF(link_disable_sprite_damage);
  tiledetect_which_y_pos[0]=y;SETREF(tiledetect_which_y_pos[0]);
  link_y_coord=y-(uint8)(y-BG2VOFS_copy2)-16;SETREF(link_y_coord);
  link_is_on_lower_level=dung_hdr_hole_teleporter_plane>=2;SETREF(link_is_on_lower_level);
  link_is_on_lower_level_mirror=dung_hdr_hole_teleporter_plane>=1;SETREF(link_is_on_lower_level_mirror);
  unsigned low=0x1ff,total_steps=0,stage_mask=0;
  for(unsigned tick=1;tick<600;tick++) {
    unsigned stage=subsubmodule_index;assert(stage<18);stage_mask|=1u<<stage;
    frame_counter=tick;SETREF(frame_counter);
    total_steps+=Call(sn,0x828eb2,0x30,&low);Module07_07_FallingTransition();
    if(!Compare(sn,low)){fprintf(stderr,"fall week=%u room=%02x pos=%04x follower=%u tick=%u stage=%u\n",week,room,pos,follower,tick,stage);return -1;}
    if(!submodule_index){assert(dungeon_room_index==dest&&dungeon_room_index2==dest&&!subsubmodule_index&&stage_mask==0x3ffff);printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,room,pos,follower,palace,health,dest,tick,total_steps,stage_mask);return 1;}
  }
  fprintf(stderr,"timeout week=%u room=%02x pos=%04x stage=%u\n",week,room,pos,subsubmodule_index);return -1;
}

int main(int argc,char **argv) {
  assert(argc==5||argc==6); unsigned week=atoi(argv[3]);size_t rs,as,fs;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  puts("week,room,pos,follower,palace,health,destination,calls,steps,stage_mask");
  unsigned rooms=0;
  for(unsigned room=0;room<144;room++) {
    if(argc==6&&room!=strtoul(argv[5],NULL,16))continue;
    bool present=true;
    for(unsigned follower=0;present&&follower<=13;follower+=(follower==0?6:7))for(unsigned palace=0;present&&palace<=12;palace+=6)for(unsigned health=0;present&&health<=16;health+=16) {
      int status=RunRoom(sn,rom,ref_ram,week,room,follower,palace,health,&present);
      if(status<0)return 1;
      rooms+=status;
    }
  }
  assert(rooms);snes_free(sn);return 0;
}
