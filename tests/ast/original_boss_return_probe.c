#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t value) { if(bank>=0x10&&bank<=0x12&&addr>=0x5000&&addr<0x6000){c->ram[(bank-0x10)*0x1000+addr-0x5000]=value;return;} __real_cart_write(c,bank,addr,value); }
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x4a && bank <= 0x4f && addr >= 0x8000)
    return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  if(bank>=0x10&&bank<=0x12&&addr>=0x5000&&addr<0x6000)return c->ram[(bank-0x10)*0x1000+addr-0x5000];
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
#include "src/misc.h"
#include "src/overworld.h"
static unsigned CallLong(Snes *sn, unsigned address, unsigned *low) {
  Cpu *c=sn->cpu;c->k=address>>16;c->db=0;c->pc=address;c->dp=0;c->e=false;c->sp=0x1fc;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  sn->ram[0x1fd]=0xff;sn->ram[0x1fe]=0x7f;sn->ram[0x1ff]=0x80;
  unsigned steps=0;if(c->sp<*low)*low=c->sp;
  while(c->k!=0x80||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++steps<3000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*low)*low=c->sp;
  }
  return steps;
}
#define SET(v,val) do {(v)=(val); memcpy(ref_ram+((uint8*)&(v)-g_ram),&(v),sizeof(v));} while(0)
int main(int argc,char **argv) {
  assert(argc==5);size_t rs,as,fs;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  const uint8 *op=rom+0x6165,*limit=rom+(op[1]|op[2]<<8)-0x8000,*from=rom+(op[9]|op[10]<<8)-0x8000,*to=rom+(op[15]|op[16]<<8)-0x8000;
  unsigned chains=0,ticks=0,loads=0,in_place=0;unsigned long long instructions=0;
  for(unsigned room=0;room<144;room++) {
    int match=limit[week-1];while(match&&from[match-1]!=room)--match;if(!match)continue;
    // Use the original ordinary exit table ($82:D384) to select the
    // current episode's exterior destinations. Earlier cumulative entries
    // retain their original iris-chain tests even when no longer active.
    bool current=match>(week==1?0:limit[week-2]), has_exit=false;
    for(unsigned i=0;i<31;i++)
      has_exit |= (rom[0x15384+2*i] | rom[0x15385+2*i]<<8)==to[match-1];
    bool final_palace=current && !has_exit;
    if(final_palace) assert(to[match-1]==room);
    for(unsigned f=0;f<(final_palace?16:8);f++) {
      snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref_ram);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
      dungeon_room_index=dungeon_room_index_prev=dungeon_room_index2=room;player_is_indoors=1;main_module_index=3;
      WORD(g_ram[0x2b2])=(week-1)*2;
      static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
      for(unsigned i=0;i<7;i++){const uint8 *q=rom+0x10000+(operands[i]&0x7fff);unsigned a=q[0]|q[1]<<8|q[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
      memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
      memcpy(ref_ram,g_ram,sizeof ref_ram);
      RunTo(sn,0x82c1b9,0x82c1ef,0,0x34,0x1ff);RunTo(sn,0x8eafa8,0x8eafd6,0,0x34,0x1ff);RunTo(sn,0x81b962,0x81b985,0,0x34,0x1ff);
      Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
      memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
      SET(cur_palace_index_x2,f>=8?8:2+(f&1)*4);SET(link_x_coord,(room&15)*512+0x70+((f&2)?32:0));SET(link_y_coord,(room>>4)*512+0x70+((f&4)?32:0));
      SET(BG2HOFS_copy2,(room&15)*512);SET(BG2VOFS_copy2,(room>>4)*512);SET(BG1HOFS_copy2,BG2HOFS_copy2);SET(BG1VOFS_copy2,BG2VOFS_copy2);
      SET(link_direction_facing,2);SET(link_z_coord,0xffff);SET(link_sword_type,1+(f&1));SET(INIDISP_copy,15);SET(TM_copy,0x16);SET(TS_copy,1);SET(flag_is_link_immobilized,1);
      SET(dung_savegame_state_bits,0x8000);SET(link_is_on_lower_level,0);SET(g_ram[0xf36e],48);SET(g_ram[0xf36f],48);SET(g_ram[0xf370],128);
      SET(g_ram[0xf371],f&3);SET(link_player_handler_state,0);SET(g_ram[0xf37b],0x40);SET(link_force_hold_sword_up,1);
      unsigned low=0x1ff;instructions+=CallLong(sn,0x80e150,&low);assert(ZeldaAstPrepareBossExit());
      assert(dungeon_room_index==to[match-1]);
      if(f>=8) {
        // The actual last palace replaces two floor tiles and refills health/
        // magic rather than returning through the ordinary exterior loader.
        assert(main_module_index==3 && !submodule_index && !subsubmodule_index);
        if(!Compare(sn,low)){fprintf(stderr,"in-place w=%u room=%02x f=%u\n",week,room,f);return 1;}
        in_place++;continue;
      }
      assert(main_module_index==0x0f&&saved_module_for_menu==4);
      if(!Compare(sn,low)){fprintf(stderr,"prepare w=%u room=%02x f=%u\n",week,room,f);return 1;}
      assert(!submodule_index&&!subsubmodule_index);unsigned mask=0;
      for(unsigned tick=0;main_module_index==0xf;tick++) {
        assert(tick<300);unsigned stage=submodule_index;
        assert(stage<6);mask|=1u<<stage;instructions+=CallLong(sn,0x829c6f,&low);Module_MainRouting();ticks++;
        if(!Compare(sn,low)){fprintf(stderr,"stage w=%u room=%02x f=%u tick=%u stage=%u native=%u ref=%u\n",week,room,f,tick,stage,submodule_index,ref_ram[0x11]);return 1;}
      }
      assert(mask==63&&main_module_index==4&&!submodule_index&&!subsubmodule_index&&dungeon_room_index==to[match-1]);chains++;
      // Continue every newly introduced ordinary return through the three
      // original outdoor loader stages without reseeding.
      if(current && has_exit) {
        for(unsigned load=0;load<3;load++) {
          assert(main_module_index==4 && submodule_index==load);
          instructions+=CallLong(sn,0x8283a2,&low);Module_MainRouting();loads++;
          if(!Compare(sn,low)){fprintf(stderr,"outdoor load w=%u room=%02x f=%u stage=%u\n",week,room,f,load);return 1;}
        }
        assert(main_module_index==0x0c && !submodule_index && !player_is_indoors);
      }
    }
  }
  printf("week=%u chains=%u ticks=%u loads=%u in_place=%u instructions=%llu\n",week,chains,ticks,loads,in_place,instructions);snes_free(sn);return 0;
}
