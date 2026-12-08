#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"

static const uint8 *supplement;
uint8_t __real_cart_read(Cart *,uint8_t,uint16_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t bank,uint16_t addr) {
  if(bank>=0x4a && bank<=0x4f && addr>=0x8000)
    return supplement[(bank-0x20)*0x8000u+(addr&0x7fff)];
  return __real_cart_read(c,bank,addr);
}
static void RunRoomStage(Snes *sn,unsigned start,unsigned end) {
  Cpu *c=sn->cpu;c->k=start>>16;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
}

// Test the original chest operation independently of the item-receipt caller.
// Use the original reward directory to enumerate all records and their ordinal
// within the room. Synthetic tile positions cover both tilemap quadrants.
int main(int argc,char **argv) {
  assert(argc==5); unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  size_t fs;supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned records=0, cases=0, opened=0, denied=0, big=0, instructions=0;
  const uint8 *op=rom+0xdf8b;
  unsigned bytes=op[1]|op[2]<<8, addr=op[6]|op[7]<<8;
  const uint8 *table=rom+31*32768+addr-0x8000;
  unsigned ordinal[144]={0};
  for(unsigned i=0;i<bytes;i+=3) {
    unsigned raw=table[i]|table[i+1]<<8,room=raw&0x7fff,item=table[i+2];
    assert(room<144);unsigned slot=ordinal[room]++;assert(slot<6);records++;
    for(unsigned key=0;key<2;key++)for(unsigned fixture=0;fixture<8;fixture++) {
      memset(g_ram,0,sizeof(ref_ram));
      main_module_index=3;player_is_indoors=1;dungeon_room_index=room;
      cur_palace_index_x2=(fixture+1)*2;
      WORD(g_ram[0xf368])=key ? 0x8000>>(fixture+1) : 0;
      // Opposite upstream big-key field, to catch wrong campaign access.
      link_bigkey=key?0:0xffff;
      dung_chest_locations[slot]=0x284+(fixture&1)*0x80+((fixture>>1)&1)*0x40+((fixture>>2)&1)*0x2000;
      dung_savegame_state_bits=0x10;
      dung_door_opened=0x8000;
      vram_upload_offset=(fixture&1)*24;
      sound_effect_2=fixture&2?0x10:0;
      for(unsigned j=0;j<0x2000;j++){dung_bg2[j]=j*17+fixture;dung_bg2_attr_table[j]=j*29+fixture;}
      for(unsigned j=2;j<0x200;j++)g_ram[0x1000+j]=j*7+fixture;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));
      Cpu *c=sn->cpu;c->k=c->db=0x81;c->pc=0xdefc;c->dp=0;c->e=false;c->sp=0x1fc;
      cpu_setFlags(c,0x30);c->a=slot+0x58;c->x=c->y=0;ref_ram[0x1fd]=0xff;ref_ram[0x1fe]=0x7f;ref_ram[0x1ff]=0x81;
      unsigned steps=0,minsp=c->sp;
      while(c->k!=0x81||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<20000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
      int pos=-1;uint8 got=OpenChestForItem(slot+0x58,&pos);
      bool success=!(raw&0x8000)||key;
      assert((got!=0xff)==success && c->c==success);
      if(success){assert(got==item && got==ref_ram[0xc] && pos==WORD(ref_ram[0x72]));opened++;big+=(raw>>15);}
      else{assert(pos==-1);denied++;}
      unsigned diffs=0;
      for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]) {
        if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
      if(diffs){fprintf(stderr,"week=%u room=%02x slot=%u key=%u fixture=%u big=%u diffs=%u\n",week,room,slot,key,fixture,raw>>15,diffs);return 1;}
      cases++;instructions+=steps;
    }
  }
  // Construct every original room independently and find active chests from
  // actual tile attributes, not synthetic location records. Keep the room
  // data on both sides and re-run the operation with/without a big key.
  static uint8 native_room[0x20000],reference_room[0x20000];
  unsigned actual=0,actual_calls=0,actual_opened=0,actual_denied=0,missing=0,locks=0;
  for(unsigned room=0;room<144;room++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref_ram));
    dungeon_room_index=dungeon_room_index_prev=room;main_module_index=3;player_is_indoors=1;
    WORD(g_ram[0x2b2])=(week-1)*2;
    static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
    for(unsigned i=0;i<7;i++) {const uint8 *q=rom+0x10000+(operands[i]&0x7fff);unsigned a=q[0]|q[1]<<8|q[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
    memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    RunRoomStage(sn,0x82c1b9,0x82c1ef);RunRoomStage(sn,0x8eafa8,0x8eafd6);RunRoomStage(sn,0x81b962,0x81b985);
    Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
    assert(!memcmp(dung_chest_locations,ref_ram+0x6e0,12));
    memcpy(native_room,g_ram,sizeof(native_room));memcpy(reference_room,ref_ram,sizeof(reference_room));
    for(unsigned slot=0;slot<6;slot++) {
      unsigned loc=WORD(native_room[0x6e0+2*slot]);
      if(!loc)continue;
      unsigned pos=(loc&0x7fff)>>1;
      assert(native_room[0x12000+pos]==reference_room[0x12000+pos]);
      if(native_room[0x12000+pos]!=0x58+slot)continue;
      if(loc&0x8000){locks++;continue;} // distinct floor-lock operation
      actual++;
      for(unsigned key=0;key<2;key++) {
        memcpy(g_ram,native_room,sizeof(native_room));memcpy(ref_ram,reference_room,sizeof(reference_room));
        cur_palace_index_x2=WORD(ref_ram[0x40c])=2;
        WORD(g_ram[0xf368])=WORD(ref_ram[0xf368])=key?0x4000:0;
        // Initialize a fresh operation's caller stack and CPU temporaries
        // independently; do not use either side's room-loader scratch.
        memset(g_ram,0,16);memset(ref_ram,0,16);
        memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        memset(g_ram+0x7c,0,4);memset(ref_ram+0x7c,0,4);
        memset(g_ram+0xb7,0,3);memset(ref_ram+0xb7,0,3);
        Cpu *c=sn->cpu;c->k=c->db=0x81;c->pc=0xdefc;c->dp=0;c->e=false;c->sp=0x1fc;
        cpu_setFlags(c,0x30);c->a=slot+0x58;c->x=c->y=0;ref_ram[0x1fd]=0xff;ref_ram[0x1fe]=0x7f;ref_ram[0x1ff]=0x81;
        unsigned steps=0,minsp=c->sp;
        while(c->k!=0x81||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<20000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
        int chest_pos=-1;uint8 got=OpenChestForItem(slot+0x58,&chest_pos);
        assert((got!=0xff)==c->c);
        if(c->c){assert(got==ref_ram[0xc] && chest_pos==WORD(ref_ram[0x72]));actual_opened++;}
        else if(g_ram[0x10]==0x0a)actual_denied++;
        else missing++;
        unsigned diffs=0;
        for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]) {
          if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
        }
        if(diffs){fprintf(stderr,"actual week=%u room=%02x slot=%u key=%u diffs=%u\n",week,room,slot,key,diffs);return 1;}
        actual_calls++;instructions+=steps;
      }
    }
  }
  printf("actual week=%u placements=%u calls=%u opened=%u denied=%u missing=%u floor_locks=%u\n",week,actual,actual_calls,actual_opened,actual_denied,missing,locks);
  printf("week=%u records=%u cases=%u opened=%u denied=%u big=%u instructions=%u\n",week,records,cases,opened,denied,big,instructions);
  snes_free(sn);return 0;
}
