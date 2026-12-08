#include "snes/cpu.h"
#include "snes/snes.h"
#include <assert.h>
static uint8_t ram[0x20000], rom[0x100000];
static unsigned nwrite; static uint32_t writes[8];
void HookedFunctionRts(int l) { (void)l; abort(); }
uint8_t snes_cpuRead(Snes *s,uint32_t a) {
  (void)s; unsigned bank=a>>16, off=a&65535;
  if(bank==0x7e||bank==0x7f)return ram[a-0x7e0000];
  if((bank&127)<0x40&&off<0x2000)return ram[off];
  size_t pos=(bank&127)*32768u+(off&32767); assert(off>=0x8000&&pos<sizeof rom);return rom[pos];
}
void snes_cpuWrite(Snes *s,uint32_t a,uint8_t v) {
  (void)s;unsigned bank=a>>16,off=a&65535;
  if(bank==0x7e||bank==0x7f){ram[a-0x7e0000]=v;return;}
  if((bank&127)<0x40&&off<0x2000){ram[off]=v;return;}
  assert((bank&127)<0x40 && nwrite<8);writes[nwrite++]=off<<8|v;
}
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);
 unsigned total=0,skip=0,upload=0;
 for(unsigned flag=0;flag<256;flag++)for(unsigned i=0;i<2;i++){
  memset(ram,0,sizeof ram);ram[0x136]=flag;nwrite=0;
  Cpu c={0};c.k=0x82;c.db=0x82;c.pc=0x852b;c.mf=c.xf=true;c.i=i;c.sp=0x1fd;ram[0x1fe]=0xff;ram[0x1ff]=0x7f;
  unsigned n=0;while(!(c.k==0x82&&c.pc==0x8000)&&!(c.k==0x80&&c.pc==0x88d4)&&n<100){cpu_runOpcode(&c);n++;}
  assert(n<100);total+=n;
  if(!flag){assert(c.k==0x82&&c.pc==0x8000&&c.i==i&&nwrite==0&&c.sp==0x1ff);skip++;}
  else {assert(c.k==0x80&&c.pc==0x88d4&&c.i&&ram[0x136]==0&&nwrite==3&&writes[0]==0x420000&&writes[1]==0x420c00&&writes[2]==0x2140ff);assert(ram[0]==0xfd&&ram[1]==0x9e&&ram[2]==0x9a);upload++;}
 }
 printf("skip=%u upload_entry=%u instructions=%u\n",skip,upload,total);return 0;
}
