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
  const uint8 *p=rom+Offset(0x9f0000|Read16(rom+Offset(0x8688a2)));
  unsigned long long steps=0;unsigned cases=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    Reset(sn,k,0x36,f);player_is_indoors=(f>>2)&1;g_ram[0x4db]=(f>>3)&3;
    sprite_ai_state[k]=f; sprite_ignore_projectile[k]=f;sprite_D[k]=f;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,0x8667,k,&sp);SpriteModule_Initialize(k);Check(sn,sp,"prep36",k,f);cases++;
  }
  printf("%u,prep36,%u,%llu\n",week,cases,steps);cases=steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned ep=0;ep<4;ep++)for(unsigned event=0;event<=7;event++)for(unsigned f=0;f<64;f++) {
    Reset(sn,k,0x11,f);g_ram[0x2b2]=ep*2;g_ram[0xf2e5]=(event<<5)|(f&31);
    main_module_index=(f&32)?(f&16?3:5):12;
    unsigned loc=ep*8+(event?event-1:0),target=p[-80+(int)loc];
    bool inside=p[-48+(int)loc];player_is_indoors=(f&8)?!inside:inside;
    overworld_screen_index=(f&1)?p[-16+(int)ep]:(inside?0xff:target);
    if(!(f&1)&&!inside&&(f&2))overworld_screen_index=0xfe;
    dungeon_room_index=(f&2)?0xff:target;
    unsigned mask=p[-12+(int)ep];g_ram[0xf2d6]=(f&4)?mask:0;
    g_ram[0xf2db]=(f&16)?mask:0;g_ram[0xf2de]=(f&32)?mask:0;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,0x8667,k,&sp);SpriteModule_Initialize(k);Check(sn,sp,"prep11",k,ep*512+event*64+f);cases++;
  }
  printf("%u,prep11,%u,%llu\n",week,cases,steps);cases=steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned ep=0;ep<4;ep++)for(unsigned event=1;event<=7;event++)for(unsigned f=0;f<16;f++) {
    Reset(sn,k,0x11,f);sprite_state[k]=9;g_ram[0x2b2]=ep*2;g_ram[0xf2e5]=(event<<5)|(f&31);
    unsigned loc=ep*8+event-1,target=p[-80+(int)loc];bool inside=p[-48+(int)loc];
    sprite_C[k]=p[-12+(int)ep];g_ram[0xf2db]=(f&4)?sprite_C[k]:0;
    dungeon_room_index=overworld_screen_index=(f&8)?target^1:target;
    // The original active location test uses the table's indoor flag,
    // not current indoor status; use contrasting current states.
    player_is_indoors=!inside;sprite_graphics[k]=7;sprite_subtype2[k]=9;sprite_delay_main[k]=5;
    WORD(g_ram[0x1e6c])=0x1234;WORD(g_ram[0x1e6e])=0x5678;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,0x91b3,k,&sp);SpriteActive_Main(k);Check(sn,sp,"active11",k,ep*128+event*16+f);
    if(f&4) assert(g_ram[0]==ref_ram[0]);
    cases++;
  }
  printf("%u,active11,%u,%llu\n",week,cases,steps);cases=steps=0;
  // Continue each initialized dormant actor through repeated calls and the
  // actual event-flag transition without reseeding actor or coordinate state.
  for(unsigned k=0;k<16;k++)for(unsigned ep=0;ep<4;ep++)for(unsigned event=1;event<=7;event++) {
    Reset(sn,k,0x11,k);g_ram[0x2b2]=ep*2;g_ram[0xf2e5]=event<<5;
    unsigned loc=ep*8+event-1,target=p[-80+(int)loc];bool inside=p[-48+(int)loc];
    player_is_indoors=inside;main_module_index=inside?3:5;
    dungeon_room_index=target;overworld_screen_index=inside?0xff:target;
    // The original home branch takes precedence over event location. No
    // location-table entry selected here equals the same episode's home.
    assert(BYTE(overworld_screen_index)!=p[-16+(int)ep]);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp;
    steps+=RunReturn(sn,0x8667,k,&sp);SpriteModule_Initialize(k);Check(sn,sp,"chain_prep",k,loc);cases++;
    assert(sprite_state[k]==9&&!sprite_ai_state[k]);
    for(unsigned n=0;n<5;n++) {
      if(n==4)g_ram[0xf2db]=ref_ram[0xf2db]=sprite_C[k];
      steps+=RunReturn(sn,0x91b3,k,&sp);SpriteActive_Main(k);Check(sn,sp,"chain_active",k,loc*5+n);cases++;
      assert(sprite_state[k]==9&&sprite_ai_state[k]==(n==4));
    }
  }
  printf("%u,chain11,%u,%llu\n",week,cases,steps);snes_free(sn);return 0;
}
