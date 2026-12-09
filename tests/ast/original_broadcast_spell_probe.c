// Independent original broadcast spell creation and consecutive effect calls.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/ancilla.h"
#include "src/ast_broadcast.h"
#include "src/misc.h"
#include "snes/dma.h"
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t b,uint16_t a) {
 if(b>=0x10&&b<=0x12&&a>=0x5000&&a<0x6000)return c->ram[(b-0x10)*0x1000+a-0x5000];
 return __real_cart_read(c,b,a);
}
static unsigned ReadRomWord(const uint8 *r,unsigned bank,unsigned addr) {
  const uint8 *p=r+(bank&127)*32768+(addr&32767);return p[0]|p[1]<<8;
}
static unsigned long long steps;
static unsigned Run(Snes *sn,unsigned bank,unsigned addr,unsigned a,unsigned x,unsigned flags) {
  Cpu *c=sn->cpu;c->k=c->db=bank;c->pc=addr;c->dp=0;c->e=false;c->sp=0x1fd;
  cpu_setFlags(c,flags);c->a=a;c->x=x;c->y=0;WORD(sn->ram[0x1fe])=0x7fff;
  unsigned n=0,low=c->sp;
  while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++n<2000000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
  }
  steps+=n;return low;
}
static void Equal(Snes *sn,unsigned low,unsigned phase,unsigned frame) {
  unsigned diff=0;
  for(unsigned i=0;i<0x20000;i++) {
    if(i<16||(i>=0xbd&&i<=0xcd)||(i>low&&i<=0x1ff))continue;
    if(g_ram[i]!=sn->ram[i]&&diff++<30)fprintf(stderr,"phase=%u frame=%u %05x native=%02x ref=%02x\n",phase,frame,i,g_ram[i],sn->ram[i]);
  }
  assert(!diff);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof sn->ppu->vram));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof sn->ppu->cgram));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof sn->ppu->oam));
}
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(rs==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  AstEventTables tables;assert(AstBroadcast_ExtractEventTables(rom,rs,&tables));
  AstEventContext event = {&tables, g_zenv.sram, g_zenv.sram_size, NULL};
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned root=ReadRomWord(rom,0x80,0x8aad),directory=ReadRomWord(rom,0x8c,root+0x4d);
  unsigned table=ReadRomWord(rom,0x8c,directory+2*(week-1));
  unsigned magic=ReadRomWord(rom,0x8c,table+32+20);
  unsigned player[2]={ReadRomWord(rom,0x87,0x8041+16),ReadRomWord(rom,0x87,0x8041+18)};
  unsigned player_cases=0;
  for(unsigned spell=0;spell<2;spell++)for(unsigned f=0;f<256;f++) {
    memset(g_ram,0,sizeof ref);flag_unk1=f;link_delay_timer_spin_attack=f;step_counter_for_spin_attack=f%12;state_for_spin_attack=f;byte_7E0324=f&1;
    memcpy(ref,g_ram,sizeof ref);unsigned low=Run(sn,0x87,player[spell],0,0,0x30);
    if(spell)LinkState_UsingBombos();else LinkState_UsingEther();Equal(sn,low,0,f);player_cases++;
  }
  printf("week=%u player=%u steps=%llu\n",week,player_cases,steps);fflush(stdout);
  for(unsigned ether=0;ether<2;ether++) for(unsigned actor=0;actor<6;actor++) for(unsigned fixture=0;fixture<4;fixture++) {
    snes_reset(sn,true);sn->astReference=true;ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref);memset(g_zenv.sram,0,0x4000);
    main_module_index=fixture&1?5:7;player_is_indoors=!(fixture&1);WORD(g_ram[0x2b2])=(week-1)*2;
    link_x_coord=0x1280;link_y_coord=0x1270;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
    link_sword_type=1;link_shield_type=1;frame_counter=ether;g_ram[0xdd0]=actor?9:1;g_ram[0xe20]=(uint8[]){0,8,9,0x0d,0x41,0x55}[actor];
    Sprite_LoadAstDamageData();WORD(g_ram[0x1e54])=1;
    if(fixture&2){link_player_handler_state=4;link_item_flippers=1;}
    memcpy(ref,g_ram,sizeof ref);unsigned low=Run(sn,0x8c,magic,0,20,0x00);
    assert(AstBroadcast_NativeEvent(g_ram,5,false,&event));Equal(sn,low,1,0);
    int k=0;while(k<10&&ancilla_type[k]!=(ether?0x18:0x19))k++;assert(k<10);
    unsigned frame=0, minlow=low;
    while(ancilla_type[k]) {
      assert(++frame<500);frame_counter++;ref[0x1a]++;
      flag_unk1=ref[0xfc1]=0;
      low=Run(sn,0x87,0x8081,0,0,0x30);if(low<minlow)minlow=low;Link_ControlHandler();Equal(sn,minlow,4+ether,frame);
      Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;
      WORD(ref[0x90])=0x800;WORD(ref[0x92])=0xa20;const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof bases);
      cur_object_index=ref[0xfa0]=k;
      low=Run(sn,0x88,0x8348,ancilla_type[k],k,0x30);
      if(low<minlow)minlow=low;
      Ancilla_ExecuteOne(ancilla_type[k],k);
      Equal(sn,minlow,2+ether,frame);
    }
    assert(link_player_handler_state==((fixture&2)?4:0));printf("spell=%u actor=%u fixture=%u frames=%u\n",ether,actor,fixture,frame);
  }
  printf("total_steps=%llu\n",steps);
  snes_free(sn);free(rom);free(assets);return 0;
}
