#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_receipt_render.h"

static uint8_t rom[0x100000], ref[0x20000], native[0x20000];
static Snes bus;
void HookedFunctionRts(int is_long) { (void)is_long; abort(); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  unsigned bank=a>>16, addr=a&0xffff;
  if (bank==0x7e || bank==0x7f) return ref[a&0x1ffff];
  if ((bank&0x7f)<0x40 && addr<0x2000) return ref[addr];
  if (addr>=0x8000 && (bank&0x7f)<32) return rom[(bank&31)*0x8000+addr-0x8000];
  fprintf(stderr,"unmapped read %06x\n",a); abort();
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  unsigned bank=a>>16, addr=a&0xffff;
  if (bank==0x7e || bank==0x7f) {ref[a&0x1ffff]=v;return;}
  if ((bank&0x7f)<0x40 && addr<0x2000) {ref[addr]=v;return;}
  fprintf(stderr,"unmapped write %06x\n",a);abort();
}
static Cpu start(unsigned pc,unsigned k,bool rts) {
  Cpu c={0};c.mem=&bus;c.k=c.db=0x88;c.pc=pc;c.x=k;c.mf=c.xf=true;c.sp=rts?0x1fd:0x1ff;
  if(rts) {ref[0x1fe]=0xff;ref[0x1ff]=0x7f;}
  memcpy(native,ref,sizeof ref);return c;
}
static unsigned run(Cpu *c,unsigned end,unsigned alternative,unsigned *steps) {
  unsigned low=c->sp;
  for(unsigned i=0;i<1000;i++) {
    if(c->k==0x88 && (c->pc==end || c->pc==alternative)) return low;
    cpu_runOpcode(c);if(c->sp<low)low=c->sp;(*steps)++;
  }
  fprintf(stderr,"unexpected exit %02x:%04x\n",c->k,c->pc);abort();
}
static void compare(unsigned low,const char *stage,unsigned item,unsigned scenario) {
  if (!memcmp(ref,native,low+1) && !memcmp(ref+0x200,native+0x200,sizeof ref-0x200)) return;
  unsigned errors=0;
  for(unsigned a=0;a<sizeof ref;a++) {
    if(a>low && a<=0x1ff)continue;
    if(ref[a]!=native[a]) {
      if(errors++<8)fprintf(stderr,"%s item=%02x scenario=%u %05x native=%02x ref=%02x\n",stage,item,scenario,a,native[a],ref[a]);
    }
  }
  assert(!errors);
}
int main(int argc,char **argv) {
  assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom&&fgetc(f)==EOF);fclose(f);
  bus.astReference=true;
  AstReceiptRender t;assert(AstReceiptRender_Init(&t,rom,sizeof rom));
  AstReceiptRender bad=t;assert(!AstReceiptRender_Init(&bad,rom,sizeof rom-1)&&!memcmp(&bad,&t,sizeof t));
  unsigned op=8*0x8000+0x44d3;uint8_t saved=rom[op];rom[op]=0;
  assert(!AstReceiptRender_Init(&bad,rom,sizeof rom)&&!memcmp(&bad,&t,sizeof t));rom[op]=saved;
  unsigned draw=0,msg=0,move=0,coin=0,steps=0;
  static const uint16_t coords[]={0,1,0xef,0xf0,0xf7,0xf8,0xff,0x100,0xffff,0xfff8,0x7fff,0x8000};
  for(unsigned item=0;item<80;item++)for(unsigned k=0;k<5;k++)for(unsigned floor=0;floor<4;floor++)
  for(unsigned x=0;x<sizeof coords/sizeof coords[0];x++)for(unsigned y=0;y<sizeof coords/sizeof coords[0];y++) {
    memset(ref,item+x+y,sizeof ref);ref[0xc5e + k]=item;ref[0xc7c + k]=floor;ref[0xbf0 + k]=x*17;
    unsigned scrollx=0xfff0+floor*16,scrolly=0x12ff + k*31;
    AstRenderStore(ref+0x11e,scrollx);AstRenderStore(ref+0x122,scrolly);
    unsigned px=coords[x]+scrollx,py=coords[y]+scrolly;
    ref[0xc04 + k]=px;ref[0xc18 + k]=px>>8;ref[0xbfa + k]=py;ref[0xc0e + k]=py>>8;
    unsigned slot=(item+x+y+k)%127;
    AstRenderStore(ref+0x90,0x800+4*slot);AstRenderStore(ref+0x92,0xa20+slot);
    Cpu c=start(0xc4b0,k,true);unsigned low=run(&c,0x8000,0x8000,&steps);assert(c.sp==0x1ff);
    assert(AstReceiptDraw(&t,native,k));compare(low,"draw",item,x*12+y);draw++;
  }
  static const uint16_t messages[]={0x39,0x137,0x3a,0x97,0x53,0xffff,0xd1,0,0x165,0x166};
  for(unsigned i=0;i<sizeof messages/sizeof messages[0];i++)for(unsigned p=0;p<9;p++)
  for(unsigned module=0;module<256;module++)for(unsigned direct=0;direct<2;direct++)for(unsigned flag=0;flag<3;flag++) {
    memset(ref,i+p+module,sizeof ref);AstRenderStore(ref+0x1cf0,messages[i]);ref[0x40c]=p*2;
    AstRenderStore(ref+0x1e88,flag==2?0x100:flag);ref[0x10]=module;
    Cpu c=start(direct?0xc45e:0xc456,4,false);unsigned low=run(&c,0xc47b,0xc47b,&steps);assert(c.sp==0x1ff);
    assert(AstReceiptOpenMessage(&t,native,direct));compare(low,"message",messages[i],module);msg++;
  }
  static const uint16_t pos[]={0,1,0xff,0x100,0xffff,0x8000};
  for(unsigned k=0;k<5;k++)for(unsigned v=0;v<256;v++)for(unsigned s=0;s<16;s++)for(unsigned p=0;p<6;p++) {
    memset(ref,v+s,sizeof ref);ref[0xc22 + k]=v;ref[0xc36 + k]=s*17;ref[0xbfa + k]=pos[p];ref[0xc0e + k]=pos[p]>>8;
    Cpu c=start(0x90a5,k,true);unsigned low=run(&c,0x8000,0x8000,&steps);assert(c.sp==0x1ff);
    assert(AstReceiptMoveY(native,k));compare(low,"move",v,s);move++;
  }
  for(unsigned item=0;item<80;item++)for(unsigned k=0;k<5;k++)for(unsigned frame=0;frame<3;frame++)for(unsigned timer=0;timer<256;timer++) {
    memset(ref,item+timer,sizeof ref);ref[0xc5e + k]=item;ref[0x3a4 + k]=frame;ref[0x39f + k]=timer;
    Cpu c=start(0xc47b,k,false);unsigned low=run(&c,0xc4b0,0xc4ab,&steps);
    int want=c.pc==0xc4ab ? c.a&255 : -1;
    int got=AstReceiptCoinFrame(&t,native,k);assert(want==got);compare(low,"coin",item,timer);coin++;
  }
  memcpy(native,ref,sizeof ref);native[0xc5e]=ref[0xc5e]=80;
  assert(!AstReceiptDraw(&t,native,0)&&AstReceiptCoinFrame(&t,native,0)==-2&&!memcmp(ref,native,sizeof ref));
  assert(!AstReceiptMoveY(native,5)&&!memcmp(ref,native,sizeof ref));
  AstRenderStore(native+0x1cf0,0x39);native[0x40c]=18;memcpy(ref,native,sizeof ref);
  assert(!AstReceiptOpenMessage(&t,native,false)&&!memcmp(ref,native,sizeof ref));
  printf("week=%s draw=%u messages=%u motion=%u coin=%u instructions=%u\n",argv[2],draw,msg,move,coin,steps);
}
