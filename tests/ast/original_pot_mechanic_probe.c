#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x4a && bank <= 0x4f && addr >= 0x8000)
    return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  return __real_cart_read(c,bank,addr);
}
static unsigned minsp;
static void RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;minsp=sp;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
  }
}
int main(int argc,char **argv) {
  assert(argc==5); unsigned week=atoi(argv[3]); size_t rs,as,fs;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false)); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  static uint8 native_room[0x20000], ref_room[0x20000];
  static const int8 dx[]={7,7,-3,16},dy[]={3,24,14,14};
  unsigned pots=0, rooms=0, cases=0, selectors=0, non_lift=0, lifted=0, denied=0, spawned=0;
  for(unsigned room=0;room<144;room++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
    dungeon_room_index=room;dungeon_room_index_prev=room;player_is_indoors=1;main_module_index=3;
    WORD(g_ram[0x2b2])=(week-1)*2;
    static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
    for(unsigned i=0;i<7;i++) {const uint8 *op=rom+0x10000+(operands[i]&0x7fff);unsigned a=op[0]|op[1]<<8|op[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
    memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    RunTo(sn,0x82c1b9,0x82c1ef,0,0x34,0x1ff);
    RunTo(sn,0x8eafa8,0x8eafd6,0,0x34,0x1ff);
    RunTo(sn,0x81b962,0x81b985,0,0x34,0x1ff);
    Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
    // Each fixture restores separately advanced room data; never seed native from reference.
    memcpy(native_room,g_ram,sizeof(native_room));memcpy(ref_room,ref_ram,sizeof(ref_room));
    bool seen=false;
    for(unsigned k=0;k<16;k++) {
      memcpy(g_ram,native_room,sizeof(native_room));
      assert((dung_replacement_tile_state[k]==0x1111)==(WORD(ref_room[0x500+k*2])==0x1111));
      if(dung_replacement_tile_state[k]!=0x1111)continue;
      assert(dung_object_tilemap_pos[k]==WORD(ref_room[0x540+k*2]));
      unsigned pos=(dung_object_tilemap_pos[k]&0x3fff)>>1;
      assert((dung_bg2_attr_table[pos]==(0x70|k))==(ref_room[0x12000+pos]==(0x70|k)));
      if(dung_bg2_attr_table[pos]!=(0x70|k))continue;
      if(!seen){rooms++;seen=true;}pots++;
      for(unsigned d=0;d<4;d++)for(unsigned ability=0;ability<2;ability++)for(unsigned sword=0;sword<2;sword++) {
        memcpy(g_ram,native_room,sizeof(native_room));memcpy(ref_ram,ref_room,sizeof(ref_room));
        // Controller/action fixture at the selected tile, not a naturally navigated route.
        unsigned x=0x800+((pos&63)*8)-dx[d],y=0xa00+(((pos>>6)&63)*8)-dy[d];
        link_x_coord=WORD(ref_ram[0x22])=x;link_y_coord=WORD(ref_ram[0x20])=y;
        link_direction_facing=ref_ram[0x2f]=d*2;
        link_is_on_lower_level=ref_ram[0xee]=pos>=0x1000;
        tilemap_location_calc_mask=WORD(ref_ram[0xec])=0x1ff;
        g_ram[0xf37b]=ref_ram[0xf37b]=ability?0x40:0;
        link_item_gloves=ref_ram[0xf354]=0;
        link_sword_type=ref_ram[0xf359]=sword?2:0;
        filtered_joypad_L=ref_ram[0xf6]=kJoypadL_A;
        joypad1L_last=ref_ram[0xf2]=kJoypadL_A;
        // Clear sprite slots and input scratch only as independent fixture initialization.
        memset(sprite_state,0,16);memset(ref_ram+0xdd0,0,16);
        // Clear stale room-loader stack in each side before the new routine fixture.
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        static uint8 native_fixture[0x20000], ref_fixture[0x20000];
        memcpy(native_fixture,g_ram,sizeof(native_fixture));memcpy(ref_fixture,ref_ram,sizeof(ref_fixture));
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,0x87d380-(week>=3?5:0),0x878000,0x87,0x30,0x1fd);
        uint8 action=Link_HandleLiftables();
        if(action!=(uint8)sn->cpu->x){fprintf(stderr,"selection mismatch week=%u room=%02x pos=%04x dir=%u native=%u ref=%u\n",week,room,pos,d,action,sn->cpu->x);return 1;}
        selectors++;
        // A chest can take precedence when approached beside a pot. The lift
        // selector is still checked; actually opening chests is a separate mechanic.
        if(action!=1 && ability){non_lift++;continue;}
        memcpy(g_ram,native_fixture,sizeof(native_fixture));memcpy(ref_ram,ref_fixture,sizeof(ref_fixture));
        ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        RunTo(sn,0x879deb-(week>=3?5:0),0x878000,0x87,0x30,0x1fd);
        Link_HandleAPress();
        unsigned out=0;
        for(unsigned j=0;j<sizeof(ref_ram);j++) {
          // Report differences outside direct-page CPU temporaries and stack.
          if(j<16||(j>=0xbd&&j<=0xbe)||(j>=0x7c&&j<=0x7f)||(j>minsp&&j<0x200))continue;
          if(g_ram[j]!=ref_ram[j]) {if(out<16)fprintf(stderr,"WRAM %05x %02x %02x (initial %02x %02x)\n",j,g_ram[j],ref_ram[j],native_room[j],ref_room[j]);out++;}
        }
        if(out || (ability && !(link_state_bits&0x80)) || (!ability && link_state_bits)) {
          fprintf(stderr,"week=%u room=%02x slot=%u pos=%04x dir=%u ability=%u state=%02x diffs=%u\n",week,room,k,pos,d,ability,link_state_bits,out);return 1;
        }
        cases++;
        if (ability) {
          lifted++;
          unsigned carried=0;
          for (unsigned j=0;j<16;j++) {
            if (sprite_state[j]==10 && sprite_type[j]==0xec) carried++;
            if (sprite_state[j]==9) spawned++;
          }
          assert(carried==1);
        } else denied++;
      }
    }
  }
  printf("week=%u rooms=%u pots=%u selectors=%u cases=%u lifted=%u denied=%u other_actions=%u spawned=%u\n",week,rooms,pots,selectors,cases,lifted,denied,non_lift,spawned);snes_free(sn);return 0;
}
