#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

// The reference runs original Japanese code and data only. No supplemental
// ROM is mapped for this probe. Each native stage consumes its own output.
static unsigned RunReference(Snes *sn, unsigned bank, unsigned entry,
                             unsigned end, unsigned flags, unsigned a,
                             unsigned x, unsigned *minsp) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = entry; c->dp = 0; c->e = false;
  c->sp = 0x1ff; cpu_setFlags(c, flags); c->a = a; c->x = x; c->y = 0;
  unsigned steps = 0;
  while (!(c->k == bank && c->sp == 0x1ff && c->pc == end)) {
    assert(++steps < 2000000); cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
    if (c->sp < *minsp) *minsp = c->sp;
  }
  assert(snes_read(sn, (bank << 16) | end) == (bank == 0x9c ? 0x6b : 0x60));
  return steps;
}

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

int main(int argc, char **argv) {
  assert(argc == 4 || (argc == 5 && !strcmp(argv[4], "--high-bit-stripes")));
  bool high_bits = argc == 5;
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t os, as;
  uint8 *rom = ReadWholeFile(argv[1], &os), *assets = ReadWholeFile(argv[2], &as);
  assert(os == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, os, week));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, os, 0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  const unsigned dirs[] = {1,2,4,5,6,8,9,10};
  const unsigned offsets[] = {0,0x7e,0x80,0x60,0x410,0x830,0x17fe,0x1800,0x1ffe};
  for (unsigned sc=0; sc<64; sc++) for (unsigned mode=0; mode<2; mode++)
    for (unsigned d=0; d<countof(dirs); d++) {
      unsigned dir=dirs[d]; if (mode && (dir & (dir-1))) continue;
      for (unsigned f=0; f<countof(offsets); f++) {
        snes_reset(sn,true); ppu_reset(g_zenv.ppu);
        memset(g_ram,0,0x20000);
        // Fill every possible original long-indirect stripe source, including
        // adjacent WRAM; nonzero legal Map16 words expose zero substitution.
        for(unsigned i=0x2000;i<0x12000;i+=2) {
          unsigned word = (i*13u/2+sc*29+f*7)&0xfff;
          // Three high bits are discarded by the original 16-bit tile*8.
          // Keep bit 12 clear: the second half of the address window is
          // not an established Map16 ROM lookup.
          if (high_bits) word |= ((i/2+sc+f)&7)<<13;
          WORD(g_ram[i])=word;
        }
        memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
        overworld_screen_index=sc; overworld_screen_trans_dir_bits2=dir;
        map16_load_src_off=offsets[f]; map16_load_dst_off=(f*7)&31; map16_load_var2=(f*11)&31;
        nmi_subroutine_index=0; nmi_disable_core_updates=4;
        submodule_index=3;
        memcpy(ref_ram,g_ram,sizeof(ref_ram)); unsigned minsp=0x1ff;
        unsigned steps=RunReference(sn,0x82,mode?0xe665:0xe6ca,mode?0xe68e:0xe6f8,0x30,0,0,&minsp);
        if(mode) OverworldTransitionScrollAndLoadMap(); else OverworldHandleMapScroll();
        if(!Compare(sn,ref_ram,minsp,week,sc,d*9+f,mode?"transition":"scroll",steps))return 1;
        if(nmi_subroutine_index!=3) continue;
        steps=RunReference(sn,0x80,0x8f3b,0x8f89,0x30,0,0,&minsp);
        NMI_UpdateOWScroll();
        if(!Compare(sn,ref_ram,minsp,week,sc,d*9+f,mode?"transition_upload":"scroll_upload",steps))return 1;
      }
    }
  // Build actual original terrain independently, then walk a succession of
  // directional stripe requests. This is not player movement or a frame.
  for(unsigned sc=0;sc<56;sc++) {
    if((sc&7)==7)continue;
    for(unsigned d=0;d<countof(dirs);d++) {
      snes_reset(sn,true); ppu_reset(g_zenv.ppu);
      memset(g_ram,0,0x20000);
      memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
      overworld_screen_index=sc;
      map16_load_src_off=0x830; map16_load_dst_off=17; map16_load_var2=9;
      memcpy(ref_ram,g_ram,sizeof(ref_ram)); unsigned minsp=0x1ff;
      unsigned steps=RunReference(sn,0x82,0xe9a1,0xea8e,0,0,0,&minsp);
      Overworld_DecompressAndDrawAllQuadrants();
      if(!Compare(sn,ref_ram,minsp,week,sc,d,"chain_map",steps))return 1;
      for(unsigned n=0;n<8;n++) {
        // The caller requests another crossing only after the previous one
        // consumed both components of a diagonal direction.
        if(!overworld_screen_trans_dir_bits2) {
          overworld_screen_trans_dir_bits2=dirs[d]; WORD(ref_ram[0x416])=dirs[d];
        }
        nmi_subroutine_index=ref_ram[0x17]=0;
        nmi_disable_core_updates=ref_ram[0x710]=4;
        steps=RunReference(sn,0x82,0xe6ca,0xe6f8,0x30,0,0,&minsp);
        OverworldHandleMapScroll();
        if(!Compare(sn,ref_ram,minsp,week,sc,d*8+n,"chain_scroll",steps))return 1;
        if(nmi_subroutine_index==3) {
          steps=RunReference(sn,0x80,0x8f3b,0x8f89,0x30,0,0,&minsp);
          NMI_UpdateOWScroll();
          if(!Compare(sn,ref_ram,minsp,week,sc,d*8+n,"chain_scroll_upload",steps))return 1;
        }
      }
    }
  }
  snes_free(sn);return 0;
}
