#include "src/zelda_cpu_infra.h"
#include "src/zelda_rtl.h"
#include "snes/snes.h"
extern Snes *g_snes;
extern Cpu *g_cpu;
uint8 g_ram[0x20000];
ZeldaEnv g_zenv;
static unsigned callbacks;
void ZeldaSetupEmuCallbacks(uint8 *r,ZeldaRunFrameFunc *f,ZeldaSyncAllFunc *s) {
  assert((r && f && s) || (!r && !f && !s)); callbacks += !!f;
}
void ZeldaRunFrameInternal(uint16 input,int run) { (void)input; (void)run; abort(); }
#ifdef BASELINE
extern bool BaselineFrame(uint16 input_state, int run_what);
#else
#define BaselineFrame EmuRunReferenceFrame
#endif
static uint32_t digest(const void *ptr,size_t n) {
  const uint8_t *p=ptr; uint32_t h=2166136261u;
  while(n--) h=(h^*p++)*16777619u;
  return h;
}
int main(int argc,char **argv) {
  assert(argc==3);
  FILE *f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);
  uint8 *b=malloc(n);assert(b && fread(b,1,n,f)==n);fclose(f);
  bool ast=n==0x400000;
#ifdef BASELINE
  assert(!ast && EmuInitialize(b,n));
#else
  if(ast) {
    uint32_t h=digest(b,n);
    assert(!EmuInitialize(b,n)); // never apply US patches to AST
    assert(EmuInitializeAstReference(b,n));
    assert(digest(b,n)==h && digest(g_snes->cart->rom,n)==h);
    assert(g_snes->cart->ramSize==0x4000);
    // High SRAM must not alias the normal ALTTP save region.
    snes_write(g_snes,0x7004ff,0x12);snes_write(g_snes,0x7024ff,0x34);
    assert(snes_read(g_snes,0x7004ff)==0x12 && snes_read(g_snes,0x7024ff)==0x34);
    snes_reset(g_snes,true);
  } else { assert(!EmuInitializeAstReference(b,n)); assert(EmuInitialize(b,n)); }
#endif
  assert(callbacks==(ast?0:1));free(b);
  puts("step,input,pc,module,submodule,nmi_boolean,frame_counter,sp,flags,a,x,y,db,dp,ram_fnv,sram_fnv,vram_fnv,cgram_fnv,oam_fnv,apu_cycles,mode,blank");
  for(int i=0;i<atoi(argv[2]);i++) {
    uint16 input=(ast && i%20==2)?0x108:0;
    if(!BaselineFrame(input,1)) return 2;
    printf("%d,%04x,%06x,%02x,%02x,%02x,%02x,%04x,%02x,%04x,%04x,%04x,%02x,%04x,%08x,%08x,%08x,%08x,%08x,%u,%u,%u\n",i,input,g_cpu->k*65536+g_cpu->pc,g_emulated_ram[0x10],g_emulated_ram[0x11],g_emulated_ram[0x12],g_emulated_ram[0x1a],g_cpu->sp,cpu_getFlags(g_cpu),g_cpu->a,g_cpu->x,g_cpu->y,g_cpu->db,g_cpu->dp,digest(g_emulated_ram,0x20000),digest(g_snes->cart->ram,g_snes->cart->ramSize),digest(g_snes->ppu->vram,sizeof(g_snes->ppu->vram)),digest(g_snes->ppu->cgram,sizeof(g_snes->ppu->cgram)),digest(g_snes->ppu->oam,sizeof(g_snes->ppu->oam)),g_snes->apu->cycles,g_snes->ppu->mode,g_snes->ppu->forcedBlank);fflush(stdout);
  }
#ifndef BASELINE
  EmuShutdownReference();
#endif
  return 0;
}
