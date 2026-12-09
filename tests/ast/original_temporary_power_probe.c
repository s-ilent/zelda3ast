// Original temporary item and sword countdown tail ($80:8ADD–8B55),
// rental bookkeeping, payment and accepted-offer transactions. The reference
// CPU executes the actual HUD, graphics and item receipt callees.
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
// The headless PPU's $213C value is FF. This is a common explicit device
// fixture, not a claim of physical horizontal-counter timing.
static uint8 Counter(void *context) { (void)context; return 0xff; }
static bool RunRental(Snes *sn, unsigned entry, unsigned k, bool carry) {
  Cpu *c=sn->cpu;c->k=0x9f;c->db=0x80;c->pc=entry;c->dp=0;c->e=false;
  c->sp=0x1fc;cpu_setFlags(c,0x30|carry);c->a=0;c->x=k;c->y=0;
  WORD(sn->ram[0x1fd])=0x7fff;sn->ram[0x1ff]=1;
  if(c->sp<minsp)minsp=c->sp;
  unsigned n=0;
  while(c->k!=1||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++n<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
  Compare(sn);cases++;steps+=n;
  return cpu_getFlags(c)&1;
}
static void RentalPayment(Snes *sn, unsigned week) {
  unsigned start=cases, paid=0;
  static const unsigned prices[]={0,1,50,100,500,0xffff};
  static const unsigned lows[]={0,1,49,50,99,100,101,499,500,501,0xfffe,0xffff};
  static const unsigned highs[]={0,1,2,0xff,0x100,0x1234,0xff00,0xffff};
  for(unsigned i=0;i<sizeof prices/sizeof *prices;i++)
  for(unsigned j=0;j<sizeof lows/sizeof *lows;j++)
  for(unsigned h=0;h<sizeof highs/sizeof *highs;h++) {
    Seed(sn,j);WORD(g_ram[0xf360])=lows[j];WORD(g_ram[0xf362])=highs[h];
    Copy(sn);bool success=AstRental_TryPay(prices[i]);
    Cpu *c=sn->cpu;c->k=0x86;c->db=0x80;c->pc=0xf233;c->dp=0;c->e=false;
    c->sp=0x1fc;cpu_setFlags(c,0x30);c->a=prices[i]&255;c->x=0;c->y=prices[i]>>8;
    WORD(sn->ram[0x1fd])=0x7fff;sn->ram[0x1ff]=1;minsp=c->sp;
    unsigned n=0;while(c->k!=1||c->pc!=0x8000||c->sp!=0x1ff) {
      assert(++n<50000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    assert(success==!!(cpu_getFlags(c)&1));Compare(sn);cases++;steps+=n;paid+=success;
  }
  printf("week=%u rental_payments=%u accepted=%u\n",week,cases-start,paid);
}

// Same receipt-owned temporary exclusions as original_receipt_caller_probe.c;
// no extra masks for the rental code. Payment and reservation independently
// use the exact comparison above.
static void ComparePurchase(Snes *sn) {
  unsigned diffs=0;
  for(unsigned a=16;a<0x20000;a++) {
    if ((a>minsp&&a<=0x1ff)||(a>=0xc8&&a<=0xcd)) continue;
    if(g_ram[a]!=sn->ram[a]) {
      if(diffs++<24)fprintf(stderr,"purchase WRAM %05x %02x != %02x\n",a,g_ram[a],sn->ram[a]);
    }
  }
  assert(!diffs);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
static void RentalPurchase(Snes *sn,unsigned week) {
  static const unsigned shifts[]={0,0x5ae,0xcf2,0x7a6};
  unsigned shift=shifts[week-1],start=cases,accepted=0,denied=0,owned=0;
  static const unsigned rooms[]={0x64,0x74,0x7d,0x7f,0x6e,0x54};
  static const unsigned funds[]={0,99,100,101,0xffff,0x10000,0x10001,0xabcdef};
  Sprite_SetAstCounterSource(Counter,NULL);
  sn->astReference=true;
  for(unsigned kind=0;kind<4;kind++)for(unsigned room=0;room<6;room++)for(unsigned f=0;f<32;f++) {
    unsigned k=(f+room)%16,item=kind==3?0x13:kind+1;
    Seed(sn,f);dungeon_room_index=rooms[room];player_is_indoors=1;main_module_index=7;
    WORD(g_ram[0x2b2])=(week-1)*2;cur_palace_index_x2=0;
    link_x_coord=0x1000+(f&7)*16;link_y_coord=0x1200;link_health_capacity=0x50;link_health_current=0x48;
    link_sword_type=kind<3?kind+1:1;g_ram[0xf349]=(f>>3)&1;
    g_ram[0xf2d5]=(f&16)?0xf0:0;
    g_ram[0x1e70]=g_ram[0x1e71]=g_ram[0x2b9]=g_ram[0x2ba]=0;
    g_ram[0xf404]=f*2;g_ram[0xf422]=0;frame_counter=f*7;byte_7E0FA1=f*13;
    WORD(g_ram[0xf360])=funds[f%8];WORD(g_ram[0xf362])=funds[f%8]>>16;
    sprite_state[k]=9;sprite_type[k]=0xb5;sprite_A[k]=0x55;
    g_ram[0x3c4]=0;g_ram[0x2b4]=0;item_receipt_method=0;ancilla_alloc_rotate=0;
    unsigned entry=shift+(kind==3?0x9ade:0x99c1+0x54*kind);
    unsigned success_pc=shift+(kind==3?0x9b13:0x99db+0x54*kind);
    unsigned denied_pc=shift+(kind==3?0x9b24:0x99dc+0x54*kind);
    unsigned owned_pc=shift+0x9b23;
    Copy(sn);AstRentalPurchaseResult result=AstRental_Purchase(k,item);
    Cpu *c=sn->cpu;c->k=c->db=0x9f;c->pc=entry;c->dp=0;c->e=false;
    c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=0;c->x=k;c->y=0;minsp=c->sp;
    unsigned n=0;while(c->k!=0x9f||(c->pc!=success_pc&&c->pc!=denied_pc&&c->pc!=owned_pc)) {
      assert(++n<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
      while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    }
    AstRentalPurchaseResult ref=c->pc==success_pc?kAstRentalPurchased:c->pc==denied_pc?kAstRentalInsufficient:kAstRentalAlreadyOwned;
    assert(result==ref);if(result==kAstRentalPurchased){accepted++;ComparePurchase(sn);}else{denied+=result==kAstRentalInsufficient;owned+=result==kAstRentalAlreadyOwned;Compare(sn);}
    cases++;steps+=n;
  }
  assert(accepted&&denied&&owned);printf("week=%u rental_transactions=%u accepted=%u insufficient=%u owned=%u\n",week,cases-start,accepted,denied,owned);
}

static void RentalSelection(Snes *sn, unsigned week) {
  static const unsigned entries[]={0xc311,0xc8bf,0xd003,0xcab7};
  unsigned entry=entries[week-1],start=cases;
  unsigned allowed=0,claims=0,choices=0;
  Sprite_SetAstCounterSource(Counter,NULL);
  // Every possible room byte and combination of persistent shop bits.
  for(unsigned room=0;room<256;room++)for(unsigned flags=0;flags<16;flags++) {
    unsigned k=(room+flags)%16;
    Seed(sn,flags);dungeon_room_index=0x1200|room;g_ram[0xf2d5]=(flags<<4)|0xb;sprite_A[k]=0xe7;
    Copy(sn);bool yes=AstRental_CheckShovelShop(k);
    assert(yes==RunRental(sn,entry,k,flags&1));allowed+=yes;
  }
  assert(allowed==32);
  // Every selected shop and sprite slot, diverse frame/random/carry input.
  for(unsigned shop=1;shop<=4;shop++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<64;f++) {
    Seed(sn,f);sprite_A[k]=shop;frame_counter=f*7;byte_7E0FA1=f*13+k*17;
    g_ram[0x2ba]=0xba;g_ram[0x1e71]=0x71;
    Copy(sn);AstRental_ReserveShovelTreasure(k,f&1);RunRental(sn,entry+0x2a,k,f&1);
    assert(g_ram[0x2b9]<16&&g_ram[0x1e70]==g_ram[0x2b9]+1);choices|=1u<<g_ram[0x2b9];
  }
  assert(choices==0xffff);
  // Original screen lookup includes duplicates; no early positive match.
  for(unsigned screen=0;screen<256;screen++)for(unsigned selection=1;selection<=16;selection++) {
    Seed(sn,selection);overworld_screen_index=0x2000|screen;
    g_ram[0x1e70]=selection;g_ram[0x2b9]=selection-1;
    g_ram[0x1e71]=0x71;g_ram[0x2ba]=0xba;
    g_ram[0xf2d5]=selection^0x81;g_ram[0xf2d6]=0x73;
    Copy(sn);bool yes=AstRental_ClaimShovelTreasure();
    assert(yes==RunRental(sn,entry-0x51,selection-1,selection&1));claims+=yes;
  }
  assert(claims==240);
  // Both bytes of timer/flag stores and the saved sword byte are compared.
  for(unsigned f=0;f<256;f++) {
    Seed(sn,f);g_ram[0xf359]=f;g_ram[0xf423]=0x9c;
    Copy(sn);AstRental_BeginSword();RunRental(sn,entry+0x57,f&15,f&1);
  }
  printf("week=%u rental_bookkeeping=%u allowed=%u claims=%u selection_mask=%04x\n",week,cases-start,allowed,claims,choices);
}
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
  RentalSelection(sn,week);
  RentalPayment(sn,week);
  RentalPurchase(sn,week);
  snes_free(sn);return 0;
}
