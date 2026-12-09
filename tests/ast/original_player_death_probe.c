#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/messaging.h"
#include "src/player.h"
#include "src/dungeon.h"
#include "snes/dma.h"

// Only the documented original cartridge save window is mapped here.
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    return c->ram[(bank - 0x10)*0x1000 + addr - 0x5000];
  return __real_cart_read(c,bank,addr);
}
void __wrap_cart_write(Cart *c, uint8_t bank, uint16_t addr, uint8_t v) {
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    c->ram[(bank - 0x10)*0x1000 + addr - 0x5000] = v;
  else __real_cart_write(c,bank,addr,v);
}
static unsigned long long instructions;
static unsigned Run(Snes *sn,unsigned bank,unsigned pc,bool rtl) {
  Cpu *c=sn->cpu; c->k=bank;c->db=rtl?0:bank;c->pc=pc;c->dp=0;c->e=false;c->sp=rtl?0x1fc:0x1fd;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  WORD(sn->ram[c->sp+1])=0x7fff;if(rtl)sn->ram[0x1ff]=bank;
  unsigned steps=0,minsp=c->sp;
  while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<200000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
  instructions+=steps;return minsp;
}
static bool Equal(Snes *sn,unsigned sp) {
  unsigned diffs=0;
  for(unsigned i=16;i<0x20000;i++)if(!(i>sp&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){
    if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);
  }
  if(memcmp(g_zenv.sram,sn->cart->ram,0x4000)){fprintf(stderr,"SRAM divergence\n");return false;}
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  return !diffs;
}
static void Init(Snes *sn,unsigned week,unsigned capacity,unsigned palace,unsigned f){
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
  memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
  main_module_index=0xe;submodule_index=1;saved_module_for_menu=f&1?3:5;
  player_is_indoors=f&1;cur_palace_index_x2=palace;dungeon_room_index=dungeon_room_index2=0x44;
  g_ram[0xf36e]=capacity;g_ram[0xf371]=f&7;g_ram[0xf3cc]=1;
  WORD(g_ram[0x2b2])=(week-1)*2;
  link_x_coord=0x1280;link_y_coord=0x1240;link_z_coord=0xffff;
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
  link_direction_facing=(f&3)*2;link_is_on_lower_level=(f>>2)&1;
  link_shield_type=(f>>3)&1;link_sword_type=1;link_item_moon_pearl=1;
  TM_copy=0x16;CGADSUB_copy=0x20;TS_copy=0;INIDISP_copy=15;
  for(unsigned i=0;i<256;i++) main_palette_buffer[i]=aux_palette_buffer[i]=((i+f)&31)|((i*3&31)<<5)|((i*5&31)<<10);
  for(unsigned k=0;k<4;k++)link_bottle_info[k]=2;
  for(unsigned k=0;k<16;k++) {sprite_state[k]=(f&4)?9:0;sprite_type[k]=0x4f;}
  for(unsigned k=0;k<10;k++) ancilla_type[k]=(f&8)?7:0;
  dung_savegame_state_bits=f&4?0x2000:0;dung_door_opened=f&8?0x8000:0;
  link_quadrant_x=f&1;link_quadrant_y=f&2;
  memset(g_ram+0x800,0xf0,0x200);
  memcpy(sn->ram,g_ram,0x20000);
}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&rs==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom,rs,week));assert(Sprite_ConfigureAst(rom,rs,week,false));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned chains=0,ticks=0,saves=0;
  for(unsigned f=0;f<16;f++)for(unsigned cap=3;cap<=20;cap+=17){
    Init(sn,week,cap*8,(f&1)?4:0xff,f);unsigned sp=0x1ff,n=0,phases=0;
    while(main_module_index==0xe){
      assert(++n<400);unsigned old=submodule_index;
      unsigned p=Run(sn,0x89,0xd03b,true);if(p<sp)sp=p;Module12_GameOver();
      if(!Equal(sn,sp)){fprintf(stderr,"chain w=%u f=%u cap=%u tick=%u phase=%u\n",week,f,cap,n,old);return 1;}
      phases|=1u<<old;ticks++;
    }
    assert(phases==0xfe && main_module_index==1 && submodule_index==0 && g_ram[0xf36f] && WORD(g_ram[0xf3e5+(week-1)*2])==1);
    assert((WORD(g_zenv.sram[2])^WORD(g_zenv.sram[4]))==0xffff);
    chains++;saves++;
  }
  unsigned reloads=0;
  // Independently vary all capacity entries, palace identities, followers,
  // both environments, and saved room quadrant bits at the reload boundary.
  for(unsigned cap=0;cap<=20;cap++)for(unsigned v=0;v<16;v++){
    unsigned p=(cap+v)%15,f=v;
    unsigned palace=p==14?0xff:p*2;
    Init(sn,week,cap*8,palace,f);
    submodule_index=7;g_ram[0xf3ce]=(uint8[]){0,1,6,10,13,9,4,2}[f>>1];
    link_item_moon_pearl=f&4; link_is_bunny=f&2?1:0; link_is_bunny_mirror=f&2?1:0;
    link_speed_setting=8;link_player_handler_state=0;link_direction=1;link_direction_last=1;
    WORD(g_ram[0xf3e5+(week-1)*2])=f*4096+cap;
    memcpy(sn->ram,g_ram,0x20000);
    unsigned sp=Run(sn,0x89,0xd03b,true);Module12_GameOver();
    if(!Equal(sn,sp)){fprintf(stderr,"reload w=%u cap=%u palace=%u f=%u\n",week,cap,palace,f);return 1;}
    assert(main_module_index==1 && submodule_index==0 && WORD(g_ram[0xf3e5+(week-1)*2])==(uint16)(f*4096+cap+1));
    reloads++;
  }
  printf("week=%u chains=%u ticks=%u saves=%u reloads=%u instructions=%llu\n",week,chains,ticks,saves,reloads,instructions);snes_free(sn);return 0;
}
