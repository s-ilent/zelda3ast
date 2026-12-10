// Compare the four original avatar DMA pointer stores, including odd byte
// indices, against the independently executed $80:86DE..86F9 instructions.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/misc.h"
#include "src/nmi.h"

int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week=atoi(argv[3]); size_t rs, as;
  uint8 *rom=ReadWholeFile(argv[1], &rs), *assets=ReadWholeFile(argv[2], &as);
  assert(week>=1 && week<=4 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  uint8 ref[0x20000]; Snes *sn=snes_init(ref);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned odd=0, low=0;
  for (unsigned i=0;i<606;i++) {
    memset(g_ram,0,sizeof ref); link_dma_graphics_index=i;
    bg_tile_animation_countdown=2; word_7EC013=2;
    memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu; c->k=0x80; c->pc=0x86de; c->db=0x80; c->dp=0;
    c->e=false; c->sp=0x1ff; cpu_setFlags(c,0); c->a=c->x=c->y=0;
    unsigned steps=0;
    while(c->k!=0x80 || c->pc!=0x86fa) { assert(++steps<16); cpu_runOpcode(c); }
    NMI_PrepareSprites();
    assert(!memcmp(g_ram+0xacc,ref+0xacc,8));
    if(i&1) odd++;
    if(dma_source_addr_3<0x2000 || dma_source_addr_4<0x2000) low++;
  }
  assert(odd==303 && low>0);
  printf("week=%u pointer cases=606 odd=%u low_mirror=%u\n",week,odd,low);
  snes_free(sn); free(rom); free(assets); return 0;
}
