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

// Direct original prize room tag $81:C7D2 through RTS, including its
// real constructor call and allocation refusal; not the active prize tick.
static unsigned CallTag(Snes *sn,unsigned address,unsigned *low) {
  Cpu *c=sn->cpu;c->k=0x81;c->db=0;c->pc=address;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(!(c->sp==0x1ff&&c->k==0x81&&snes_read(sn,(c->k<<16)|c->pc)==0x60)) {
    assert(++steps<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*low)*low=c->sp;
  }
  return steps;
}
#define SET(v,val) do {(v)=(val); memcpy(ref_ram+((uint8*)&(v)-g_ram),&(v),sizeof(v));} while(0)
int main(int argc,char **argv) {
  assert(argc==5);size_t rs,as,fs;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  const uint8 *mask=rom+0x8000+(WORD(rom[0xc7e3])&0x7fff);
  static uint8 native_room[0x20000],reference_room[0x20000];
  unsigned rooms=0,cases=0,undefeated=0,owned=0,spawned=0,full=0;unsigned long long instructions=0;
  for(unsigned room=0;room<144;room++) {
    const uint8 *hdr=GetRoomHeaderPtr(room);
    for(unsigned slot=0;slot<2;slot++) {
      unsigned tag=hdr[5+slot];if(tag!=0x25)continue;
      rooms++;
      snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref_ram);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
      dungeon_room_index=dungeon_room_index_prev=dungeon_room_index2=room;player_is_indoors=1;main_module_index=3;
      WORD(g_ram[0x2b2])=(week-1)*2;
      static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
      for(unsigned i=0;i<7;i++){const uint8 *q=rom+0x10000+(operands[i]&0x7fff);unsigned a=q[0]|q[1]<<8|q[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
      memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
      memcpy(ref_ram,g_ram,sizeof ref_ram);
      RunTo(sn,0x82c1b9,0x82c1ef,0,0x34,0x1ff);RunTo(sn,0x8eafa8,0x8eafd6,0,0x34,0x1ff);RunTo(sn,0x81b962,0x81b985,0,0x34,0x1ff);
      Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
      assert(dung_hdr_tag[slot]==tag&&ref_ram[0xae + slot]==tag);
      memcpy(native_room,g_ram,sizeof native_room);memcpy(reference_room,ref_ram,sizeof reference_room);
      for(unsigned palace=0;palace<9;palace++)for(unsigned f=0;f<32;f++)for(unsigned outcome=0;outcome<4;outcome++) {
        if(outcome==1&&!mask[palace])continue;
        memcpy(g_ram,native_room,sizeof native_room);memcpy(ref_ram,reference_room,sizeof reference_room);
        memset(g_ram,0,16);memset(ref_ram,0,16);memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
        g_zenv.sram[0x1c]=sn->cart->ram[0x1c]=f&1;
        SET(cur_palace_index_x2,palace*2);SET(dung_savegame_state_bits,outcome?0x8000:0);
        SET(g_ram[0xf37c],outcome==1?mask[palace]:0);SET(g_ram[0xf2db],(f&1)?0x20:0);
        // Deliberately disagree with the ALTTP prize bytes.
        SET(link_which_pendants,outcome==1?0:0xff);SET(link_has_crystals,outcome==1?0:0xff);SET(savegame_is_darkworld,f&1);
        SET(link_receiveitem_index,0x66);
        for(unsigned a=0;a<5;a++)SET(ancilla_type[a],outcome==3||(outcome==2&&a!=f%5)?7:0);
        SET(ancilla_alloc_rotate,f%5);
        SET(link_is_on_lower_level,f&1);SET(link_is_on_lower_level_mirror,(f>>1)&1);
        SET(link_x_coord,(room&15)*512+32+f*4);SET(link_y_coord,(room>>4)*512+48+f*3);
        SET(BG2HOFS_copy2,(room&15)*512);SET(BG2VOFS_copy2,(room>>4)*512);
        SET(link_sword_type,(f>>1)%4);SET(link_shield_type,(f>>2)%4);SET(link_armor,(f>>3)%3);
        SET(g_ram[0xf36e],48);SET(g_ram[0xf36f],(f&2)?40:48);SET(g_ram[0xf370],(f&4)?64:128);SET(g_ram[0xf371],f&3);
        SET(vram_upload_offset,0);SET(palette_swap_flag,(f>>1)&1);
        SET(g_ram[14],slot);
        for(unsigned i=0;i<0x400;i++)g_ram[0xc300+i]=ref_ram[0xc300+i]=(i*7+f*19)&255;
        unsigned low=0x1ff;instructions+=CallTag(sn,0xc7d2,&low);RoomTag_GetHeartForPrize(slot);cases++;
        if(!Compare(sn,low)){fprintf(stderr,"tag w=%u room=%02x slot=%u palace=%u f=%u outcome=%u\n",week,room,slot,palace,f,outcome);return 1;}
        if(outcome){assert(dungeon_room_index==room&&!dung_hdr_tag[slot]);if(outcome==1){owned++;assert(link_receiveitem_index==0x66);}else if(outcome==2){spawned++;assert(ancilla_type[f%5]==0x29);}else{full++;for(unsigned a=0;a<5;a++)assert(ancilla_type[a]==7);}}
        else{assert(dungeon_room_index==room&&dung_hdr_tag[slot]==tag);undefeated++;}
      }
    }
  }
  printf("week=%u rooms=%u cases=%u owned=%u spawned=%u full=%u undefeated=%u instructions=%llu\n",week,rooms,cases,owned,spawned,full,undefeated,instructions);snes_free(sn);return 0;
}
