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
#include "src/ancilla.h"

static unsigned RunReturn(Snes *sn, unsigned bank, unsigned entry, bool long_return,
                          unsigned flags, unsigned x, unsigned y, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=c->db=bank; c->pc=entry; c->dp=0; c->e=false;
  c->sp=long_return?0x1fc:0x1fd; cpu_setFlags(c,flags);
  c->a=entry==0x8348?0x41:0; c->x=x; c->y=y;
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
  unsigned active=0,alloc=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<512;f++) {
    Clear(sn);player_is_indoors=(f>>7)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0x37;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480);Sprite_SetY(k,0x670);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=Sprite_GetX(k)+(int[]){0,12,-12,32,-32,64,-64,128}[f&7];link_y_coord=Sprite_GetY(k);
    link_is_on_lower_level=(f>>3)&1;
    sprite_pause[k]=(f>>4)&1;submodule_index=(f>>5)&1;
    if(f&64) ancilla_type[(f>>2)%6]=0x41;
    if(f&256) for(unsigned j=0;j<5;j++) if(!ancilla_type[j]) ancilla_type[j]=0x20;
    overworld_screen_index=(f&8)?0x15:0x0f;cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    active+=!sprite_pause[k]&&!submodule_index;
    for(unsigned j=0;j<5;j++) if(ancilla_type[j]==0x41 && !(f&64)) alloc++;
    if(!Compare(sn,ref_ram,minsp,week,k,f,"waterfall",steps))return 1;
  }
  fprintf(stderr,"WATERFALL,%u,%u\n",active,alloc);
  unsigned drawn=0,removed=0;
  // Test the actual original $88:E6D4 auxiliary handler for all slots
  // and trigger variants (indoor, ordinary waterfall, original $15).
  const uint8 *b=rom+8*0x8000;
  for(unsigned mode=0;mode<2;mode++)for(unsigned k=0;k<6;k++)for(unsigned variant=0;variant<3;variant++)for(unsigned f=0;f<256;f++) {
    Clear(sn); player_is_indoors=variant==0;ZeldaSetMainModule(player_is_indoors?7:9);
    overworld_screen_index=variant==2?0x15:0x0f;
    unsigned tr=variant==2?4:variant;
    unsigned y=(b[0x7145+tr*2]|b[0x7146+tr*2]<<8),x=(b[0x714f+tr*2]|b[0x7150+tr*2]<<8);
    link_y_coord=y-12+(int[]){0,-1,1,-5,5,-6,6,32}[(f>>2)&7];
    link_x_coord=x-8+(int[]){0,-15,15,-16,16,1,-1,64}[(f>>5)&7];
    BG2HOFS_copy=link_x_coord-0x60;BG2VOFS_copy=link_y_coord-0x50;
    BG2HOFS_copy2=BG2HOFS_copy;BG2VOFS_copy2=BG2VOFS_copy;
    ancilla_type[k]=0x41;ancilla_numspr[k]=8;ancilla_item_to_link[k]=f&3;ancilla_timer[k]=f&4?1:0;
    ancilla_floor[k]=(f>>4)&1;link_animation_steps=f&7;
    frame_counter=f&8?7:8;submodule_index=f&16?1:0;link_z_coord=f&32?0xff:f&64?12:0;
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x88,mode?0x8348:0xe6d4,false,0x30,k,0,&minsp);
    if(mode) Ancilla_ExecuteOne(0x41,k); else Ancilla41_WaterfallSplash(k);
    removed+=ancilla_type[k]==0;drawn+=ancilla_type[k]!=0;
    if(!Compare(sn,ref_ram,minsp,week,k,variant*256+f,mode?"waterfall_dispatch":"waterfall_splash",steps))return 1;
  }
  fprintf(stderr,"WATERFALL_SPLASH,%u,%u\n",drawn,removed);
  unsigned inside=0;
  for(unsigned tr=0;tr<5;tr++)for(unsigned yi=0;yi<8;yi++)for(unsigned xi=0;xi<8;xi++) {
    Clear(sn);
    unsigned y=b[0x7145+2*tr]|b[0x7146+2*tr]<<8,x=b[0x714f+2*tr]|b[0x7150+2*tr]<<8;
    unsigned h=b[0x7159+2*tr]|b[0x715a+2*tr]<<8,w=b[0x7163+2*tr]|b[0x7164+2*tr]<<8;
    link_y_coord=y-12+(int[]){0,-1,1,-(int)h,(int)h,1-(int)h,(int)h-1,100}[yi];
    link_x_coord=x-8+(int[]){0,-1,1,-(int)w,(int)w,1-(int)w,(int)w-1,100}[xi];
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x88,0xf16d,false,0x30,0,tr,&minsp);
    bool actual=Ancilla_CheckForEntranceTrigger(tr);assert(actual==sn->cpu->c);inside+=actual;
    if(!Compare(sn,ref_ram,minsp,week,tr,yi*8+xi,"waterfall_trigger",steps))return 1;
  }
  fprintf(stderr,"WATERFALL_TRIGGER,%u\n",inside);
  return 0;
}
