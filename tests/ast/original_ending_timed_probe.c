// Original scene-selection and timed ending orchestration. Stop at actual
// consumer entry or RTS; do not stub a renderer or actor and continue.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_broadcast.h"
#include "src/sprite.h"
#include <assert.h>
static uint8_t ram[0x20000], rom[0x100000];
uint8_t g_ram[0x20000];
static unsigned minsp, pc, end_a, end_x;
static unsigned radio_reads, radio_writes, native_reads, native_writes;
static uint8_t radio, native_radio;
static uint8_t RadioRead(void *ctx, uint16_t address) {
  (void)ctx; assert(address==0x2197); native_reads++; return native_radio;
}
static void RadioWrite(void *ctx, uint16_t address, uint8_t value) {
  (void)ctx; assert(address==0x2197 && native_reads==native_writes+1);
  native_writes++; native_radio=value;
}
static const AstBroadcastIo io={NULL,RadioRead,RadioWrite};
void HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }
static unsigned Get(const uint8_t *p, unsigned a) { return p[a] | p[a+1] << 8; }
static void Put(uint8_t *p, unsigned a, unsigned v) { p[a]=v; p[a+1]=v>>8; }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s; unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f) return ram[a-0x7e0000];
  if((b&127)<0x40&&o<0x2000) return ram[o];
  if((b&127)<0x40&&o==0x2197){radio_reads++;return radio;}
  assert(o>=0x8000&&Offset(a)<sizeof(rom));return rom[Offset(a)];
}
void snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  (void)s;unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f){ram[a-0x7e0000]=v;return;}
  if((b&127)<0x40&&o==0x2197){assert(radio_reads==radio_writes+1);radio_writes++;radio=v;return;}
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
  assert(n<100000);end_a=c.a;end_x=c.x;return n;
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

// Independent reference action classifier: stop only at an actual consumer
// address (or return), not at an address selected by the native result.
static AstEndingAction RunTimed(unsigned entry, unsigned long long *steps) {
  Cpu c={0};c.i=c.mf=c.xf=true;c.k=c.db=0x9c;c.pc=entry;c.sp=0x1fd;minsp=c.sp;
  Put(ram,0x1fe,0x7fff);
  for(unsigned n=0;n<1000;n++) {
    pc=c.k<<16|c.pc;
    AstEndingAction action=kAstEndingUnsupported;
    switch(pc) {
    case 0x9c8000: action=kAstEndingNone;break;
    case 0x8e9bdd: action=kAstEndingRender;break;
    case 0x8e9bd5: action=kAstEndingInitialize;break;
    case 0x9cce83: action=kAstEndingActor76First;break;
    case 0x9cce93: action=kAstEndingActor16First;break;
    case 0x9ccea3: action=kAstEndingActor76Second;break;
    case 0x9cceaf: action=kAstEndingActor16Second;break;
    case 0x9ccebb: action=kAstEndingActorEffect;break;
    case 0x9ccec0: action=kAstEndingActorPair;break;
    case 0x9ccef2: action=kAstEndingActor62;break;
    }
    if(action!=kAstEndingUnsupported){*steps+=n;return action;}
    cpu_runOpcode(&c);if(c.sp<minsp)minsp=c.sp;
  }
  abort();
}

