#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_receipt_tick.h"

static uint8_t rom[0x100000], ref[0x20000], ref_save[0x3000], native_save[0x3000];
extern uint8_t g_ram[0x20000];
#define native g_ram
void TestPaletteConfigure(const uint8_t *rom, uint8_t *sram);
bool ZeldaAstConfigureReceiptUpdate(const uint8_t *rom, size_t size);
bool ZeldaAstRunReceiptUpdate(int k, bool (*receive_heart)(void), bool (*boss_exit)(void));
static bool apu_busy;
static unsigned ref_apu_reads;
extern unsigned saves, apu_reads;
uint8_t zelda_read_apui00(void) { apu_reads++; return apu_busy; }
static Snes bus;


void HookedFunctionRts(int is_long) { (void)is_long; abort(); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  unsigned bank=a>>16, addr=a&0xffff;
  if (bank==0x7e || bank==0x7f) return ref[a&0x1ffff];
  if (bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) return ref_save[(bank-0x10)*0x1000+addr-0x5000];
  if ((bank&0x7f)<0x40 && addr<0x2000) return ref[addr];
  if ((bank&0x7f)<0x40 && addr==0x2140) {ref_apu_reads++;return apu_busy;}
  if (addr>=0x8000 && (bank&0x7f)<32) return rom[(bank&31)*0x8000+addr-0x8000];
  fprintf(stderr,"unmapped read %06x\n",a); abort();
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  unsigned bank=a>>16, addr=a&0xffff;
  if (bank==0x7e || bank==0x7f) {ref[a&0x1ffff]=v;return;}
  if (bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) {ref_save[(bank-0x10)*0x1000+addr-0x5000]=v;return;}
  if ((bank&0x7f)<0x40 && addr<0x2000) {ref[addr]=v;return;}
  fprintf(stderr,"unmapped write %06x\n",a);abort();
}
static unsigned execute(unsigned k, unsigned *steps) {
  Cpu c={0};c.mem=&bus;c.k=c.db=0x88;c.pc=0xc20d;c.x=k;c.mf=c.xf=true;c.sp=0x1fd;
  ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
  unsigned low=c.sp;
  for(unsigned i=0;i<300000;i++) {
    if(c.k==0x88 && c.pc==0x8000) {assert(c.sp==0x1ff);return low;}
    cpu_runOpcode(&c);if(c.sp<low)low=c.sp;(*steps)++;
  }
  fprintf(stderr,"unexpected exit %02x:%04x\n",c.k,c.pc);abort();
}
static bool check(unsigned low, unsigned item, unsigned method, unsigned slot, unsigned scenario, unsigned tick) {
  if (!memcmp(ref,native,low+1) && !memcmp(ref+0x200,native+0x200,sizeof ref-0x200) && !memcmp(ref_save,native_save,sizeof ref_save)) return true;
  unsigned errors=0;
  for(unsigned a=0;a<sizeof ref;a++) {
    if(a>low && a<=0x1ff)continue;
    if(ref[a]!=native[a] && errors++<12)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,native[a],ref[a]);
  }
  for(unsigned a=0;a<sizeof ref_save;a++)if(ref_save[a]!=native_save[a]&&errors++<12)fprintf(stderr,"SRAM %04x native=%02x ref=%02x\n",a,native_save[a],ref_save[a]);
  fprintf(stderr,"item=%02x method=%u slot=%u scenario=%u tick=%u errors=%u\n",item,method,slot,scenario,tick,errors);
  return !errors;
}
int main(int argc,char **argv) {
  assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom&&fgetc(f)==EOF);fclose(f);
  bus.astReference=true;
  assert(ZeldaAstConfigureReceiptUpdate(rom,sizeof rom));
  TestPaletteConfigure(rom,native_save);
  unsigned sequences=0,ticks=0,steps=0,messages=0;
  for(unsigned item=0;item<80;item++)for(unsigned method=0;method<4;method++)for(unsigned k=0;k<5;k++)for(unsigned scenario=0;scenario<4;scenario++) {
    // Only sequences whose real external consumers are available in this
    // isolated build. These are test selections, never production guards.
    if(method==3&&item!=0x10&&item!=0x0f&&item!=0x26&&item!=0x20)continue;
    memset(ref,0,sizeof ref);memset(ref_save,scenario*37+item,sizeof ref_save);
    for(unsigned a=0xf000;a<0xf500;a++)ref[a]=a*17+scenario*31+item;
    ref[0x10]=7;ref[0x1b]=1;ref[0x2e4]=1;ref[0x2e9]=method;
    ref[0x40c]=scenario*2;ref[0xa0]=0x54;ref[0xf36d]=1+scenario%3;
    ref_save[0x1c]=scenario&1; ref[0xf35b]=scenario; ref[0xf354]=scenario;
    ref[0xf376]=scenario&1?7:3;ref[0xf36e]=0x98;ref[0xf36f]=0x50;
    AstLifecycleStoreWord(ref+0xf420,scenario&1?0x9801:0);ref[0xf421]=0x98;
    ref[0xc4a + k]=0x22;ref[0xc5e + k]=item;ref[0xc54 + k]=method;ref[0x3b1 + k]=45;
    ref[0xc68 + k]=item==0x13?7:0;ref[0xc7c + k]=scenario;ref[0xbf0 + k]=scenario;
    ref[0x39f + k]=scenario;ref[0x3a4 + k]=scenario%3;
    for(unsigned a=0x14000;a<0x14c00;a++)ref[a]=a*17+(a>>3)+scenario*31;
    ref[0xc22 + k]=0;ref[0xbfa + k]=0x70;ref[0xc04 + k]=0x80;
    ref[0x345]=scenario&1;
    AstLifecycleStoreWord(ref+0x22,scenario==0?0:scenario==1?0x80:scenario==2?0x100:0xffff);
    AstLifecycleStoreWord(ref+0xe2,scenario==3?0xffe0:0);
    AstLifecycleStoreWord(ref+0x90,0x820);AstLifecycleStoreWord(ref+0x92,0xa28);
    ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
    memcpy(native,ref,sizeof ref);memcpy(native_save,ref_save,sizeof ref_save);
    unsigned low=0x1fd, ref_dialogue=0, native_dialogue=0;
    for(unsigned tick=0;tick<120;tick++) {
      // Model the external dispatcher timer and a bounded dialogue pause
      // independently on each side. No copied reference outputs.
      if(ref[0x10]==0xa) { if(++ref_dialogue==4) {ref[0x10]=ref[0x10c];ref[0x11]=0;messages++;} }
      if(native[0x10]==0xa) { if(++native_dialogue==4) {native[0x10]=native[0x10c];native[0x11]=0;} }
      assert(ref_dialogue==native_dialogue);
      if(ref[0xc68 + k])ref[0xc68 + k]--;
      if(native[0xc68 + k])native[0xc68 + k]--;
      apu_busy=tick<46&&scenario&1;
      unsigned used=execute(k,&steps);if(used<low)low=used;
      assert(ZeldaAstRunReceiptUpdate(k,NULL,NULL));
      assert(ref_apu_reads==apu_reads);
      if(!check(low,item,method,k,scenario,tick))return 1;
      ticks++;
      if(!native[0xc4a + k]){sequences++;break;}
      if(tick==119){fprintf(stderr,"receipt did not finish: %02x/%u\n",item,method);return 1;}
    }
  }
  printf("week=%s sequences=%u ticks=%u saves=%u messages=%u apu_reads=%u instructions=%u\n",argv[2],sequences,ticks,saves,messages,apu_reads,steps);
}
