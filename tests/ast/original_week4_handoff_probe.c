// Isolated, original dispatch comparisons. No emulated production path.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/sprite_main.h"
#include "src/misc.h"
#include "src/ancilla.h"

static unsigned RunLocal(Snes *sn, unsigned bank, unsigned entry, unsigned x, bool long_return, unsigned *minsp) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = entry; c->dp = 0; c->e = false; c->sp = 0x1ff;
  cpu_setFlags(c, 0x34); c->a = c->y = 0; c->x = x;
  unsigned n = 0; *minsp = c->sp;
  while (!(c->sp == 0x1ff && snes_read(sn, (c->k << 16) | c->pc) == (long_return ? 0x6b : 0x60))) {
    assert(++n < 1000000); cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
    if (c->sp < *minsp) *minsp = c->sp;
  }
  assert(c->k == bank); return n;
}
static void CheckMemory(Snes *sn, unsigned minsp, bool dp) {
  unsigned diffs = 0;
  for (unsigned i=0;i<0x20000;i++) if (g_ram[i] != sn->ram[i]) {
    if ((dp && i<16) || (i>minsp && i<=0x1ff)) continue;
    if (diffs++ < 20) fprintf(stderr,"WRAM %05x native %02x reference %02x\n",i,g_ram[i],sn->ram[i]);
  }
  assert(!diffs);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
// Original three SRAM windows, no reference-state copying after initialization.
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {
  if (b>=0x10 && b<=0x12 && a>=0x5000 && a<0x6000) return c->ram[(b-0x10)*0x1000+a-0x5000];
  return __real_cart_read(c,b,a);
}
void __wrap_cart_write(Cart *c, uint8_t b, uint16_t a, uint8_t v) {
  if (b>=0x10 && b<=0x12 && a>=0x5000 && a<0x6000) {c->ram[(b-0x10)*0x1000+a-0x5000]=v;return;}
  __real_cart_write(c,b,a,v);
}
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;
  uint8 *orig=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  unsigned w=atoi(argv[3]);assert(os==0x100000&&w>=1&&w<=4);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,w,false));assert(ZeldaConfigureAstCampaign(orig,os,w));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  unsigned long long steps=0;unsigned calls=0,spawns=0,full=0,commits=0,advice_mask=0;
  for(unsigned state=16;state<=19;state++)for(unsigned k=0;k<16;k++)
  for(unsigned slot=0;slot<=16;slot++)for(unsigned f=0;f<(state==16?16:80);f++) {
    if(state==16 && slot==k)continue;
    if(state!=16 && slot!=16)continue;
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    WORD(g_ram[0x2b2])=6;g_ram[0x1ffff]=6;
    sprite_state[k]=9;sprite_type[k]=0x16;player_is_indoors=1;main_module_index=3;
    sprite_subtype2[k]=state;frame_counter=(f&1)?32:0;submodule_index=(f&2)?2:0;
    player_sleep_in_bed_state=7;link_player_handler_state=0x16;
    sprite_flags2[k]=2;sprite_flags3[k]=0x10;sprite_oam_flags[k]=5;sprite_obj_prio[k]=0x20;
    Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);link_x_coord=0x1210;link_y_coord=0x1210;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;cur_object_index=k;Sprite_Get16BitCoords(k);
    if(state==16)for(unsigned j=0;j<16;j++)if(j!=slot&&j!=k)sprite_state[j]=9;
    if(state==18)sprite_delay_aux1[k]=(f&4)?1:0;
    const uint8 medals[]={0,0x3f,0x7f,0xff,0xff};g_ram[0xf37c]=medals[state==16?f>>2:f>>4];g_ram[0xf0b5]=(state==16?(f&1)!=0:f>=64)?8:0;
    g_ram[0x40c]=(f&1)?0xff:0x22;g_ram[0xf371]=0x41;
    for(unsigned i=0;i<0x4000;i++)g_zenv.sram[i]=sn->cart->ram[i]=(uint8)(i*17+f*29);
    Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp;
    steps+=RunLocal(sn,0x85,0xe42d,k,true,&minsp);
    assert(ZeldaAstRunOpeningElder(k));
    CheckMemory(sn,minsp,true);
    if(state==16&&sprite_subtype2[k]==17){if(slot<16){assert(sprite_type[slot]==0x76&&sprite_ai_state[slot]==12);spawns++;}else full++;}
    if(state==18&&sprite_subtype2[k]==19){assert(!link_player_handler_state&&!player_sleep_in_bed_state&&g_ram[0xf3c8]);static const uint16 messages[]={0x12c,0x12b,0x12d,0x12e,0x12f};assert(dialogue_message_index==messages[f>>4]);advice_mask|=1u<<(f>>4);commits++;}
    calls++;
  }
  assert(advice_mask==31);
  printf("elder-handoff,%u,%u,%llu,%u,%u,%u\n",w,calls,steps,spawns,full,commits);
  snes_free(sn);free(orig);return 0;
}
