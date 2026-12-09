// Original temporary item and sword countdown tail ($80:8ADD–8B55).
// The reference CPU executes the actual HUD and graphics callees.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_broadcast.h"
#include "src/hud.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

static unsigned long long steps;
static unsigned cases, minsp;
static void Compare(Snes *sn) {
  unsigned diffs=0;
  if (memcmp(g_ram,sn->ram,minsp+1) ||
      memcmp(g_ram+0x200,sn->ram+0x200,0x1fe00))
  for (unsigned i=0;i<0x20000;i++) {
    if(i>minsp && i<=0x1ff) continue;
    if(g_ram[i]!=sn->ram[i]) {
      if(diffs++<30) fprintf(stderr,"case %u WRAM %05x %02x != %02x\n",cases,i,g_ram[i],sn->ram[i]);
    }
  }
  assert(!diffs);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
static void Tick(Snes *sn) {
  Cpu *c=sn->cpu;c->k=0x80;c->db=0x80;c->pc=0x8add;c->dp=0;c->e=false;
  c->sp=0x1fd;cpu_setFlags(c,0);c->a=c->x=c->y=0;
  WORD(sn->ram[0x1fe])=0x7fff;
  if(c->sp<minsp) minsp=c->sp;
  unsigned n=0;
  while(c->k!=0x80||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++n<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
  AstBroadcast_TickTemporaryPowers();Compare(sn);cases++;steps+=n;
}
static void Seed(Snes *sn,unsigned f) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);
  memset(g_ram,0,0x20000);memset(g_zenv.sram,0x77,0x4000);memset(sn->cart->ram,0x77,0x4000);
  for(unsigned i=0;i<16;i++)g_ram[i]=0x80+i;
  for(unsigned i=0xbd;i<=0xcd;i++)g_ram[i]=0x30+i;
  g_ram[0xf404]=0xe7;g_ram[0xf405]=0xab;g_ram[0xf349]=1;g_ram[0xf34a]=1;
  g_ram[0xf422]=f%5;g_ram[0xf423]=0x7b;link_sword_type=4;
  g_ram[0xf35a]=2;g_ram[0xf340]=1+(f&3);g_ram[0xf379]=(f>>2)&1;
  g_ram[0xf343]=f&1;g_ram[0xf35b]=1;g_ram[0xf35c]=2;
  WORD(g_ram[0x1e70])=0x1234;WORD(g_ram[0x2b9])=0xabcd;
  hud_cur_item=(f&8)?10:f%10;g_ram[0x203]=0;g_ram[0x304]=0x55;
  WORD(palette_swap_flag)=(f>>4)&1;
  minsp=0x1ff;
}
static void Copy(Snes *sn){memcpy(sn->ram,g_ram,0x20000);}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  static const unsigned ticks[]={0,1,2,3,4,0xff,0x100,36000,65535};
  unsigned item_expiries=0,sword_expiries=0,deferrals=0;
  for(unsigned a=0;a<9;a++)for(unsigned b=0;b<9;b++)for(unsigned f=0;f<32;f++){
    Seed(sn,f);WORD(g_ram[0x1e72])=ticks[a];WORD(g_ram[0x1e74])=ticks[b];
    WORD(g_ram[0x37a])=(f>>1)&3;
    Copy(sn);Tick(sn);
    item_expiries+=a==2&&!(g_ram[0xf404]&1);sword_expiries+=b==2&&g_ram[0xf422]==0;deferrals+=a==2&&WORD(g_ram[0x1e72])==2;
  }
  // Consecutive frames: the item expires once the action releases, even
  // when the sword expires on the same frame. No state is reseeded.
  for(unsigned f=0;f<32;f++){
    Seed(sn,f);WORD(g_ram[0x1e72])=2;WORD(g_ram[0x1e74])=3+f;
    Copy(sn);for(unsigned i=0;i<64;i++){
      WORD(g_ram[0x37a])=WORD(sn->ram[0x37a])=i<16;
      Tick(sn);
    }
    assert(!WORD(g_ram[0x1e72])&&!WORD(g_ram[0x1e74])&&!g_ram[0xf349]&&!g_ram[0xf422]);
  }
  // Full ten-minute countdown, including both expiry callbacks, without
  // resetting either machine after the initial rental-active fixture.
  Seed(sn,8);WORD(g_ram[0x1e72])=36000;WORD(g_ram[0x1e74])=36000;
  Copy(sn);
  for(unsigned i=0;i<36000;i++) Tick(sn);
  assert(!WORD(g_ram[0x1e72])&&!WORD(g_ram[0x1e74])&&!g_ram[0xf349]&&!g_ram[0xf422]);
  assert(link_sword_type==3&&hud_cur_item==4);
  assert(item_expiries&&sword_expiries&&deferrals);
  printf("week=%u cases=%u steps=%llu item_expiries=%u sword_expiries=%u deferrals=%u\n",week,cases,steps,item_expiries,sword_expiries,deferrals);
  snes_free(sn);return 0;
}
