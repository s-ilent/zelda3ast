#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
// Test-only mapping of the documented original broadcast save window.
// Never maps other broadcast devices or claims full hardware emulation.
static bool original_map;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) return c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000];
  return __real_cart_read(c, bank, addr);
}
void __wrap_cart_write(Cart *c, uint8_t bank, uint16_t addr, uint8_t v) {
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) { c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000] = v; return; }
  __real_cart_write(c, bank, addr, v);
}
int main(int argc, char **argv) {
  assert(argc == 5);
  size_t os,rs,as; uint8 *orig=ReadWholeFile(argv[1],&os), *rest=ReadWholeFile(argv[2],&rs), *assets=ReadWholeFile(argv[3],&as);
  unsigned week=atoi(argv[4]); assert(week>=1 && week<=4 && os==0x100000 && rs==0x400000);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rest,rs,week));
  static const unsigned starts[]={0xd020,0xdec4,0xe1da,0xe85b};
  unsigned start=starts[week-1], end=start+0x19a;
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);
  original_map=true; cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,config_source,identity,fixture,steps,wram_raw,wram_outside_scratch,sram,ref_pc");
  for (unsigned source=0;source<2;source++) {
    assert(ZeldaConfigureAstInitialState(source?rest:orig,source?rs:os,week));
  for(unsigned id=1;id<=7;id++) for(unsigned f=0;f<8;f++) {
    snes_reset(sn,true);
    for(unsigned i=0;i<0x20000;i++) g_ram[i]=(f==0?0:(uint8)(i*17+f*31));
    for(unsigned i=0;i<0x4000;i++) g_zenv.sram[i]=(f==0?0:(uint8)(i*13+f*19));
    g_ram[0x10]=0;g_ram[0x11]=2;g_ram[0xf422]=f==1?0:0x12;
    // Cover both avatar indices, inventory normalization, checksum update
    // and all event thresholds (first two episodes), including endpoints.
    static const uint8 minutes[]={0,10,12,17,20,21,23,30};
    g_ram[0x1ffff]=minutes[f];
    g_ram[0x40c]=f==1?0xff:2*f;
    g_ram[0xf371]=0x33;g_ram[0xf35c]=8;g_ram[0xf35d]=7;g_ram[0xf35e]=8;
    g_zenv.sram[0x1c]=f&1;
    g_zenv.sram[0x2416]=id;g_zenv.sram[0x2417]=0;
    memcpy(ref_ram,g_ram,0x20000);memcpy(sn->cart->ram,g_zenv.sram,0x4000);
    Cpu *c=sn->cpu;c->k=0x8c;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0, minsp=c->sp;while(c->k!=0x8c || c->pc!=end) { assert(++steps<200000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp; }
    assert(ZeldaAstFinalizeInitialState());
    unsigned raw=0,out=0,sram=0;
    for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=ref_ram[i]) {raw++;if(i>=16 && !(i>minsp && i<=0x1ff)) {out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
    for(unsigned i=0;i<0x4000;i++) if(g_zenv.sram[i]!=sn->cart->ram[i]) {sram++;fprintf(stderr,"SRAM %04x %02x %02x\n",i,g_zenv.sram[i],sn->cart->ram[i]);}
    printf("%u,%s,%u,%u,%u,%u,%u,%u,8c%04x\n",week,source?"restored":"original",id,f,steps,raw,out,sram,end);fflush(stdout);
    assert(!out && !sram);
  }
  }
  // Fail closed before any mutation for unsupported identity and profile.
  uint32 rh=digest(g_ram,0x20000);
  for (unsigned id=0;id<=8;id+=8) {
    g_zenv.sram[0x2416]=id;g_zenv.sram[0x2417]=0;
    uint32 sh=digest(g_zenv.sram,0x4000);
    assert(!ZeldaAstFinalizeInitialState());
    assert(rh==digest(g_ram,0x20000) && sh==digest(g_zenv.sram,0x4000));
  }
  g_zenv.sram[0x2416]=1;g_zenv.sram[0x1c]=2;
  uint32 sh=digest(g_zenv.sram,0x4000);
  assert(!ZeldaAstFinalizeInitialState() && sh==digest(g_zenv.sram,0x4000) && rh==digest(g_ram,0x20000));
  assert(!ZeldaConfigureAstInitialState(orig,os,week%4+1));
  assert(!ZeldaAstFinalizeInitialState());
  snes_free(sn);return 0;
}
