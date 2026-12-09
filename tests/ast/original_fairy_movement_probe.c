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
  unsigned move=0,rng=0,wall=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<1024;f++) {
    Clear(sn);player_is_indoors=(f>>9)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0xe3;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480+(f&7));Sprite_SetY(k,0x670+((f>>3)&7));
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=0x4c0+(f&31);link_y_coord=0x6c0+(f&31);
    sprite_delay_aux1[k]=f&1?f:0;frame_counter=(f>>2);byte_7E0FA1=f*17;
    sprite_x_vel[k]=(uint8)(int8)(f&64?0:f&4?-23:23);sprite_y_vel[k]=(uint8)(int8)(f&32?0:f&8?-15:15);
    sprite_x_subpixel[k]=f*13;sprite_y_subpixel[k]=f*19;
    sprite_A[k]=f*7;sprite_D[k]=f*11;sprite_z[k]=(uint8[]){0,7,8,15,23,24,25,40}[(f>>5)&7];
    sprite_z_subpos[k]=f*17;sprite_z_vel[k]=(uint8[]){0,5,251,16,240,127,128,255}[(f>>3)&7];
    sprcoll_x_base=0x400;sprcoll_y_base=0x600;sprcoll_x_size=sprcoll_y_size=0x200;
    if(player_is_indoors) memset(dung_bg2_attr_table,f&128?1:0,0x2000);
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x9e,0xf9ce,true,0x30,k,0,&minsp);
    uint16 px=Sprite_GetX(k),py=Sprite_GetY(k);uint8 seed=byte_7E0FA1;
    Faerie_HandleMovement(k);
    move+=px!=Sprite_GetX(k)||py!=Sprite_GetY(k);rng+=seed!=byte_7E0FA1;wall+=sprite_wallcoll[k]!=0;
    if(!Compare(sn,ref_ram,minsp,week,k,f,"fairy_movement",steps))return 1;
  }
  assert(move && rng && wall);
  fprintf(stderr,"FAIRY_MOVEMENT,%u,%u,%u\n",move,rng,wall);
  return 0;
}
