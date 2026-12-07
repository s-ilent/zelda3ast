#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *cart, uint8_t bank, uint16_t addr) {
  if (bank >= 0x4a && bank <= 0x4f && addr >= 0x8000) return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  return __real_cart_read(cart,bank,addr);
}
int main(int argc,char **argv){
 assert(argc==5); unsigned week=atoi(argv[3]); size_t rs,as;
 uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
 assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
 assert(ZeldaConfigureAstCampaign(rom,rs,week));
 size_t fs;uint8 *floor=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(floor,fs));
 uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);supplement=floor;cart_load(sn->cart,1,rom,rs,0x4000);
 puts("week,room,fixture,steps,raw_wram,non_scratch_wram");
 for(unsigned room=0;room<144;room++)for(unsigned f=0;f<4;f++){
  snes_reset(sn,true);memset(g_ram,0,0x20000);
  for(unsigned i=0;i<0x20000;i++)g_ram[i]=(uint8)(i*7+(i>>8)*13+room*11+f*29);
  dungeon_room_index=room; dungeon_room_index_prev=(room+144-1)%144;
  static const uint8 sub[]={0,6,17,21,1,1,1,1,18,18,18,18};
  submodule_index=sub[f];link_direction=(f%4)*2; save_dung_info[room] = f==0 ? 0 : f==1 ? 0x3f00 : f==2 ? 0x1500 : 0x2a00; WORD(g_ram[0x2b2]) = f&1 ? 4 : 0;
  // Valid episode data, independently installed before either execution.
  static const unsigned operands[] = {0xd16c,0xd173,0xd17a,0xd181,0xd188,0xd18f,0xd196};
  for (unsigned i=0;i<7;i++) {const uint8 *op=rom+0x10000+(operands[i]&0x7fff); unsigned a=op[0]|op[1]<<8|op[2]<<16; memcpy(g_ram+0xf940+i*128,rom+((a>>16)&31)*0x8000+(a&0x7fff),128);}
  unsigned torch_bytes=rom[0x8000+0x08a3];
  for(unsigned i=0;i<torch_bytes/2;) {i++;while(dung_torch_data[i]!=0xffff){if(f&1)dung_torch_data[i]|=0x8000; i++;}i++;}
  dung_num_lit_torches=f; if(f<2) dung_num_lit_torches_PADDING=0;
  memcpy(ref_ram,g_ram,0x20000);
  Cpu *c=sn->cpu;c->k=0x81;c->pc=0x873a;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned steps=0,minsp=c->sp;while(c->k!=0x81||c->pc!=0x88c5||c->sp!=0x1ff){assert(++steps<100000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
  Dungeon_LoadRoom(); unsigned raw=0,out=0;
  for(unsigned j=0;j<0x20000;j++)if(g_ram[j]!=ref_ram[j]){raw++;if(!(j<16||(j>=0x7c&&j<=0x7f)||(j>=0xb7&&j<=0xb9)||(j>minsp&&j<=0x1ff))){if(out<24)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);out++;}}
  printf("%u,%u,%u,%u,%u,%u\n",week,room,f,steps,raw,out);fflush(stdout);if(out)return 1;
 }
 snes_free(sn);return 0;
}
