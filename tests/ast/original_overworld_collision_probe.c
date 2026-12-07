#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/tile_detect.h"
#include "snes/dma.h"

// No reference ROM substitution; only original/US routine execution. Both
// sides consume the same explicit fixture inputs, then run independently.
static unsigned RunRead(Snes *sn, unsigned bank, unsigned entry, unsigned end,
                        uint16 x, uint16 y, uint8 native) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = entry; c->dp = 0; c->e = false;
  c->sp = 0x1ff; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
  WORD(sn->ram[0]) = y; WORD(sn->ram[2]) = x;
  WORD(g_ram[0]) = y; WORD(g_ram[2]) = x;
  unsigned steps = 0;
  while (c->k != bank || c->pc != end) {
    assert(++steps < 100); cpu_runOpcode(c);
  }
  assert(c->sp == 0x1ff && (cpu_getFlags(c) & 0x30) == 0x30);
  assert(snes_read(sn, (bank << 16) | end) == 0x6b);
  if ((uint8)c->a != native || memcmp(g_ram, sn->ram, 6) ||
      memcmp(g_ram+8, sn->ram+8, 0x20000-8)) {
    fprintf(stderr, "collision divergence %02x:%04x x=%04x y=%04x native=%02x ref=%02x\n",
            bank, entry, x, y, native, (uint8)c->a);
    abort();
  }
  // $06-$07 is the original lookup temporary, not gameplay state.
  return steps;
}

int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week <= 4);
  size_t os, as;
  uint8 *rom = ReadWholeFile(argv[1], &os), *assets = ReadWholeFile(argv[2], &as);
  assert(os == 0x100000 && ZeldaInstallAssetPack(assets, as));
  if (week) {
    ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
    assert(ZeldaConfigureAstCampaign(rom, os, week));
  } else { ZeldaInitialize(); ZeldaSetLanguage(NULL); }
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, os, week ? 0x4000 : 0x2000);
  unsigned fine_entry = week ? 0x887a : 0x882e, fine_end = fine_entry + 0x59;
  unsigned coarse_entry = week ? 0xdf2a : 0xfaa2, coarse_end = coarse_entry + 0x27;
  unsigned fine_count = week ? 4096 : kMap16ToMap8_SIZE / 8;
  unsigned coarse_count = week ? 4096 : kSomeTileAttr_SIZE;
  assert(fine_count && coarse_count && fine_count <= 4096 && coarse_count <= 4096);
  puts("week,stage,layout,cases,steps");
  for (unsigned layout = 0; layout < 2; layout++) {
    snes_reset(sn, true); ppu_reset(g_zenv.ppu);
    for (unsigned i=0;i<sizeof(ref_ram);i++) g_ram[i] = layout ? i*13+7 : 0;
    memset(g_zenv.sram,0,g_zenv.sram_size); memset(sn->cart->ram,0,g_zenv.sram_size);
    overworld_offset_base_x = layout ? 0x1c0 : 0x80;
    overworld_offset_base_y = layout ? 0xc00 : 0x400;
    overworld_offset_mask_y = layout ? 0x3f0 : 0x1f0;
    overworld_offset_mask_x = overworld_offset_mask_y >> 3;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    unsigned cases=0; uint64_t steps=0;
    for (unsigned t=0;t<fine_count;t++) for (unsigned sub=0;sub<4;sub++) {
      // Walk every row/column; wrap past the base in alternating fixtures.
      uint16 x=overworld_offset_base_x + ((t*2)&overworld_offset_mask_x) + (sub&1);
      uint16 y=overworld_offset_base_y + ((t>>5)*16 & overworld_offset_mask_y) + ((sub&2)*4);
      if(t&1){x-=overworld_offset_mask_x+1; y-=overworld_offset_mask_y+16;}
      unsigned pos=(((y-overworld_offset_base_y)&overworld_offset_mask_y)*8 |
                     ((x-overworld_offset_base_x)&overworld_offset_mask_x))>>1;
      dung_bg2[pos]=t; WORD(ref_ram[0x2000+pos*2])=t;
      steps+=RunRead(sn,0x80,fine_entry,fine_end,x,y,Overworld_GetTileAttributeAtLocation(x,y)); cases++;
    }
    printf("%u,fine,%u,%u,%llu\n",week,layout,cases,(unsigned long long)steps);
    cases=steps=0;
    for(unsigned t=0;t<coarse_count;t++) {
      uint16 x=overworld_offset_base_x + ((t*2)&overworld_offset_mask_x);
      uint16 y=overworld_offset_base_y + ((t>>5)*16 & overworld_offset_mask_y);
      if(t&1){x-=overworld_offset_mask_x+1; y-=overworld_offset_mask_y+16;}
      unsigned pos=(((y-overworld_offset_base_y)&overworld_offset_mask_y)*8 |
                     ((x-overworld_offset_base_x)&overworld_offset_mask_x))>>1;
      dung_bg2[pos]=t; WORD(ref_ram[0x2000+pos*2])=t;
      steps+=RunRead(sn,0x85,coarse_entry,coarse_end,x,y,Overworld_ReadTileAttribute(x,y)); cases++;
    }
    printf("%u,coarse,%u,%u,%llu\n",week,layout,cases,(unsigned long long)steps);
    assert(!memcmp(g_zenv.sram,sn->cart->ram,g_zenv.sram_size));
    assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
    assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
    assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  }
  snes_free(sn);return 0;
}
