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
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    // Same direct-page/stack exclusions as AST83; no movement/OAM exceptions.
    if (i < 16 || (i >= 0xbd && i <= 0xcd) || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

static unsigned WordAt(const uint8 *rom, unsigned address) {
  unsigned offset = ((address >> 16) & 127) * 0x8000 + (address & 0x7fff);
  return rom[offset] | rom[offset+1] << 8;
}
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
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    Clear(sn);overworld_screen_index=(f&1)?0x18:0x12;
    sprite_type[k]=0x1d;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,BG2HOFS_copy2+(int[]){0x20,0x140,-0x50,0x80}[(f>>1)&3]);
    Sprite_SetY(k,BG2VOFS_copy2+(f&8?0x140:0x50));
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    sprite_z[k]=7;WORD(g_ram[4])=0x82a2;
    g_ram[0xf344]=(f>>4)&3;g_ram[0xf34c]=3-(f>>4&3);
    submodule_index=f&64?6:0;flag_unk1=f&128?1:0;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"flute",steps))return 1;
  }
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    Clear(sn);overworld_screen_index=0x16;
    sprite_type[k]=0x0d;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,BG2HOFS_copy2+(int[]){0x20,0x140,-0x50,0x80}[(f>>1)&3]);
    Sprite_SetY(k,BG2VOFS_copy2+(f&8?0x140:0x50));
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    sprite_z[k]=7;WORD(g_ram[4])=0x82a2;
    sprite_graphics[k]=(f>>4)%6;sprite_subtype2[k]=f;sprite_delay_aux1[k]=f&1?f:0;
    submodule_index=f&64?6:0;flag_unk1=f&64?0:1;
    oam_cur_ptr=0x830; oam_ext_cur_ptr=0xa2c;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"buzzblob_draw",steps))return 1;
  }
  for(unsigned k=0;k<16;k++)for(unsigned f=1;f<256;f++) {
    Clear(sn);sprite_type[k]=0xac;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    sprite_ai_state[k]=0;sprite_E[k]=f;
    submodule_index=f&1?9:0;flag_unk1=f&2?1:0;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"apple_idle",steps))return 1;
  }
  snes_free(sn);return 0;
}