static unsigned cases, actions[11];
static unsigned long long steps;
static void Timed(const AstEndingTables *tables,unsigned entry,unsigned sub,unsigned stage,unsigned episode,unsigned count,unsigned msg,unsigned seed) {
  // No consumer stubs or multi-frame execution from an incomplete call.
  // Each test is an independent sentinel-filled fixture at the body entry.
  Init(seed);ram[0x10]=0x17;ram[0x11]=sub;Put(ram,0x1e81,stage);Put(ram,0x2b2,episode*2);
  Put(ram,0x1e83,count);Put(ram,0x1e8c,msg);
  radio_reads=radio_writes=native_reads=native_writes=0;radio=native_radio=seed;
  memcpy(g_ram,ram,sizeof(ram));
  AstEndingAction a=AstBroadcast_EndingTimedStep(g_ram,tables,&io);
  AstEndingAction b=RunTimed(entry,&steps);
  if(a!=b) {fprintf(stderr,"action mismatch sub=%02x stage=%u ep=%u count=%04x msg=%u %d != %d\n",sub,stage,episode,count,msg,a,b);abort();}
  Compare();assert(radio==native_radio&&radio_reads==native_reads&&radio_writes==native_writes);
  actions[a]++;cases++;
}
int main(int argc,char **argv) {
  assert(argc==3);FILE*f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof(rom),f)==sizeof(rom)&&fgetc(f)==EOF);fclose(f);
  assert(Sprite_ConfigureAst(rom,sizeof(rom),atoi(argv[2]),false));
  AstEndingTables tables;assert(AstBroadcast_ExtractEndingTables(rom,sizeof(rom),&tables));
  AstEndingTables saved=tables;
  const unsigned corrupt[]={0x828647,0x828649,0x82864a,0x82869b,0x8286a1,0x9cccdf,0x9ccd77,0x9ccdc8,0x9cce3b,0x9ccd0c,0x9ccda2};
  for(unsigned i=0;i<sizeof(corrupt)/sizeof(*corrupt);i++) {
    unsigned off=Offset(corrupt[i]);rom[off]^=0x80;
    assert(!AstBroadcast_ExtractEndingTables(rom,sizeof(rom),&tables));
    assert(!memcmp(&tables,&saved,sizeof(tables)));rom[off]^=0x80;
  }
  assert(!AstBroadcast_ExtractEndingTables(rom,sizeof(rom)-1,&tables));
  assert(!AstBroadcast_ExtractEndingTables(NULL,sizeof(rom),&tables));
  assert(!AstBroadcast_ExtractEndingTables(rom,sizeof(rom),NULL));
  for(unsigned ep=0;ep<4;ep++)for(unsigned scene=0;scene<4;scene++)for(unsigned seed=0;seed<16;seed++) {
    Init(seed);Put(ram,0x2b2,ep*2);Put(ram,0x1e81,scene);ram[0x10]=0x17;
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingSceneSelect(g_ram,&tables));
    steps+=Run(0x82,0x8632,0x82,0x8656,true,0,0,true);Compare();assert(end_x==(ep*4+scene)*2);cases++;
    Init(seed);Put(ram,0x2b2,ep*2);Put(ram,0x1e81,scene);ram[0x10]=0x17;
    uint8_t palette=0;memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingSceneGraphics(g_ram,&tables,&palette));
    steps+=Run(0x82,0x868b,0x82,0x86ac,true,0,0,true);Compare();assert((end_a&255)==palette&&end_x==ep*4+scene);cases++;
  }
  printf("scene %u %llu\n",cases,steps);cases=0;steps=0;
  const unsigned sub[]={8,0x10,0x18,0x20};
  const unsigned bounds[]={0,1,2,255,256,0x7fff,0x8000,0x8001,0xffff};
  for(unsigned ep=0;ep<4;ep++)for(unsigned s=0;s<4;s++)for(unsigned stage=0;stage<4;stage++)for(unsigned i=0;i<sizeof(bounds)/sizeof(*bounds);i++)
    Timed(&tables,0xcbfb,sub[s],stage,ep,bounds[i],0,i+s);
  printf("early %u %llu\n",cases,steps);cases=0;steps=0;
  // Every countdown value across the actual long and three short scenes,
  // all cue endpoints, both normal and wrapping signed counters.
  for(unsigned c=0;c<=tables.ticks[12]+1u;c++) Timed(&tables,0xccce,0x2e,0,3,c,0,c);
  for(unsigned stage=1;stage<=3;stage++)for(unsigned c=0;c<=tables.ticks[12+stage]+1u;c++)
    Timed(&tables,0xcd45,0x2c+stage*8,stage,3,c,0,c);
  for(unsigned stage=1;stage<=3;stage++)for(unsigned i=0;i<sizeof(bounds)/sizeof(*bounds);i++)
    Timed(&tables,0xcd45,0x2c+stage*8,stage,3,bounds[i],0,i);
  // Exhaust the real message table indexes at each initialization cue.
  for(unsigned i=0;i<7;i++)for(unsigned msg=0;msg<7;msg++)
    Timed(&tables,0xccce,0x2e,0,3,tables.long_show[i]+1,msg,i+msg);
  for(unsigned j=0;j<2;j++)for(unsigned i=0;i<3;i++)for(unsigned msg=0;msg<6;msg++)
    Timed(&tables,0xcd45,0x34+j*8,j+1,3,tables.short_show[j][i]+1,msg,i+msg);
  // All receiver byte values, ordered read then write, exact other bits.
  for(unsigned v=0;v<256;v++)Timed(&tables,0xccce,0x2e,0,3,0x5b3,0,v);
  printf("final %u %llu\n",cases,steps);
  for(unsigned i=1;i<11;i++){printf("action %u %u\n",i,actions[i]);assert(actions[i]);}
  cases=0;steps=0;
  // All real scene actor constructors, every first available slot, full
  // pools and pools with multiple free slots, both indoor/outdoor states.
  for(unsigned ep=0;ep<4;ep++)for(unsigned stage=0;stage<(ep<2?3:4);stage++)
    for(unsigned slot=0;slot<=16;slot++)for(unsigned pool=0;pool<4;pool++)for(unsigned indoor=0;indoor<2;indoor++) {
      Init(slot+pool+indoor);Put(ram,0x2b2,ep*2);Put(ram,0x1e81,stage);ram[0x1b]=indoor;
      for(unsigned i=0;i<16;i++)ram[0xdd0+i]=slot<16 && i<=slot && slot-i<=pool?0:9;
      memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingSpawnSceneActors(&tables));
      steps+=Run(0x9c,0xcf13,0x9c,0x8000,true,0,0,true);Compare();cases++;
    }
  printf("scene_actors %u %llu\n",cases,steps);cases=0;steps=0;
  // Post-loader scene initialization is a real original continuation.
  // The common world-loading call itself is not stubbed or claimed here.
  static const unsigned scene_sub[]={4,0xc,0x14,0x1c,0x26,0x30,0x38,0x40};
  for(unsigned ep=0;ep<4;ep++)for(unsigned stage=0;stage<(ep<2?3:4);stage++)
    for(unsigned s=0;s<8;s++)for(unsigned load=0;load<4;load++)for(unsigned seed=0;seed<4;seed++) {
      Init(seed);Put(ram,0x2b2,ep*2);Put(ram,0x1e81,stage);ram[0x10]=0x17;
      ram[0xb0]=load;ram[0x1b]=seed&1;
      memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingSceneAfterLoad(&tables,scene_sub[s]));
      steps+=Run(0x9c,0xcbd6,0x9c,0x8000,true,0,scene_sub[s],true);Compare();cases++;
    }
  printf("scene_tail %u %llu\n",cases,steps);cases=0;steps=0;
  static const unsigned actor_entry[]={0xce83,0xce93,0xcea3,0xceaf,0,0xcec0,0xcef2};
  static const unsigned source[]={4,8,6,10,12,14,18};
  // Actor search/modify routines with multiple matching actors, absent
  // actors, and empty/full allocation pools. Test the real bodies here.
  for(unsigned act=0;act<7;act++)if(actor_entry[act])for(unsigned a=0;a<=16;a++)for(unsigned b=0;b<=16;b++)for(unsigned pool=0;pool<3;pool++) {
    Init(a+b+pool);ram[0x10]=0x17;ram[0x1b]=pool&1;
    for(unsigned i=0;i<16;i++){ram[0xdd0+i]=pool==0?0:9;ram[0xe20+i]=0x55;}
    if(pool==2)ram[0xdd0+15]=0;
    if(a<16){ram[0xdd0+a]=9;ram[0xe20+a]=0x76;}
    if(b<16){ram[0xdd0+b]=9;ram[0xe20+b]=0x16;}
    if(a>0 && a<16 && a-1!=b){ram[0xdd0+a-1]=9;ram[0xe20+a-1]=0x76;}
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingApplyActorCue(&tables,kAstEndingActor76First+act));
    steps+=Run(0x9c,actor_entry[act],0x9c,0x8000,true,source[act],0,true);Compare();cases++;
  }
  printf("actor_cues %u %llu\n",cases,steps);
  cases=0;steps=0;
  for(unsigned slot=0;slot<=5;slot++)for(unsigned rotate=0;rotate<5;rotate++)for(unsigned pool=0;pool<8;pool++)for(unsigned floor=0;floor<2;floor++) {
    Init(slot+rotate+pool+floor);ram[0x10]=0x17;ram[0xee]=floor;ram[0x476]=floor^1;
    ram[0x3c4]=rotate;
    static const unsigned types[]={1,0x3c,0x13,0xa,0x48,0x48,0x48,0x1e};
    for(unsigned i=0;i<5;i++)ram[0xc4a+i]=i==slot?0:types[pool];
    if(pool==5){ram[0xc4a]=0x48;ram[0xc4b]=1;ram[0xc4c]=1;ram[0xc4d]=1;ram[0xc4e]=1;}
    if(pool==6){ram[0xc4a]=0x48;ram[0xc4b]=0x48;ram[0xc4c]=1;ram[0xc4d]=1;ram[0xc4e]=1;}
    memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingApplyActorCue(&tables,kAstEndingActorEffect));
    steps+=Run(0x9c,0xcebb,0x9c,0x8000,true,12,0,true);Compare();cases++;
  }
  printf("effect %u %llu\n",cases,steps);
  Init(0);ram[0x10]=0x17;ram[0x11]=0x2e;Put(ram,0x1e83,tables.long_show[0]+1);Put(ram,0x1e8c,7);memcpy(g_ram,ram,sizeof(ram));
  assert(AstBroadcast_EndingTimedStep(g_ram,&tables,&io)==kAstEndingUnsupported);assert(!memcmp(ram,g_ram,sizeof(ram)));
  Put(ram,0x1e83,0x5b3);memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingTimedStep(g_ram,&tables,NULL)==kAstEndingNone);assert(g_ram[0x12c]==0xf1&&Get(g_ram,0x1e83)==0x5b2);
  Init(0);ram[0x10]=0x17;ram[0x11]=4;memcpy(g_ram,ram,sizeof(ram));assert(AstBroadcast_EndingTimedStep(g_ram,&tables,&io)==kAstEndingUnsupported);assert(!memcmp(ram,g_ram,sizeof(ram)));
}
