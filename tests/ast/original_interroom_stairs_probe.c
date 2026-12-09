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
static int RunRoom(Snes *sn,const uint8 *rom,uint8 *ref_ram,unsigned week,unsigned room,unsigned slot,unsigned follower,unsigned type) {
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
  unsigned pos=0,dir=0;
  for(unsigned p=0;p<0x2000-0x80;p++) {
    if((dung_bg2_attr_table[p+0x40]&3)!=slot)continue;
    unsigned t=dung_bg2_attr_table[p];if((t==type)&&((dung_bg2_attr_table[p+0x40]&0xf8)==0x30)){pos=p;dir=8;break;}
    t=dung_bg2_attr_table[p+0x80];if((t==type)&&((dung_bg2_attr_table[p+0x40]&0xf8)==0x30)){pos=p;dir=4;break;}
  }
  if(!dir)return 0;
  uint16 x=(room&15)*512+((pos&63)*8),y=(room>>4)*512+((pos>>6)&63)*8-(dir==8?0:8);
  link_x_coord=WORD(ref_ram[0x22])=x;link_y_coord=WORD(ref_ram[0x20])=y;
  link_direction=ref_ram[0x67]=dir;link_direction_facing=ref_ram[0x2f]=dir==8?0:2;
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
  unsigned low=0x1ff;
  unsigned total_steps=Call(sn,0x81c3e6,0x30,&low);
  Dungeon_DetectStaircase();
  assert(submodule_index==(type==0x38?18:19));
  if(!Compare(sn,low)){fprintf(stderr,"detect week=%u room=%02x slot=%u follower=%u\n",week,room,slot,follower);return -1;}
  unsigned dest=dungeon_room_index;
  unsigned stage_mask=0, stages=19;
  for(unsigned tick=1;tick<600;tick++) {
    unsigned stage=subsubmodule_index;assert(stage<stages);stage_mask|=1u<<stage;
    total_steps+=Call(sn,0x8293c3,0x30,&low);Module07_11_StraightInterroomStairs();
    if(!Compare(sn,low)){fprintf(stderr,"spiral week=%u room=%02x slot=%u follower=%u tick=%u stage=%u\n",week,room,slot,follower,tick,stage);return -1;}
    if(!submodule_index){assert(dungeon_room_index==dest&&dungeon_room_index2==dest&&!subsubmodule_index&&stage_mask==((1u<<stages)-1));printf("%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,room,slot,follower,dest,tick,total_steps,stage_mask,type);return 1;}
  }
  return -1;
}
int main(int argc,char **argv) {
  assert(argc==5||argc==6); unsigned week=atoi(argv[3]);size_t rs,as,fs;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  puts("week,room,slot,follower,destination,calls,steps,stage_mask,type");
  unsigned rooms=0;
  for(unsigned room=0;room<144;room++) {
    if(argc==6 && room!=strtoul(argv[5],NULL,16)) continue;
    const uint8 *data=GetDungeonRoomLayout(room);unsigned off=1;bool straight=false;
    for(unsigned layer=0;layer<2;layer++) {
      while(WORD(data[off])!=0xffff) {
        unsigned type=WORD(data[off+2]);straight|=type>=24&&type<=38;off+=4;
      }
      off+=2;
    }
    if(!straight)continue;
    for(unsigned slot=0;slot<4;slot++)for(unsigned type=0x38;type<=0x39;type++)for(unsigned follower=0;follower<=6;follower+=6) {
      int status=RunRoom(sn,rom,ref_ram,week,room,slot,follower,type);
      if(status<0)return 1;
      rooms+=status;
    }
  }
  snes_free(sn);return 0;
}
