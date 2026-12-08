// Original terminal save through WRAM jump, then independently audit the
// original mapper continuation to the BIOS entry (no BIOS execution).
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_broadcast.h"
#include <assert.h>
static uint8_t rom[0x100000], ram[0x20000], native_ram[0x20000];
static uint8_t sram[0x4000], native_sram[0x4000];
static unsigned ref_count, native_count, mapper_count, minsp;
static uint32_t ref_addr[4], native_addr[4], mapper_addr[14];
static uint8_t ref_value[4], native_value[4], mapper_value[14];
void HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a>>16)&127)*32768u+(a&32767); }
static void NativeWrite(void *context, uint16_t address, uint8_t value) {
  (void)context; assert(native_count<4);
  native_addr[native_count]=address; native_value[native_count++]=value;
}
static const AstBroadcastIo io={NULL,NULL,NativeWrite};
uint8_t snes_cpuRead(Snes *s,uint32_t a) {
  (void)s; unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f)return ram[a-0x7e0000];
  if((b&127)<0x40&&o<0x2000)return ram[o];
  if(b>=0x10&&b<=0x12&&o>=0x5000&&o<0x6000)return sram[(b-0x10)*0x1000+o-0x5000];
  assert(o>=0x8000&&Offset(a)<sizeof(rom));return rom[Offset(a)];
}
void snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  (void)s; unsigned b=a>>16,o=a&65535;
  if(b==0x7e||b==0x7f){ram[a-0x7e0000]=v;return;}
  if((b&127)<0x40&&o<0x2000){ram[o]=v;return;}
  if(b>=0x10&&b<=0x12&&o>=0x5000&&o<0x6000){sram[(b-0x10)*0x1000+o-0x5000]=v;return;}
  if(b>=1&&b<=14&&o==0x5000){assert(mapper_count<14);mapper_addr[mapper_count]=a;mapper_value[mapper_count++]=v;return;}
  assert((b&127)<0x40&&(o==0x4200||o==0x2100||o==0x420c||o==0x420b)&&ref_count<4);
  ref_addr[ref_count]=o;ref_value[ref_count++]=v;
}
int main(int argc,char **argv) {
  assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof(rom),f)==sizeof(rom)&&fgetc(f)==EOF);fclose(f);
  AstEndingExitProgram program;assert(AstBroadcast_ExtractEndingExit(rom,sizeof(rom),&program));
  AstEndingExitProgram saved=program;
  static const unsigned corrupt[]={0x9cd1a6,0x9cd1a9,0x9cd1ac,0x9cd1c1,0x9cd1c3,0x9cd1e3,0x9cd1fd};
  for(unsigned i=0;i<sizeof(corrupt)/sizeof(*corrupt);i++) {
    unsigned o=Offset(corrupt[i]);rom[o]^=0x80;
    assert(!AstBroadcast_ExtractEndingExit(rom,sizeof(rom),&program));assert(!memcmp(&program,&saved,sizeof(program)));rom[o]^=0x80;
  }
  assert(!AstBroadcast_ExtractEndingExit(NULL,sizeof(rom),&program));
  assert(!AstBroadcast_ExtractEndingExit(rom,sizeof(rom)-1,&program));
  unsigned cases=0;unsigned long long steps=0,mapper_steps=0;
  for(unsigned room=0;room<256;room++)for(unsigned pattern=0;pattern<3;pattern++) {
    for(unsigned i=0;i<sizeof(ram);i++)ram[i]=pattern==0?0:pattern==1?255:(i*13+(i>>8)*7+room*17);
    for(unsigned i=0;i<sizeof(sram);i++)sram[i]=pattern==0?0:pattern==1?255:(i*31+(i>>7)*11+room);
    ram[0x10]=0x17;ram[0x11]=0x24;ram[0x40c]=room;ram[0xf371]=room^0xa5;
    memcpy(native_ram,ram,sizeof(ram));memcpy(native_sram,sram,sizeof(sram));
    ref_count=native_count=mapper_count=0;
    assert(AstBroadcast_EndingCommit(native_ram,native_sram,sizeof(native_sram),&program,&io));
    Cpu c={0};c.k=c.db=0x9c;c.pc=0xd18d;c.mf=c.xf=true;c.sp=0x1ff;minsp=c.sp;
    unsigned n=0;
    while(!(c.k==0x7f&&c.pc==0xc000)&&n<300000){cpu_runOpcode(&c);n++;if(c.sp<minsp)minsp=c.sp;}
    assert(n<300000&&c.i&&c.sp==0x1ff);steps+=n;
    assert(ref_count==4&&native_count==4&&!mapper_count);
    assert(!memcmp(ref_addr,native_addr,sizeof(ref_addr))&&!memcmp(ref_value,native_value,sizeof(ref_value)));
    assert(!memcmp(sram,native_sram,sizeof(sram)));
    for(unsigned i=0;i<sizeof(ram);i++)if(i<=minsp||i>=0x200) {
      if(ram[i]!=native_ram[i]){fprintf(stderr,"WRAM %05x %02x != %02x room %02x pattern %u\n",i,ram[i],native_ram[i],room,pattern);abort();}
    }
    assert(!memcmp(sram+0x2000,ram+0xf000,0x500));
    // Reference-only continuation: independently establish what native
    // hands off instead of executing a physical cartridge mapper or BIOS.
    n=0;while(!(c.k==0&&c.pc==0xff40)&&n<100){cpu_runOpcode(&c);n++;}
    assert(n<100&&mapper_count==14);mapper_steps+=n;
    static const unsigned banks[]={5,6,9,7,4,2,1,12,8,3,10,11,13,14};
    for(unsigned i=0;i<14;i++){assert(mapper_addr[i]==(banks[i]<<16|0x5000));assert(mapper_value[i]==(i<8?0:0x80));}
    cases++;
  }
  // Invalid size, missing sink and wrong dispatch state leave both buffers unchanged.
  memcpy(native_ram,ram,sizeof(ram));memcpy(native_sram,sram,sizeof(sram));native_count=0;
  assert(!AstBroadcast_EndingCommit(native_ram,native_sram,0x2fff,&program,&io));
  assert(!AstBroadcast_EndingCommit(native_ram,native_sram,sizeof(native_sram),&program,NULL));
  assert(!AstBroadcast_EndingCommit(native_ram,native_sram,sizeof(native_sram),NULL,&io));
  assert(!memcmp(native_ram,ram,sizeof(ram))&&!memcmp(native_sram,sram,sizeof(sram))&&!native_count);
  native_ram[0x11]=0x22;ram[0x11]=0x22;
  assert(!AstBroadcast_EndingCommit(native_ram,native_sram,sizeof(native_sram),&program,&io));
  assert(!memcmp(native_ram,ram,sizeof(ram))&&!memcmp(native_sram,sram,sizeof(sram))&&!native_count);
  printf("cases=%u cpu_instructions=%llu mapper_instructions=%llu shutdown_writes=%u mapper_writes=%u\n",cases,steps,mapper_steps,cases*4,cases*14);
}
