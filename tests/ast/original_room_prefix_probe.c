#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
int main(int argc,char **argv){
 assert(argc==4); unsigned week=atoi(argv[3]); size_t rs,as;
 uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
 assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
 assert(ZeldaConfigureAstCampaign(rom,rs,week));
 uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
 puts("week,room,fixture,steps,raw_wram,non_scratch_wram");
 for(unsigned room=0;room<144;room++)for(unsigned f=0;f<12;f++){
  snes_reset(sn,true);memset(g_ram,0,0x20000);
  for(unsigned i=0;i<0x20000;i++)g_ram[i]=(uint8)(i*7+(i>>8)*13+room*11+f*29);
  dungeon_room_index=room; dungeon_room_index_prev=(room+144-1)%144;
  static const uint8 sub[]={0,6,17,21,1,1,1,1,18,18,18,18};
  submodule_index=sub[f];link_direction=(f%4)*2;
  memcpy(ref_ram,g_ram,0x20000);
  Cpu *c=sn->cpu;c->k=0x81;c->pc=0x873a;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned steps=0,minsp=c->sp;while(c->k!=0x81||c->pc!=0x880f||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
  ZeldaAstDungeonRoomPrefix(); unsigned raw=0,out=0;
  for(unsigned j=0;j<0x20000;j++)if(g_ram[j]!=ref_ram[j]){raw++;if(!(j<16||(j>=0xb7&&j<=0xb9)||(j>minsp&&j<=0x1ff))){if(out<24)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);out++;}}
  printf("%u,%u,%u,%u,%u,%u\n",week,room,f,steps,raw,out);fflush(stdout);if(out)return 1;
 }
 snes_free(sn);return 0;
}
