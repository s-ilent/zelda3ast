// Original isolated score and ending transition bodies. No postamble or
// gameplay module dispatch, no reference state copied after initialization.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_broadcast.h"
#include <assert.h>
static uint8_t ram[0x20000], rom[0x100000];
uint8_t g_ram[0x20000];
static unsigned minsp, pc;
void HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }
static unsigned Get(const uint8_t *p, unsigned a) { return p[a] | p[a+1] << 8; }
static void Put(uint8_t *p, unsigned a, unsigned v) { p[a]=v; p[a+1]=v>>8; }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s; unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f) return ram[a-0x7e0000];
  if((b&127)<0x40&&o<0x2000) return ram[o];
  assert(o>=0x8000&&Offset(a)<sizeof(rom));return rom[Offset(a)];
}
void snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  (void)s;unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f){ram[a-0x7e0000]=v;return;}
  assert((b&127)<0x40&&o<0x2000);ram[o]=v;
}
static unsigned Run(unsigned bank,unsigned entry,unsigned endbank,unsigned endpc,bool m8,unsigned x,unsigned a,bool local) {
  Cpu c={0};c.i=true;c.k=c.db=bank;c.pc=entry;c.mf=m8;c.xf=true;c.x=x;c.a=a;
  c.sp=local?0x1fd:0x1fc;minsp=c.sp;
  Put(ram,local?0x1fe:0x1fd,0x7fff);if(!local)ram[0x1ff]=endbank;
  unsigned n=0;
  while(!(c.k==endbank&&c.pc==endpc)&&n<100000) {
    pc=c.k<<16|c.pc;cpu_runOpcode(&c);n++;if(c.sp<minsp)minsp=c.sp;
  }
  assert(n<100000);return n;
}
static void Init(unsigned seed) {
  // Sentinels throughout WRAM; vary all original fields, not just outputs.
  for(unsigned i=0;i<sizeof(ram);i++)ram[i]=(i*13u+(i>>8)*7u+seed*17u)^(seed>>3);
}
static void Compare(void) {
  if(!memcmp(ram,g_ram,minsp+1)&&!memcmp(ram+0x200,g_ram+0x200,sizeof(ram)-0x200))return;
  for(unsigned i=0;i<sizeof(ram);i++)if((i<=minsp||i>=0x200)&&ram[i]!=g_ram[i]) {
    fprintf(stderr,"diff %05x %02x != %02x, last PC %06x\n",i,ram[i],g_ram[i],pc);abort();
  }
}
int main(int argc,char **argv) {
  assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof(rom),f)==sizeof(rom)&&fgetc(f)==EOF);fclose(f);
  AstScoreTables tables;assert(AstBroadcast_ExtractScoreTables(rom,sizeof(rom),&tables));
  AstScoreTables saved=tables;
  const unsigned corrupt[]={0x89867a,0x89867c,0x89867d,0x898680,0x898684};
  for(unsigned i=0;i<sizeof(corrupt)/sizeof(*corrupt);i++) {
    unsigned off=Offset(corrupt[i]);rom[off]^=1;
    assert(!AstBroadcast_ExtractScoreTables(rom,sizeof(rom),&tables));
    assert(!memcmp(&tables,&saved,sizeof(tables)));rom[off]^=1;
  }
  assert(!AstBroadcast_ExtractScoreTables(rom,sizeof(rom)-1,&tables));
  assert(!AstBroadcast_ExtractScoreTables(NULL,sizeof(rom),&tables));
  assert(!AstBroadcast_ExtractScoreTables(rom,sizeof(rom),NULL));
  unsigned dispatch=rom[0xee + 0x17]|rom[0x106+0x17]<<8|rom[0x11e + 0x17]<<16;
  assert(dispatch==0x9ccad6);
  unsigned table=Get(rom,Offset(dispatch+6));assert(table==0xca90);
  assert(Get(rom,Offset(0x9c0000|table))==0xcaef);
  assert(Get(rom,Offset(0x9c0000|table)+2)==0xcb59);
  unsigned add=Get(rom,Offset(0x898681)),cases=0;unsigned long long steps=0;
  const unsigned awards[]={0,1,50,100,500,1000,0x7fff,0x8000,0xffff};
  const uint32_t scores[]={0,1,0xffff,0xffffff,0xffffffff,0x12345678};
  for(unsigned ep=0;ep<4;ep++)for(unsigned a=0;a<sizeof(awards)/sizeof(*awards);a++)for(unsigned j=0;j<sizeof(scores)/sizeof(*scores);j++) {
    Init(ep+a+j);Put(ram,0x2b2,ep*2);Put(ram,tables.slot[ep],scores[j]);Put(ram,tables.slot[ep]+2,scores[j]>>16);
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_AddEpisodeScore(g_ram,&tables,awards[a]));
    steps+=Run(0x8a,add,1,0x8000,false,0,awards[a],false);Compare();cases++;
  }
  printf("add %u %llu\n",cases,steps);cases=0;steps=0;
  for(unsigned ep=0;ep<4;ep++)for(unsigned item=0;item<0x51;item++)for(unsigned m=0;m<256;m+=item==0x37?1:51)for(unsigned j=0;j<6;j++) {
    Init(ep+item+m+j);Put(ram,0x2b2,ep*2);Put(ram,tables.slot[ep],scores[j]);Put(ram,tables.slot[ep]+2,scores[j]>>16);ram[0x1ffff]=m;
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_AwardItemScore(g_ram,&tables,item));
    steps+=Run(0x89,0x867a,0x89,0x8688,true,item*2,0,false);Compare();cases++;
  }
  printf("item %u %llu\n",cases,steps);cases=0;steps=0;
  const unsigned bright[]={6,0xe,0x16,0x1e,0x28,0x32,0x3a,0x42};
  const unsigned dark[]={0xa,0x12,0x1a,0x22,0x36,0x3e};
  for(unsigned dir=0;dir<2;dir++)for(unsigned i=0;i<(dir?6:8);i++)for(unsigned b=0;b<256;b++)for(unsigned parity=0;parity<2;parity++) {
    Init(b+i+dir);ram[0x10]=0x17;ram[0x11]=dir?dark[i]:bright[i];ram[0x13]=b;ram[0x1a]=parity;
    assert(Get(rom,Offset(0x9c0000|table)+ram[0x11])==(dir?0xcc54:0xcc42));
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingTransitionStep());steps+=Run(0x9c,dir?0xcc54:0xcc42,0x9c,0x8000,true,0,0,true);Compare();cases++;
  }
  printf("brightness %u %llu\n",cases,steps);cases=0;steps=0;
  for(unsigned ep=0;ep<4;ep++)for(unsigned flag=0;flag<2;flag++)for(unsigned pattern=0;pattern<16;pattern++) {
    Init(pattern+ep);ram[0x10]=0x17;ram[0x11]=0;Put(ram,0x2b2,ep*2);ram[0xf0b5]=flag?8:0;
    // Valid 15-bit colors, including both black and all-max endpoints.
    for(unsigned i=0;i<256;i++)Put(ram,0xc500+2*i,pattern==0?0:pattern==1?0x7fff:(i*7919+pattern*1337)&0x7fff);
    memcpy(g_ram,ram,sizeof(ram));unsigned cumulative_sp=0x1ff;
    for(unsigned i=0;i<32;i++) {
      assert(AstBroadcast_EndingTransitionStep());steps+=Run(0x9c,i?0xcb59:0xcaef,0x9c,0x8000,true,0,0,true);
      if(minsp<cumulative_sp)cumulative_sp=minsp;minsp=cumulative_sp;Compare();cases++;
    }
    assert(g_ram[0x11]==(ep==3?(flag?0x30:0x26):4));
    for(unsigned i=0;i<0x200;i++)assert(!g_ram[0xc500+i]);
  }
  printf("initial_fade %u %llu\n",cases,steps);cases=0;steps=0;
  // Deliberately nonzero targets and wrapping components preserve the
  // actual original subtractive operation, not a clamp-to-black formula.
  for(unsigned ep=0;ep<4;ep++)for(unsigned p=0;p<64;p++) {
    Init(p);ram[0x10]=0x17;ram[0x11]=2;Put(ram,0x2b2,ep*2);Put(ram,0xc007,p==0?0xffff:p==1?30:p);
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingTransitionStep());steps+=Run(0x9c,0xcb59,0x9c,0x8000,true,0,0,true);Compare();cases++;
  }
  printf("palette_boundaries %u %llu\n",cases,steps);
  Init(0);ram[0x10]=0x17;ram[0x11]=4;memcpy(g_ram,ram,sizeof(ram));assert(!AstBroadcast_EndingTransitionStep());assert(!memcmp(ram,g_ram,sizeof(ram)));
  Put(ram,0x2b2,7);memcpy(g_ram,ram,sizeof(ram));assert(!AstBroadcast_AddEpisodeScore(g_ram,&tables,5));assert(!memcmp(ram,g_ram,sizeof(ram)));
}
