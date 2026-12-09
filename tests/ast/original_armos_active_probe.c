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
  unsigned contact=0,move=0,rollback=0,recoil=0,wall=0,wake=0,trigger=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<2048;f++) {
    Clear(sn);player_is_indoors=(f>>9)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0x51;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480+(f&7));Sprite_SetY(k,0x670+((f>>3)&7));
    if (f & 1024) {
      static const int16 offsets[] = {-65,-64,-1,0,127,303,304,305};
      Sprite_SetX(k,BG2HOFS_copy2+offsets[(f>>3)&7]);
      Sprite_SetY(k,BG2VOFS_copy2+offsets[(f>>6)&7]);
    }
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=Sprite_GetX(k)+(int[]){0,12,-12,32,-32,64,-64,128}[(f>>4)&7];link_y_coord=Sprite_GetY(k);
    link_x_coord_prev=link_x_coord-1;link_y_coord_prev=link_y_coord-1;
    button_b_frames=(f&128)?3:0;link_direction_facing=(f>>5)&6;
    link_sword_type=1+(f>>7&3);link_armor=(f>>5)%3;
    Sprite_LoadAstDamageData();
    sprite_ai_state[k]=(f>>8)&1;
    if (sprite_ai_state[k]) { sprite_flags2[k] &= ~0x80; sprite_flags3[k] &= ~0x40; sprite_oam_flags[k]=0xb; }
    sprite_subtype2[k]=f;sprite_delay_aux1[k]=f&1?f:0;
    sprite_D[k]=f&3;sprite_delay_main[k]=(uint8[]){0,1,2,42}[(f>>1)&3];frame_counter=f>>2;byte_7E0FA1=f*17;
    sprite_x_vel[k]=(uint8)(int8)(f&64?0:f&4?-3:3);sprite_y_vel[k]=(uint8)(int8)(f&32?0:f&8?-2:2);
    sprite_x_subpixel[k]=f*13;sprite_y_subpixel[k]=f*19;
    sprite_z[k]=(f>>3)&15;sprite_z_subpos[k]=f*7;sprite_z_vel[k]=f&32?16:240;
    sprite_F[k]=(f&16)?(uint8[]){0,1,4,8,12,20,128,144}[(f>>5)&7]:0;
    sprite_x_recoil[k]=f&32?0x10:0xf0;sprite_y_recoil[k]=f&64?0xf0:0x10;
    sprcoll_x_base=0x400;sprcoll_y_base=0x600;sprcoll_x_size=sprcoll_y_size=0x200;
    // Exercise floor and solid tile collision on both maps (map16 id 0
    // outdoors, genuine tile attributes indoors).
    if(player_is_indoors) memset(dung_bg2_attr_table,f&128?1:0,0x2000);
    if(f&256) { sprcoll_x_base=0x600; sprcoll_y_base=0x800; }
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    uint16 px=Sprite_GetX(k),py=Sprite_GetY(k),lx=link_x_coord,ly=link_y_coord;
    uint8 ai=sprite_ai_state[k], delay=sprite_delay_main[k];
    SpriteActive_Main(k);
    contact+=link_auxiliary_state!=0;move+=px!=Sprite_GetX(k)||py!=Sprite_GetY(k);
    rollback+=lx!=link_x_coord||ly!=link_y_coord;wake+=!ai&&sprite_ai_state[k]!=0;
    trigger+=!ai&&!delay&&sprite_delay_main[k]==48;recoil+=sprite_F[k]!=0;wall+=sprite_wallcoll[k]!=0;
    if(!Compare(sn,ref_ram,minsp,week,k,f,"armos_active",steps))return 1;
  }
  assert(contact && move && rollback && wake && trigger && wall);
  fprintf(stderr,"ARMOS_ACTIVE,%u,%u,%u,%u,%u,%u,%u\n",contact,move,rollback,recoil,wall,wake,trigger);
  return 0;
}
