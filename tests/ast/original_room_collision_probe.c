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
 puts("week,room,fixture,steps,raw_wram,non_scratch_wram,vram,cgram,oam");
 for(unsigned room=getenv("AST_ROOM_START")?atoi(getenv("AST_ROOM_START")):0;room<144;room++)for(unsigned f=0;f<4;f++){
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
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
  // Load episode's real base attributes on both sides, vary barrier and HDMA state.
  memcpy(attributes_for_tile,rom+0x728ed,0x140);
  memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
  orange_blue_barrier_state=f&1; HDMAEN_copy=f*0x40;
  memcpy(ref_ram,g_ram,0x20000);
  Cpu *c=sn->cpu;
  unsigned steps=0,minsp=0x1ff;
  const unsigned start[]={0x82c1b9,0x8eafa8,0x81b962},end[]={0x82c1ef,0x8eafd6,0x81b985};
  for(unsigned stage=0;stage<3;stage++) {
    c->k=start[stage]>>16;c->pc=start[stage];c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    while(c->k!=(end[stage]>>16)||c->pc!=(uint16)end[stage]||c->sp!=0x1ff){assert(++steps<500000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
  }
  Dungeon_LoadAndDrawRoom(); Dungeon_LoadCustomTileAttr(); Dungeon_LoadAttributeTable(); unsigned raw=0,out=0;
  for(unsigned j=0;j<0x20000;j++)if(g_ram[j]!=ref_ram[j]){raw++;if(!(j<16||(j>=0x7c&&j<=0x7f)||(j>=0xb7&&j<=0xb9)||(j>minsp&&j<=0x1ff))){if(out<24)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);out++;}}
  unsigned vram=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
  unsigned cgram=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
  unsigned oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  printf("%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,room,f,steps,raw,out,vram,cgram,oam);fflush(stdout);if(out||vram||cgram||oam)return 1;
 }
 snes_free(sn);return 0;
}
