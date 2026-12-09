#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

static bool Compare(Snes *sn, const uint8 *ref_ram, unsigned minsp,
                    unsigned week, unsigned sc, unsigned f,
                    const char *stage, unsigned steps) {
  unsigned diff = 0;
  // Only direct-page call scratch and the actual touched CPU stack.
  if (memcmp(g_ram+16,ref_ram+16,minsp-15) || memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    if (i < 16 || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  if(diff || sr || v || cg || oa) fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

static unsigned RunReturn(Snes *sn, unsigned bank, unsigned entry, bool long_return,
                          unsigned flags, unsigned x, unsigned y, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=c->db=bank; c->pc=entry; c->dp=0; c->e=false;
  c->sp=long_return?0x1fc:0x1fd; cpu_setFlags(c,flags);
  c->a=0; c->x=x; c->y=y;
  WORD(sn->ram[c->sp+1])=0x7fff;
  if(long_return) sn->ram[0x1ff]=bank;
  *minsp=c->sp;
  unsigned steps=0;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++steps<200000); cpu_runOpcode(c);
    while(sn->dma->dmaBusy) dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
static void Clear(Snes *sn) {
  snes_reset(sn,true); ppu_reset(g_zenv.ppu);
  memset(g_ram,0,0x20000);
  memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
  ZeldaSetMainModule(9);
}
// Current headless PPU reads $213C as $FF. Independently supply the same
// counter sample to the native RNG; this does not claim raster timing parity.
static uint8 Counter(void *unused) { (void)unused; return 0xff; }
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  unsigned flags=0;
  const uint8 types[]={8,10,12,0x13,0x45,0x58,0x9b,0xbe};
  for(unsigned k=0;k<16;k++)for(unsigned ti=0;ti<sizeof(types);ti++)for(unsigned f=0;f<256;f++) {
    Clear(sn);player_is_indoors=f&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=types[ti];SpritePrep_LoadProperties(k);sprite_state[k]=6;
    sprite_flags5[k]=(f&0xf0); sprite_die_action[k]=0; sprite_N[k]=(f&2)?0xff:(f>>2)&15;
    sprite_defl_bits[k]=(f&4)?1:0; dungeon_room_index2=(f*17)&255;
    sprite_where_in_room[dungeon_room_index2]=0x4200; sprite_G[0]=f;
    g_ram[0x1e16]=(f&8)?1:0; item_drop_luck=(f>>4)&3; luck_kill_counter=f;
    prizes_arr1[1]=f; num_sprites_killed=f; byte_7E0FA1=f*19;
    sram_progress_indicator=2;overworld_area_index=0x18;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0xeb5d,false,0x30,k,0,&minsp);
    Sprite_DoTheDeath(k);
    flags+=sprite_where_in_room[dungeon_room_index2]!=0x4200;
    assert(!sprite_state[k] && num_sprites_killed==(uint8)(f+1) && byte_7E0FA1==(uint8)(f*19));
    if(!Compare(sn,ref_ram,minsp,week,k,f+ti*256,"no_prize_death",steps))return 1;
  }
  assert(flags);
  fprintf(stderr,"NO_PRIZE_DEATH,%u\n",flags);
  return 0;
}
