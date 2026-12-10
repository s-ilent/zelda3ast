#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *,uint8_t,uint16_t);
void __real_cart_write(Cart *,uint8_t,uint16_t,uint8_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t bank,uint16_t addr) {
  if(bank>=0x4a && bank<=0x4f && addr>=0x8000)
    return supplement[(bank-0x20)*0x8000u+(addr&0x7fff)];
  return __real_cart_read(c,bank,addr);
}
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t val) { __real_cart_write(c,bank,addr,val); }
static void RoomStage(Snes *sn,unsigned start,unsigned end) {
  Cpu *c=sn->cpu;c->k=start>>16;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
}
static unsigned Call(Snes *sn,unsigned addr,unsigned *low) {
  Cpu *c=sn->cpu;c->k=addr>>16;c->db=0;c->pc=addr;c->dp=0;c->e=false;c->sp=0x1fc;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  sn->ram[0x1fd]=0xff;sn->ram[0x1fe]=0x7f;sn->ram[0x1ff]=0x81;
  unsigned steps=0;if (*low>0x1fc) *low=0x1fc;
  while(c->k!=0x81||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*low)*low=c->sp;
  }
  return steps;
}
static bool Compare(Snes *sn,unsigned low) {
  unsigned n=0;for(unsigned i=16;i<0x20000;i++) {
    if((i>=0xbd&&i<=0xcd)||(i>=0x7c&&i<=0x7f)||(i>=0xb7&&i<=0xb9)||(i>low&&i<0x200))continue;
    if(g_ram[i]!=sn->ram[i]) {if(n++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);}
  }
  unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
  unsigned c=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
  unsigned o=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  unsigned s=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0;
  if(n||v||c||o||s)fprintf(stderr,"DIFF wram=%u vram=%u cgram=%u oam=%u sram=%u\n",n,v,c,o,s);
  return !(n||v||c||o||s);
}
#define SET(v,value) do { (v)=(value);memcpy(ref_ram+((uint8*)&(v)-g_ram),&(v),sizeof(v)); } while(0)
int main(int argc,char **argv) {
  assert(argc==5);unsigned week=atoi(argv[3]);size_t rs,as,fs;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  static uint8 native_room[0x20000],reference_room[0x20000];
  unsigned placements=0,curtains=0,cases=0,uploads=0,curtain_cuts=0;unsigned long long steps=0;
  for(unsigned room=0;room<144;room++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref_ram);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    dungeon_room_index=dungeon_room_index_prev=dungeon_room_index2=room;main_module_index=3;player_is_indoors=1;
    WORD(g_ram[0x2b2])=(week-1)*2;
    static const unsigned operands[]={0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
    for(unsigned i=0;i<7;i++){const uint8 *q=rom+0x10000+(operands[i]&0x7fff);unsigned a=q[0]|q[1]<<8|q[2]<<16;memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
    memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
    memcpy(ref_ram,g_ram,sizeof ref_ram);
    RoomStage(sn,0x82c1b9,0x82c1ef);RoomStage(sn,0x8eafa8,0x8eafd6);RoomStage(sn,0x81b962,0x81b985);
    Dungeon_LoadAndDrawRoom();Dungeon_LoadCustomTileAttr();Dungeon_LoadAttributeTable();
    memcpy(native_room,g_ram,sizeof native_room);memcpy(reference_room,ref_ram,sizeof reference_room);
    unsigned seen=0;
    for(unsigned pos=0;pos<0x1000;pos++) {
      unsigned attr=native_room[0x12000+pos];
      bool curtain=(attr&0xfc)==0x6c;
      unsigned type=0;
      if(curtain)curtains++;
      else {
        if((attr&0xf0)!=0xf0 || (seen&(1u<<(attr&15))))continue;
        seen|=1u<<(attr&15);type=WORD(native_room[0x1980+(attr&15)*2])&0xfe;
        assert(type!=0x32);placements++;
      }
      assert(reference_room[0x12000+pos]==attr);
      for(unsigned facing=0;facing<8;facing+=2)for(unsigned phase=3;phase<=5;phase++)for(unsigned immobile=0;immobile<2;immobile++)for(unsigned pan=0;pan<8;pan++) {
        memcpy(g_ram,native_room,sizeof native_room);memcpy(ref_ram,reference_room,sizeof reference_room);
        memset(g_ram,0,16);memset(ref_ram,0,16);memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
        // Inherited DP is meaningful in the immobile branch; use a valid
        // tile address, with both row and column stripe orientations.
        WORD(g_ram[8])=WORD(ref_ram[8])=immobile?(pan&1?0x3a:0x100):0;
        SET(link_direction_facing,facing);SET(link_x_coord,(room&15)*512+((pos&63)*8));SET(link_y_coord,(room>>4)*512+((pos>>6)*8));
        SET(player_oam_x_offset,0);SET(player_oam_y_offset,0);SET(button_mask_b_y,0x80);SET(button_b_frames,phase);
        SET(flag_is_link_immobilized,immobile);SET(frame_counter,1);SET(invisible_door_dir_and_index_x2,0x80);SET(big_key_door_message_triggered,1);SET(BG2HOFS_copy2,pan*32);
        SET(cur_palace_index_x2,2);g_ram[0xf371]=ref_ram[0xf371]=0;WORD(g_ram[0xf368])=WORD(ref_ram[0xf368])=0;
        SET(nmi_copy_packets_flag,0);unsigned low=0x1ff;steps+=Call(sn,0x81cf46,&low);Dungeon_ProcessTorchesAndDoors();
        if(!Compare(sn,low)){fprintf(stderr,"week=%u room=%02x pos=%04x attr=%02x type=%02x facing=%u phase=%u immob=%u pan=%u\n",week,room,pos,attr,type,facing,phase,immobile,pan);return 1;}
        assert((nmi_copy_packets_flag!=0)==(phase==4));uploads+=nmi_copy_packets_flag!=0;curtain_cuts+=curtain && nmi_copy_packets_flag;cases++;
      }
    }
  }
  printf("week=%u placements=%u curtains=%u cases=%u uploads=%u curtain_cuts=%u steps=%llu\n",week,placements,curtains,cases,uploads,curtain_cuts,steps);snes_free(sn);return 0;
}
