/* Temporary probe-only native perturbation. Never changes reference state. */
#ifndef AST_PERTURBATION_WATCH_H
#define AST_PERTURBATION_WATCH_H
#include <inttypes.h>
static unsigned perturb_mode, perturb_frame;
static uint64_t perturb_hash(const void *ptr, size_t n) {
  const uint8 *p=ptr; uint64_t h=UINT64_C(14695981039346656037);
  while(n--) h=(h^*p++)*UINT64_C(1099511628211);
  return h;
}
static void perturb_init(void) {
  const char *mode=getenv("AST_PERTURB_MODE");
  assert(mode && strlen(mode)==1 && *mode>='0' && *mode<='4');
  perturb_mode=*mode-'0';
}
static bool perturb_target(unsigned i, bool dungeon_route) {
  if(perturb_mode==1 || perturb_mode==2) return i<16;
  if(perturb_mode==3) return i==0x74 || i==0x75;
  if(perturb_mode==4) return (i>=0xbd && i<=0xcd) ||
      (dungeon_route && ((i>=0x7c && i<=0x7f)||(i>=0xb7 && i<=0xb9)));
  return false;
}
static void perturb_apply(unsigned week,unsigned id,unsigned frame,const char *stage,bool dungeon_route) {
  unsigned n=0;
  for(unsigned i=0;i<512;i++) if(perturb_target(i,dungeon_route)) {
    uint8 old=g_ram[i];
    g_ram[i]^=perturb_mode==2 ? (i&1?0xaa:0x55) : 0xff;
    assert(g_ram[i]!=old); n++;
  }
  fprintf(stderr,"PERT_APPLY,%u,%u,%u,%s,%u\n",week,id,frame,stage,n);
}
static void perturb_snapshot(Snes *sn,unsigned week,unsigned id,unsigned frame,const char *stage,unsigned minsp,bool dungeon_route) {
  fprintf(stderr,"PERT_STATE,%u,%u,%u,%s,%06x,%04x,%u,",week,id,frame,stage,((unsigned)sn->cpu->k<<16)|sn->cpu->pc,minsp,dungeon_route);
  for(unsigned i=0;i<512;i++)fprintf(stderr,"%02x",g_ram[i]);
  fprintf(stderr,",%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64,
      perturb_hash(g_ram+512,0x20000-512),perturb_hash(g_zenv.sram,0x4000),
      perturb_hash(g_zenv.ppu->vram,sizeof(sn->ppu->vram)),perturb_hash(g_zenv.ppu->cgram,sizeof(sn->ppu->cgram)),perturb_hash(g_zenv.ppu->oam,sizeof(sn->ppu->oam)));
  fprintf(stderr,",%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64 "\n",
      perturb_hash(sn->ram,0x20000),perturb_hash(sn->cart->ram,0x4000),perturb_hash(sn->ppu->vram,sizeof(sn->ppu->vram)),perturb_hash(sn->ppu->cgram,sizeof(sn->ppu->cgram)),perturb_hash(sn->ppu->oam,sizeof(sn->ppu->oam)));
  perturb_frame=frame;
}
#endif
