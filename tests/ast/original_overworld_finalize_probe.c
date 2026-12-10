#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
#include "src/misc.h"
#include "src/overworld.h"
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
static unsigned RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp, unsigned *low) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*low)*low=c->sp;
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
#include "src/misc.h"
#include "src/overworld.h"
// Direct original outdoor finalizer ($82:84B2..852B). Exercise the original
// flag-dependent branch on all ordinary origins and valid saved equipment.
int main(int argc,char **argv) {
  assert(argc==5);size_t rs,as,fs;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  supplement=ReadWholeFile(argv[4],&fs);assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,transformed=0;unsigned long long instructions=0;
  for(unsigned sc=0;sc<64;sc++)for(unsigned avatar=0;avatar<2;avatar++)for(unsigned flags=0;flags<4;flags++)for(unsigned sword=0;sword<5;sword++)for(unsigned shield=0;shield<4;shield++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref_ram);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    ZeldaSetMainModule(8);overworld_screen_index=sc;player_is_indoors=0;
    g_ram[0xf357]=flags&1;g_ram[0xf3cc]=(flags>>1)&1;
    g_ram[0xf3c7]=(sc&1)?2:1;g_ram[0xf3ce]=(sc&2)?6:5;
    link_sword_type=sword;link_shield_type=shield;link_armor=sc%3;g_zenv.sram[0x1c]=sn->cart->ram[0x1c]=avatar;
    link_player_handler_state=(sc&4)?0x1f:0;flag_update_cgram_in_nmi=3;
    for(unsigned i=0;i<256;i++){aux_palette_buffer[i]=0x1000+i;main_palette_buffer[i]=0x2000+i;}
    memcpy(ref_ram,g_ram,sizeof ref_ram);
    unsigned low=0x1ff;instructions+=RunTo(sn,0x8284b2,0x82852b,0,0x30,0x1ff,&low);
    ZeldaAstOverworldFinalizeProperties();
    if(!Compare(sn,low)){fprintf(stderr,"finalize w=%u sc=%u avatar=%u flags=%u sword=%u shield=%u\n",week,sc,avatar,flags,sword,shield);return 1;}
    bool bunny=flags==2;assert(link_is_bunny==bunny&&link_is_bunny_mirror==bunny&&link_player_handler_state==(bunny?23:0));
    assert(flag_update_cgram_in_nmi==3+bunny&&submodule_index==1);transformed+=bunny;cases++;
  }
  printf("week=%u finalizers=%u transformed=%u instructions=%llu\n",week,cases,transformed,instructions);snes_free(sn);return 0;
}
