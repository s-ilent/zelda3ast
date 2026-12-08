#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_receipt_lifecycle.h"

static uint8_t rom[0x100000], ref[0x20000], native[0x20000];
static bool apu_busy;
static Snes bus;
void HookedFunctionRts(int is_long) { (void)is_long; abort(); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  unsigned bank = a >> 16, addr = a & 0xffff;
  if (bank == 0x7e || bank == 0x7f) return ref[a & 0x1ffff];
  if ((bank & 0x7f) < 0x40 && addr < 0x2000) return ref[addr];
  if ((bank & 0x7f) < 0x40 && addr == 0x2140) return apu_busy ? 1 : 0;
  if (addr >= 0x8000 && (bank & 0x7f) < 32) return rom[(bank & 31)*0x8000 + addr-0x8000];
  fprintf(stderr,"unmapped read %06x\n", a); abort();
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  unsigned bank = a >> 16, addr = a & 0xffff;
  if (bank == 0x7e || bank == 0x7f) { ref[a & 0x1ffff] = v; return; }
  if ((bank & 0x7f) < 0x40 && addr < 0x2000) { ref[addr] = v; return; }
  fprintf(stderr,"unmapped write %06x\n", a); abort();
}
static enum AstReceiptNext run(unsigned k) {
  Cpu c = {0}; c.mem = &bus; c.k = c.db = 0x88; c.pc = 0xc20d;
  c.x = k; c.sp = 0x1ff; c.mf = c.xf = true;
  for (unsigned i=0;i<150;i++) {
    if(c.k != 0x88) {fprintf(stderr,"bank=%02x pc=%04x item=%02x timer=%02x method=%02x\n",c.k,c.pc,ref[0xc5e + k],ref[0x3b1+k],ref[0xc54+k]);abort();}
    switch (c.pc) {
      case 0xc47b: return kAstReceiptAnimate;
      case 0xc45e: return kAstReceiptShowMessageDirect;
      case 0xc456: return kAstReceiptShowMessage;
      case 0xc478: return kAstReceiptMoveY;
      case 0xc288: return kAstReceiptFinalCredit;
      case 0xc3ab: return kAstReceiptMidCredit;
      case 0xc28c: return kAstReceiptFinish;
    }
    cpu_runOpcode(&c);
  }
  fprintf(stderr,"unrecognized boundary pc=%04x\n",c.pc); abort();
}
static enum AstReceiptCompletion run_completion(unsigned k) {
  Cpu c = {0}; c.mem = &bus; c.k = c.db = 0x88; c.pc = 0xc28c;
  c.x = k; c.sp = 0x1ff; c.mf = c.xf = true;
  for (unsigned i=0;i<150;i++) {
    assert(c.k == 0x88);
    switch (c.pc) {
      case 0xc390: return kAstCompletionDone;
      case 0xc29c: return kAstCompletionHeartContainer;
      case 0xc31a: return kAstCompletionHealthSound;
      case 0xc34c: return kAstCompletionArmorPalette;
      case 0xc376: return kAstCompletionBossExit;
      case 0xc38c: return kAstCompletionSave;
    }
    cpu_runOpcode(&c);
  }
  fprintf(stderr,"unrecognized completion boundary pc=%04x\n",c.pc); abort();
}
static bool run_credit(unsigned k, unsigned *stack_low) {
  Cpu c = {0}; c.mem = &bus; c.k = c.db = 0x89; c.pc = 0xaf8e;
  c.x = k; c.sp = 0x1fc; c.mf = c.xf = true;
  unsigned low = c.sp;
  for (unsigned i=0;i<150;i++) {
    if (c.k == 0x89 && c.pc == 0x8000 && c.sp == 0x1ff) {
      *stack_low = low;
      return c.c;
    }
    cpu_runOpcode(&c); if(c.sp < low)low=c.sp;
  }
  abort();
}
int main(int argc, char **argv) {
  assert(argc == 3); FILE *f = fopen(argv[1],"rb"); assert(f && fread(rom,1,sizeof rom,f)==sizeof rom && fgetc(f)==EOF); fclose(f);
  AstReceiptLifecycle t; assert(AstReceiptLifecycle_Init(&t,rom,sizeof rom));
  AstReceiptLifecycle bad = t; assert(!AstReceiptLifecycle_Init(&bad,rom,sizeof rom-1) && !memcmp(&bad,&t,sizeof t));
  unsigned op = 8*0x8000+0x443d; uint8_t saved = rom[op]; rom[op]=0;
  assert(!AstReceiptLifecycle_Init(&bad,rom,sizeof rom) && !memcmp(&bad,&t,sizeof t)); rom[op]=saved;
  static const uint8_t timers[]={0,1,2,3,24,25,40,41,0x80,0x81,0xff};
  static const uint16_t rooms[]={0x54,0xff,0x10f,0x110,0x112,0x11f,0x64,0x00};
  unsigned counts[8]={0}, cases=0;
  for(unsigned item=0;item<80;item++) for(unsigned method=0;method<4;method++) for(unsigned k=0;k<5;k++)
  for(unsigned ti=0;ti<sizeof timers;ti++) for(unsigned scenario=0;scenario<24;scenario++) {
    memset(ref, (uint8_t)(scenario*17+item), sizeof ref);
    ref[0xc5e + k]=item; ref[0xc54+k]=method; ref[0x3b1+k]=timers[ti];
    ref[0xc68+k]=(scenario&1)?0:17; ref[0x2e4]=scenario==22?2:1;
    static const uint8_t subs[]={0,0,0,0,0,0,0,0,9,0x2b,2,5};
    ref[0x11]=subs[scenario%12]; ref[0x1b]=scenario%3!=0;
    ref[0xa0]=rooms[scenario%8]; ref[0xa1]=rooms[scenario%8]>>8;
    ref[0xf36d]=scenario%4; ref[0xf376]=scenario%2?7:3;
    ref[0xc22+k]=scenario%2?0:0xf8; ref[0x345]=scenario&1;
    apu_busy=scenario&1;
    memcpy(native,ref,sizeof ref);
    enum AstReceiptNext want=run(k), got=AstReceiptAdvance(&t,native,k,apu_busy);
    if(want!=got||memcmp(native,ref,sizeof ref)) {
      fprintf(stderr,"week=%s item=%02x method=%u slot=%u timer=%02x scenario=%u want=%d got=%d\n",argv[2],item,method,k,timers[ti],scenario,want,got);
      for(unsigned a=0,n=0;a<sizeof ref&&n<12;a++)if(native[a]!=ref[a]) {fprintf(stderr,"%05x %02x != %02x\n",a,native[a],ref[a]);n++;}
      return 1;
    }
    counts[got]++;cases++;
  }
  for(unsigned a=1;a<8;a++)assert(counts[a]);
  unsigned completion[7]={0}, completed=0;
  static const uint8_t capacities[]={0,8,24,0x98,0xa0,0xa8,0xff};
  for(unsigned item=0;item<80;item++) for(unsigned method=0;method<4;method++) for(unsigned k=0;k<5;k++)
  for(unsigned cap=0;cap<sizeof capacities;cap++) for(unsigned scenario=0;scenario<16;scenario++) {
    memset(ref, (uint8_t)(scenario*17+item), sizeof ref);
    ref[0xc5e + k]=item; ref[0xc54+k]=method; ref[0xc4a+k]=0x22;
    ref[0xf420]=scenario&1; ref[0xf421]=(scenario&2)?capacities[cap]:0;
    ref[0xf36e]=capacities[cap]; ref[0xf36f]=scenario*17;
    ref[0xf36d]=scenario%4; ref[0x2e4]=1;
    memcpy(native,ref,sizeof ref);
    enum AstReceiptCompletion want=run_completion(k),got=AstReceiptComplete(native,k);
    if(want!=got||memcmp(native,ref,sizeof ref)) {
      fprintf(stderr,"completion week=%s item=%02x method=%u slot=%u cap=%02x scenario=%u want=%d got=%d\n",argv[2],item,method,k,capacities[cap],scenario,want,got);
      for(unsigned a=0,n=0;a<sizeof ref&&n<12;a++)if(native[a]!=ref[a]) {fprintf(stderr,"%05x %02x != %02x\n",a,native[a],ref[a]);n++;}
      return 1;
    }
    completion[got]++;completed++;
  }
  for(unsigned a=1;a<7;a++)assert(completion[a]);
  printf("week=%s completion=%u done=%u heart=%u sound=%u armor=%u boss=%u save=%u\n",argv[2],completed,completion[1],completion[2],completion[3],completion[4],completion[5],completion[6]);
  unsigned credits=0, credited=0;
  static const uint32_t goals[]={0,1,0xfffe,0xffff,0xfffffe,0xffffff,0xfffffffe,0xffffffff};
  for(unsigned item=0;item<80;item++) for(unsigned k=0;k<5;k++) for(unsigned g=0;g<sizeof goals/sizeof goals[0];g++) {
    memset(ref, item*3+g, sizeof ref);
    ref[0xc5e + k]=item;
    AstLifecycleStoreWord(ref+0xf360,goals[g]); AstLifecycleStoreWord(ref+0xf362,goals[g]>>16);
    ref[0x1fd]=0xff;ref[0x1fe]=0x7f;ref[0x1ff]=0x89;
    memcpy(native,ref,sizeof ref);
    unsigned low; bool want=run_credit(k,&low), got=AstReceiptCredit(&t,native,k);
    // Exclude only the actually used reference call stack, without copying it.
    if(want!=got||memcmp(native,ref,low+1)||memcmp(native+0x1fd,ref+0x1fd,sizeof ref-0x1fd)) {
      fprintf(stderr,"credit week=%s item=%02x slot=%u goal=%08x want=%d got=%d\n",argv[2],item,k,goals[g],want,got);
      return 1;
    }
    credits++;credited+=got;
  }
  printf("week=%s credit=%u credited=%u\n",argv[2],credits,credited);
  memcpy(native,ref,sizeof ref);assert(AstReceiptAdvance(&t,native,5,false)==kAstReceiptInvalid&&!memcmp(native,ref,sizeof ref));
  native[0xc5e]=ref[0xc5e]=80;assert(AstReceiptAdvance(&t,native,0,false)==kAstReceiptInvalid&&!memcmp(native,ref,sizeof ref));
  printf("week=%s cases=%u animate=%u message=%u move=%u final_credit=%u mid_credit=%u finish=%u direct=%u\n",argv[2],cases,counts[1],counts[2],counts[3],counts[4],counts[5],counts[6],counts[7]);
}
