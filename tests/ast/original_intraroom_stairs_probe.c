#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"

int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned long long calls=0,steps_total=0;unsigned chains=0,changes=0;
  for(unsigned room=0;room<144;room++) {
    const uint8 *data=GetDungeonRoomLayout(room);unsigned off=1;bool has_stair=false;
    for(unsigned layer=0;layer<2;layer++){while(WORD(data[off])!=0xffff){unsigned type=WORD(data[off+2]);has_stair|=type==12||type==14||type==22||type==40;off+=4;}off+=2;}
    if(!has_stair)continue;
    for(unsigned mode=0;mode<2;mode++)for(unsigned dir=0;dir<2;dir++)for(unsigned kind=0;kind<3;kind++)for(unsigned plane=0;plane<2;plane++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    main_module_index=3;player_is_indoors=1;submodule_index=mode?16:8;dungeon_room_index=dungeon_room_index2=room;
    WORD(g_ram[0x2b2])=(week-1)*2;link_direction=link_direction_last=dir?4:8;link_direction_facing=dir?2:0;
    kind_of_in_room_staircase=kind;link_is_on_lower_level=link_is_on_lower_level_mirror=plane;
    link_x_coord=(room&15)*512+128;link_y_coord=(room>>4)*512+128;
    BG1HOFS_copy2=BG2HOFS_copy2=link_x_coord-128;BG1VOFS_copy2=BG2VOFS_copy2=link_y_coord-128;
    room_bounds_x.a0=room_bounds_x.b0=BG2HOFS_copy2;room_bounds_x.a1=room_bounds_x.b1=BG2HOFS_copy2+256;
    room_bounds_y.a0=room_bounds_y.b0=BG2VOFS_copy2;room_bounds_y.a1=room_bounds_y.b1=BG2VOFS_copy2+256;
    camera_x_coord_scroll_low=camera_y_coord_scroll_low=120;camera_x_coord_scroll_hi=camera_y_coord_scroll_hi=122;
    link_z_coord=0xffff;link_speed_setting=0;draw_water_ripples_or_grass=plane;
    uint16 start_y=link_y_coord;
    memcpy(ref,g_ram,sizeof ref);
    unsigned tick=0;
    do {
      assert(++tick<100);
      Cpu *c=sn->cpu;c->k=c->db=0x82;c->pc=mode?0x9021:0x8fa5;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      unsigned steps=0,low=c->sp;
      while(!(c->sp==0x1ff && c->k==0x82 && snes_read(sn,(c->k<<16)|c->pc)==0x60)) {assert(++steps<100000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
      if(mode)Module07_10_SouthIntraRoomStairs();else Module07_08_NorthIntraRoomStairs();
      unsigned diffs=0;for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]) {
        if(diffs++<20)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);
      }
      if(diffs||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))) {fprintf(stderr,"week=%u room=%02x mode=%u dir=%u kind=%u plane=%u tick=%u pc=%04x\n",week,room,mode,dir,kind,plane,tick,c->pc);return 1;}
      calls++;steps_total+=steps;
    } while(submodule_index);
    assert(link_y_coord!=start_y);assert(!subsubmodule_index&&!staircase_var1);changes+=link_is_on_lower_level!=plane;chains++;
  }
  }
  // Original pit classification loop, stop on the damage or travel branch.
  unsigned pit_cases=0,pit_harm=0,pit_steps=0;
  for(unsigned room=0;room<0x10000;room++) {
    dungeon_room_index=room;WORD(ref[0xa0])=room;
    Cpu *c=sn->cpu;c->k=c->db=0x87;c->pc=0x94eb;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0);c->a=c->x=c->y=0;
    unsigned steps=0;
    while(c->pc!=0x94fa && c->pc!=0x9548) {assert(++steps<100);cpu_runOpcode(c);}
    bool hurts=c->pc==0x9548;
    assert(Dungeon_IsPitThatHurtsPlayer()==hurts);
    pit_cases++;pit_harm+=hurts;pit_steps+=steps;
  }
  printf("week=%u chains=%u calls=%llu plane_changes=%u steps=%llu pit_cases=%u pit_harm=%u pit_steps=%u\n",week,chains,calls,changes,steps_total,pit_cases,pit_harm,pit_steps);snes_free(sn);return 0;
}
