#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
static size_t off(unsigned a) {return ((a>>16)&31)*0x8000u+(a&0x7fff);}
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); cart_load(sn->cart,1,rom,rs,0x4000);
  // Room 103 has exactly one four-byte special record in every original ROM.
  // Only that record and the two list terminators are edited in memory. The
  // original executable code, layout byte, door sentinel and directory stay intact.
  uint8 *bank=rom+off(0x9f8000), *r=bank+0x21+103*3,*d=bank+0x1d1+103*3;
  unsigned pos=(r[0]|r[1]<<8)&0x7fff, door=(d[0]|d[1]<<8)&0x7fff;
  assert(door-pos==11 && WORD(bank[pos+9])==0xfff0);
  static const uint16 masks[]={0,0x100,0x200,0x300,0x1000,0x1100,0x2000,0x3f00};
  static const uint8 tags[][2]={{0,0},{0x41,0},{0,0x42},{0x29,0x2a},{0x27,0},{0,0x3c},{0x3e,0},{0,0x29}};
  puts("week,object_type,layer,fixture,steps,raw_wram,non_scratch_wram");
  for(unsigned type=0;type<=48;type+=2)for(unsigned layer=1;layer<=2;layer++)for(unsigned f=0;f<8;f++) {
    uint8 *p=bank+pos+1;
    if(layer==1){WORD(*p)=0xffff; p+=2;}
    WORD(*p)=0x1020; WORD(p[2])=type; p+=4;
    WORD(*p)=0xffff; p+=2;
    if(layer==2){WORD(*p)=0xffff;p+=2;}
    assert(p==bank+pos+9);
    assert(ZeldaConfigureAstDungeonRooms(rom,rs));
    memcpy(sn->cart->rom+off(0x9f8000)+pos+1,bank+pos+1,8);
    snes_reset(sn,true);memset(g_ram,0,0x20000);
    for(unsigned i=0x2000;i<0x6000;i++)g_ram[i]=(uint8)(i*7+(i>>8)*13+f*29);
    dungeon_room_index=103; WORD(g_ram[0x110])=103*3; dung_savegame_state_bits=masks[f];
    dung_hdr_tag[0]=tags[f][0];dung_hdr_tag[1]=tags[f][1]; WORD(g_ram[0x2b2])=f&1?4:0;
    memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=0x81;c->pc=0x8813;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;while(c->k!=0x81||c->pc!=0x8856||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    ZeldaAstDungeonRoomObjects();unsigned raw=0,out=0;
    for(unsigned j=0;j<0x20000;j++)if(g_ram[j]!=ref_ram[j]){raw++;if(!(j<16||(j>minsp&&j<=0x1ff))){if(out<24)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);out++;}}
    printf("%u,%u,%u,%u,%u,%u,%u\n",week,type,layer,f,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
