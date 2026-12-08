// Original final-week animation bodies, independent native/CPU execution.
// No ending dispatcher postamble, frame timing, or physical OAM transfer.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/types.h"
#include "src/ending.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
uint8 g_ram[0x20000];
static uint8 ram[0x20000], rom[0x100000];
static unsigned minsp, pc, comparisons;
static unsigned long long instructions;
static bool original = true;
bool ZeldaAstOriginalCampaign(void) { return original; }
void HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a>>16)&127)*32768u+(a&32767); }
static void Put(uint8 *p,unsigned a,unsigned v) { p[a]=v; p[a+1]=v>>8; }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s; unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f)return ram[a-0x7e0000];
  if((b&127)<0x40&&o<0x2000)return ram[o];
  assert(o>=0x8000&&Offset(a)<sizeof(rom));return rom[Offset(a)];
}
void snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  (void)s; unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f){ram[a-0x7e0000]=v;return;}
  assert((b&127)<0x40&&o<0x2000);ram[o]=v;
}
static void Init(unsigned seed) {
  for(unsigned i=0;i<sizeof(ram);i++)ram[i]=(i*13u+(i>>8)*7u+seed*17u)^(seed>>3);
  ram[0x10]=0x17;
}
static void Step(const AstEndingPoseTables *t) {
  unsigned entry=ram[0x11]==0x2a?0xcc62:0xcc86;
  assert(ZeldaAstEndingPoseStep(t));
  Cpu c={0}; c.k=c.db=0x9c;c.pc=entry;c.mf=c.xf=true;c.sp=0x1fd;
  Put(ram,0x1fe,0x7fff);
  unsigned n=0;
  while(!(c.k==0x9c&&c.pc==0x8000)&&n<10000){pc=c.k<<16|c.pc;cpu_runOpcode(&c);n++;if(c.sp<minsp)minsp=c.sp;}
  assert(n<10000&&c.sp==0x1ff);instructions+=n;comparisons++;
  for(unsigned i=0;i<sizeof(ram);i++)if(i<=minsp||i>=0x200)if(ram[i]!=g_ram[i]){
    fprintf(stderr,"case %u entry %04x PC %06x diff %05x %02x != %02x\n",comparisons,entry,pc,i,ram[i],g_ram[i]);abort();
  }
}
int main(int argc,char **argv) {
  assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof(rom),f)==sizeof(rom)&&fgetc(f)==EOF);fclose(f);
  AstEndingPoseTables tables;assert(ZeldaAstExtractEndingPoseTables(rom,sizeof(rom),&tables));
  AstEndingPoseTables saved=tables;
  const unsigned ops[]={0x9defb5,0x9defbb,0x9deff9};
  for(unsigned i=0;i<3;i++){unsigned o=Offset(ops[i]);rom[o]^=1;assert(!ZeldaAstExtractEndingPoseTables(rom,sizeof(rom),&tables));assert(!memcmp(&tables,&saved,sizeof(tables)));rom[o]^=1;}
  assert(!ZeldaAstExtractEndingPoseTables(rom,sizeof(rom)-1,&tables));
  // All bottle positions, pearl states, all pan boundaries and arbitrary
  // preserved inventory bytes. Original $F428 invokes shared player reset.
  const unsigned x[]={0,79,80,159,160,255,0x8000,0xffff};
  for(unsigned b=0;b<5;b++)for(unsigned pearl=0;pearl<2;pearl++)for(unsigned j=0;j<8;j++)for(unsigned p=0;p<4;p++){
    Init(b+pearl+j+p);ram[0x11]=0x2a;ram[0xf357]=pearl;
    memset(ram+0xf35c,2,4);if(b<4)ram[0xf35c+b]=6;
    Put(ram,0xe2,0x1234);Put(ram,0x22,0x1234+x[j]);
    ram[0xf374]=p*85;ram[0xf36f]=255-p*85;
    memcpy(g_ram,ram,sizeof(ram));minsp=0x1ff;Step(&tables);
  }
  unsigned initialize=comparisons;
  // Every valid animation index, all timer bytes and both OAM layers;
  // hide and visible conditions, countdown and coordinate wrapping.
  for(unsigned idx=0;idx<15;idx++)for(unsigned delay=0;delay<256;delay++)for(unsigned layer=0;layer<2;layer++)for(unsigned hidden=0;hidden<2;hidden++){
    Init(idx+delay+layer+hidden);ram[0x11]=0x2c;ram[0x30d]=idx;ram[0x30b]=delay;
    ram[0xee]=layer;ram[0x4b]=hidden?12:0;Put(ram,0x1e83,delay?0:0xffff);
    memcpy(g_ram,ram,sizeof(ram));minsp=0x1ff;Step(&tables);
  }
  unsigned isolated=comparisons-initialize;
  for(unsigned p=0;p<16;p++){
    Init(p);ram[0x11]=0x2a;ram[0xee]=p&1;ram[0x4b]=p&2?12:0;
    memcpy(g_ram,ram,sizeof(ram));minsp=0x1ff;Step(&tables);
    unsigned n=0;while(ram[0x11]==0x2c&&n++<200)Step(&tables);
    assert(n<200&&ram[0x11]==0x2e&&ram[0x12c]==0x14&&ram[0x1e8c]==0);
  }
  unsigned consecutive=comparisons-initialize-isolated;
  // Wrong context / invalid original table access rejects before mutation.
  Init(0);ram[0x11]=0x2c;ram[0x30d]=15;memcpy(g_ram,ram,sizeof(ram));assert(!ZeldaAstEndingPoseStep(&tables));assert(!memcmp(g_ram,ram,sizeof(ram)));
  ram[0x30d]=13;ram[0x30b]=5;ram[0xee]=2;ram[0x4b]=0;memcpy(g_ram,ram,sizeof(ram));assert(!ZeldaAstEndingPoseStep(&tables));assert(!memcmp(g_ram,ram,sizeof(ram)));
  original=false;assert(!ZeldaAstEndingPoseStep(&tables));assert(!memcmp(g_ram,ram,sizeof(ram)));
  printf("initialize=%u isolated=%u consecutive=%u comparisons=%u instructions=%llu\n",initialize,isolated,consecutive,comparisons,instructions);
}
