#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ancilla.h"
#include "src/ast_receipt_tick.h"
#include "src/hud.h"

static uint8_t ref[0x20000];
#define native g_ram
static Snes *sn;
static bool apu_busy;
static unsigned ref_apu_reads, apu_reads, saves;
uint8_t __wrap_zelda_read_apui00(void) { apu_reads++; return apu_busy; }
uint8_t __real_snes_cpuRead(Snes *, uint32_t);
uint8_t __wrap_snes_cpuRead(Snes *s, uint32_t a) {
  if (((a>>16)&0x7f)<0x40 && (a&0xffff)==0x2140) {ref_apu_reads++;return apu_busy;}
  return __real_snes_cpuRead(s,a);
}
uint8_t __real_cart_read(Cart *,uint8_t,uint16_t);
void __real_cart_write(Cart *,uint8_t,uint16_t,uint8_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t bank,uint16_t addr) {
  if(bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000)
    return c->ram[(bank-0x10)*0x1000+addr-0x5000];
  return __real_cart_read(c,bank,addr);
}
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t value) {
  if(bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) {
    c->ram[(bank-0x10)*0x1000+addr-0x5000]=value;
    return;
  }
  __real_cart_write(c,bank,addr,value);
}
void __real_ZeldaAstCommitWorkingSave(void);
void __wrap_ZeldaAstCommitWorkingSave(void) { saves++; __real_ZeldaAstCommitWorkingSave(); }

