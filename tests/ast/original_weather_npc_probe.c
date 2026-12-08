#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "snes/dma.h"

static unsigned Read16(const uint8 *p) { return p[0] | p[1]<<8; }
static unsigned Offset(unsigned a) { return ((a>>16)&127)*32768+(a&32767); }
static unsigned RunReturn(Snes *sn,unsigned entry,unsigned k,unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=entry;c->dp=0;c->e=false;
  c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff;*minsp=c->sp;
  unsigned steps=0;
  while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++steps<10000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  assert(c->db==0x86 && (cpu_getFlags(c)&0x30)==0x30);
  return steps;
}
static void Reset(Snes *sn,unsigned k,unsigned type,unsigned f) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);
  memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
  sprite_type[k]=type;sprite_state[k]=8;cur_object_index=k;
  Sprite_SetX(k,(f&1)?0xfff8:0x0008);Sprite_SetY(k,(f&2)?0x0004:0x1004);
  overworld_area_index=0x22;dungeon_room_index2=0x71;
}
static void Check(Snes *sn,unsigned sp,const char *stage,unsigned k,unsigned f) {
  if(memcmp(sn->ram+16,g_ram+16,sp-15) || memcmp(sn->ram+0x200,g_ram+0x200,0x1fe00))
  for(unsigned i=0;i<0x20000;i++) {
    // Existing direct-page call scratch and actual touched CPU stack only.
    if(i<16 || (i>sp&&i<=0x1ff))continue;
    if(sn->ram[i]!=g_ram[i]) {
      fprintf(stderr,"%s slot=%u fixture=%u WRAM %05x native=%02x ref=%02x\n",stage,k,f,i,g_ram[i],sn->ram[i]);abort();
    }
  }
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  unsigned long long steps=0;unsigned cases=0;
  // Outdoor state 0/1, indoor state 4/5, and hidden states 0/4.
  for(unsigned k=0;k<16;k++)for(unsigned mode=0;mode<6;mode++)for(unsigned f=0;f<1024;f++) {
    Reset(sn,k,0x36,f);SpritePrep_LoadProperties(k);sprite_state[k]=9;
    player_is_indoors=mode>=3;main_module_index=player_is_indoors?3:5;
    sprite_ai_state[k]=(uint8[]){0,1,4,0,4,5}[mode];
    g_ram[0x4db]=(f>>7)&1?2:0;
    if(mode>=4)g_ram[0x4db]=(f>>7)&1?1:2;
    if(mode==3)g_ram[0x4db]=0;
    sprite_graphics[k]=(f>>1)&7;sprite_D[k]=(f&1)?0:1;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,BG2HOFS_copy2+(int[]){0x80,0xff,-0x20,0x140}[(f>>4)&3]);
    Sprite_SetY(k,BG2VOFS_copy2+(int[]){0x70,0xf8,0x140,-0x30}[(f>>6)&3]);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);sprite_z[k]=f&0x100?7:0;
    if(f&512){
      link_x_coord=Sprite_GetX(k)+(f&0x20?7:-7);link_y_coord=Sprite_GetY(k)+(f&0x40?12:-12);link_is_on_lower_level=(f>>8)&1;
      for(unsigned i=0;i<6;i++)oam_region_base[i]=(uint16[]){0x30,0x50,0x80,0xb0,0xe0,0x110}[i];
    } else {link_x_coord=0x100;link_y_coord=0x100;link_is_on_lower_level=0;}
    sprite_floor[k]=0;sprite_defl_bits[k]|=0x80;
    sprite_oam_flags[k]=0x20|(f&0xe);sprite_obj_prio[k]=0x10;
    submodule_index=(f&0x100)?6:0;flag_unk1=(f&0x100)?0:1;
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,0x91b3,k,&sp);SpriteActive_Main(k);Check(sn,sp,"weather36",k,mode*1024+f);
    if(WORD(g_ram[4])!=WORD(ref_ram[4])) {fprintf(stderr,"scratch mode=%u f=%u native=%04x ref=%04x\n",mode,f,WORD(g_ram[4]),WORD(ref_ram[4]));abort();}
    cases++;
  }
  printf("%u,weather36,%u,%llu\n",week,cases,steps);cases=steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned inside=0;inside<2;inside++)for(unsigned f=0;f<256;f++) {
    Reset(sn,k,0x36,f);SpritePrep_LoadProperties(k);sprite_state[k]=9;
    player_is_indoors=inside;main_module_index=inside?3:5;
    sprite_ai_state[k]=inside?0:4;g_ram[0x4db]=inside?(f&1):((f&1)*2);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    WORD(g_ram[4])=0x82a2;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,0x91b3,k,&sp);SpriteActive_Main(k);Check(sn,sp,"hidden36",k,inside*256+f);
    assert(WORD(g_ram[4])==WORD(ref_ram[4]));cases++;
  }
  printf("%u,hidden36,%u,%llu\n",week,cases,steps);snes_free(sn);return 0;
}