static unsigned execute(unsigned k, unsigned *steps) {
  Cpu *c=sn->cpu;c->k=c->db=0x88;c->pc=0xc20d;c->dp=0;c->e=false;c->x=k;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;
  ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
  unsigned low=c->sp;
  for(unsigned i=0;i<500000;i++) {
    if(c->k==0x88 && c->pc==0x8000) {assert(c->sp==0x1ff);return low;}
    cpu_runOpcode(c);if(c->sp<low)low=c->sp;(*steps)++;
  }
  fprintf(stderr,"unexpected exit %02x:%04x\n",c->k,c->pc);abort();
}
static bool check(unsigned low, unsigned item, unsigned method, unsigned slot, unsigned scenario, unsigned tick, bool nested) {
  // Nested receipt runs the original receive-item caller and decompressor.
  // Retain that caller's first 16 DP bytes and $C8-CD exclusions only
  // after nested acquisition. Ordinary tick checks all non-stack bytes.
  unsigned errors=0;
  if (memcmp(ref,native,low+1) || memcmp(ref+0x200,native+0x200,sizeof ref-0x200))
    for(unsigned a=0;a<sizeof ref;a++) {
      if(a>low && a<=0x1ff)continue;
      if(nested && (a<16 || (a>=0xc8 && a<=0xcd)))continue;
      if(ref[a]!=native[a] && errors++<12)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,native[a],ref[a]);
    }
  if(memcmp(sn->cart->ram,g_zenv.sram,0x4000))
    for(unsigned a=0;a<0x4000;a++)if(sn->cart->ram[a]!=g_zenv.sram[a]&&errors++<12)fprintf(stderr,"SRAM %04x native=%02x ref=%02x\n",a,g_zenv.sram[a],sn->cart->ram[a]);
  if(errors)fprintf(stderr,"item=%02x method=%u slot=%u scenario=%u tick=%u nested=%u errors=%u\n",item,method,slot,scenario,tick,nested,errors);
  return !errors;
}
int main(int argc,char **argv) {
  assert(argc==4 || (argc==5 && !strcmp(argv[4],"boss")));bool boss=argc==5;unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned sequences=0,ticks=0,steps=0,messages=0,nested_sequences=0,nested_ticks=0;
  for(unsigned item=0;item<80;item++)for(unsigned method=0;method<4;method++)for(unsigned k=0;k<5;k++)for(unsigned scenario=0;scenario<5;scenario++) {
    bool nested=scenario==4;
    // Keep the established ordinary/nested suite unchanged; separate boss
    // contexts use original destination records and both palace operations.
    if (boss) {
      if (nested || method!=3 || item==0x10 || item==0x0f || item==0x26 || item==0x20 || item==0x17) continue;
    } else if(nested ? item!=0x17 : (method==3&&item!=0x10&&item!=0x0f&&item!=0x26&&item!=0x20))continue;
    memset(ref,0,sizeof ref);memset(sn->cart->ram,scenario*37+item,0x4000);
    for(unsigned a=0xf000;a<0xf500;a++)ref[a]=a*17+scenario*31+item;
    ref[0x10]=3;ref[0x1b]=1;ref[0x2e4]=1;ref[0x2e9]=method;
    ref[0x40c]=(scenario%4)*2;ref[0xa0]=0x54;ref[0xf36d]=nested?0:1+scenario%3;
    sn->cart->ram[0x1c]=scenario&1; ref[0xf35b]=scenario%4; ref[0xf354]=scenario%4;
    ref[0xf376]=scenario&1?7:3;ref[0xf36e]=0x98;ref[0xf36f]=0x50;
    AstLifecycleStoreWord(ref+0xf420,scenario&1?0x9801:0);ref[0xf421]=0x98;
    ref[0xc4a + k]=0x22;ref[0xc5e + k]=item;ref[0xc54 + k]=method;ref[0x3b1 + k]=45;
    ref[0xc68 + k]=item==0x13?7:0;ref[0xc7c + k]=scenario%4;ref[0xbf0 + k]=scenario%4;
    ref[0x39f + k]=scenario;ref[0x3a4 + k]=scenario%3;
    for(unsigned a=0x14000;a<0x14c00;a++)ref[a]=a*17+(a>>3)+scenario*31;
    ref[0xc22 + k]=0;ref[0xbfa + k]=0x70;ref[0xc04 + k]=0x80;
    ref[0x345]=scenario&1;
    AstLifecycleStoreWord(ref+0x22,scenario==0?0:scenario==1?0x80:scenario==2?0x100:0xffff);
    AstLifecycleStoreWord(ref+0xe2,scenario==3?0xffe0:0);
    AstLifecycleStoreWord(ref+0x90,0x820);AstLifecycleStoreWord(ref+0x92,0xa28);
    ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
    if(boss) {
      const uint8 *op=rom+0x6165;
      const uint8 *from=rom+(op[9]|op[10]<<8)-0x8000;
      ref[0x40c]=scenario&1?8:2;ref[0xa0]=from[2*(week-1)+(scenario>>1)];
      AstLifecycleStoreWord(ref+0x2b2,(week-1)*2);
      AstLifecycleStoreWord(ref+0x1000,(scenario>>1)*48);
    }
    if(nested) {
      memset(ref+0xf340,0,20);ref[0xf340]=1;ref[0xf349]=1;
      memset(ref+0xf354,0,12);ref[0xf359]=1;
      memset(ref+0xf3f5,0,12);AstLifecycleStoreWord(ref+0x2b2,(week-1)*2);
      ref[0xf370]=64;memset(ref+0xf360,0,6);
      AstLifecycleStoreWord(ref+0xf420,0);
      ref[0x202]=1;ref[0x4cb]=0;ref[0x4cd]=0;ref[0x4cf]=0;ref[0x4d1]=0;
    }
    memcpy(native,ref,sizeof ref);memcpy(g_zenv.sram,sn->cart->ram,0x4000);
    unsigned low=0x1fd, ref_dialogue=0, native_dialogue=0;
    unsigned slot=k;
    for(unsigned tick=0;tick<240;tick++) {
      // Model the external dispatcher timer and a bounded dialogue pause
      // independently on each side. No copied reference outputs.
      if(ref[0x10]==0xa) { if(++ref_dialogue%4==0) {ref[0x10]=ref[0x10c];ref[0x11]=0;messages++;} }
      if(native[0x10]==0xa) { if(++native_dialogue%4==0) {native[0x10]=native[0x10c];native[0x11]=0;} }
      assert(ref_dialogue==native_dialogue);
      if(!ref[0x11]&&ref[0xc68 + slot])ref[0xc68 + slot]--;
      if(!native[0x11]&&native[0xc68 + slot])native[0xc68 + slot]--;
      apu_busy=tick<46&&scenario&1;
      unsigned used=execute(slot,&steps);if(used<low)low=used;
      assert(ZeldaAstRunReceiptUpdate(slot));
      assert(ref_apu_reads==apu_reads);
      bool nested_called=nested && (slot!=k || !native[0xc4a + k]);
      if(!check(low,item,method,slot,scenario,tick,nested_called))return 1;
      if(nested)nested_ticks++;else ticks++;
      if(!native[0xc4a + slot]){
        unsigned next=5;
        for(unsigned j=0;j<5;j++)if(native[0xc4a + j]==0x22){assert(next==5);next=j;}
        if(next==5){if(nested){assert(native[0xf36e]==0xa0);nested_sequences++;}else sequences++;break;}
        assert(nested && slot==k && native[0xc5e + next]==0x26);slot=next;
      }
      if(tick==239){fprintf(stderr,"receipt did not finish: %02x/%u\n",item,method);return 1;}
    }
  }
  printf("week=%u sequences=%u ticks=%u nested=%u nested_ticks=%u saves=%u messages=%u apu_reads=%u instructions=%u\n",week,sequences,ticks,nested_sequences,nested_ticks,saves,messages,apu_reads,steps);
  snes_free(sn);return 0;
}
