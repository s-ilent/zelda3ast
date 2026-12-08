#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/hud.h"
#include "src/nmi.h"

// Compare ordinary inventory lifecycle operations. Stage 4 also has its own
// exhaustive existing gate. All fixtures use independently seeded states.
static unsigned steps_total,calls;
static unsigned week;
static Snes *sn;
static uint8 ref_ram[0x20000];
static void Check(unsigned stage, void (*native)(void)) {
  static const unsigned entries[]={0xc595,0xc626,0xc6da,0xc6ef,0xc795,0xc83c,0xc84d,0xc88e,0xc895,0xc91f,0xc972,0xcba1,0xcbea};
  assert(stage<sizeof(entries)/sizeof(entries[0]) && entries[stage]);
  assert(overworld_map_state==stage && ref_ram[0x200]==stage);
  memset(g_ram+0x180,0,0x80);memset(ref_ram+0x180,0,0x80);
  Cpu *c=sn->cpu;c->k=c->db=0x8a;c->pc=(native==Hud_Module_Run?0xbc1c:entries[stage])-(week>=3?2:0);c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned steps=0,minsp=c->sp;
  while(!(c->k==0x8a && c->sp==0x1ff && snes_read(sn,0x8a0000|c->pc)==0x60)) {
    assert(++steps<20000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
  }
  native();
  unsigned diffs=0;
  if(memcmp(g_ram+16,ref_ram+16,minsp+1-16)||memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
    for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]) {
      if(diffs++<100)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
    }
  if(diffs){fprintf(stderr,"week=%u stage=%u call=%u diffs=%u\n",week,stage,calls,diffs);exit(1);}
  calls++;steps_total+=steps;
}
static void Seed(unsigned fixture) {
  memset(g_ram,0,sizeof(ref_ram));
  for(unsigned i=0;i<0x800;i++){g_ram[0x1000+i]=i*17+fixture;g_ram[0xc980+i]=i*29+fixture;}
  for(unsigned i=0;i<398;i++)g_ram[0xc780+i]=i*7+fixture;
  g_ram[0xf36e]=24;g_ram[0xf36f]=16;g_ram[0xf370]=64;g_ram[0xf371]=2;g_ram[0xf379]=fixture%31;
  g_ram[0xf359]=fixture%5;g_ram[0xf340]=1+fixture%4;g_ram[0xf341]=1;g_ram[0xf342]=fixture%11;
  g_ram[0xf345]=1;g_ram[0xf34e]=1;g_ram[0xf35c]=1+fixture%9;
  hud_cur_item=15;BG3VOFS_copy2=0xff18;
  WORD(g_ram[0x2b2])=(fixture%4)*2;
  g_ram[0xf37b]=fixture*17;g_ram[0xf37c]=fixture*29;
  g_ram[0xf354]=fixture%3;g_ram[0xf355]=fixture%2;g_ram[0xf356]=fixture%2;g_ram[0xf357]=fixture%3;
  g_ram[0xf35a]=fixture%4;g_ram[0xf35b]=fixture%3;g_ram[0xf36d]=fixture%4;
  g_ram[0x40c]=fixture%2?0xff:(fixture%8)*2;
  WORD(g_ram[0xf366])=fixture*5321;WORD(g_ram[0xf368])=fixture*6547;WORD(g_ram[0xf36a])=fixture*2553;
  saved_module_for_menu=3;main_module_index=0x0a;submodule_index=1;
}
int main(int argc,char **argv) {
  assert(argc==4);week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned slide=0,open=0,select=0,close=0,bottle=0,draw=0,erase=0,init=0,restore=0;
  for(unsigned f=0;f<16;f++) {
    Seed(f);overworld_map_state=0;memcpy(ref_ram,g_ram,sizeof(ref_ram));Check(0,Hud_ClearTileMap);open++;
    assert(overworld_map_state==1);
    Check(1,Hud_Init);init++;
    assert(overworld_map_state==2);
    BG3VOFS_copy2=WORD(ref_ram[0xea])=0;
    do {Check(2,Hud_BringMenuDown);slide++;} while(overworld_map_state==2);
    assert(overworld_map_state==3);
    for(unsigned slot=0;slot<=15;slot++)for(unsigned empty=0;empty<2;empty++)for(unsigned press=0;press<2;press++) {
      Seed(f);overworld_map_state=3;hud_cur_item=slot;
      if(empty)memset(g_ram+0xf340,0,20);
      filtered_joypad_H=press?kJoypadH_Start:0;memcpy(ref_ram,g_ram,sizeof(ref_ram));Check(3,Hud_ChooseNextMode);select++;
      if(empty)assert(overworld_map_state==(press?5:3));else assert(overworld_map_state==4||overworld_map_state==10);
    }
    // Entire close sequence from a chosen item, including original HUD
    // refresh and return to saved native module. A rod fixture has a valid
    // independently seeded inventory value; no item execution is implied.
    for(unsigned slot=0;slot<=15;slot++) {
      Seed(f);hud_cur_item=slot;overworld_map_state=5;
      if(slot && !g_ram[0xf33f+slot])g_ram[0xf33f+slot]=1;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));Check(5,Hud_UpdateHud);close++;
      do {Check(6,Hud_CloseMenu);close++;} while(overworld_map_state==6);
      assert(!overworld_map_state && main_module_index==saved_module_for_menu && !submodule_index);
    }
  }
  // All nonempty bottle subsets, every owned selection, varied contents,
  // blink phases and input combinations; horizontal/vertical/Start/L/R.
  for(unsigned mask=1;mask<16;mask++)for(unsigned selected=1;selected<=4;selected++)if(mask&(1<<(selected-1)))for(unsigned f=0;f<9;f++) {
    Seed(f);g_ram[0xf34e]=selected;for(unsigned j=0;j<4;j++)g_ram[0xf35c+j]=(mask&(1<<j))?1+(f+j)%9:0;
    overworld_map_state=7;memcpy(ref_ram,g_ram,sizeof(ref_ram));Check(7,Hud_GotoBottleMenu);draw++;
    while(overworld_map_state==8){Check(8,Hud_InitBottleMenu);draw++;}
    while(overworld_map_state==9){Check(9,Hud_ExpandBottleMenu);draw++;}
    assert(overworld_map_state==10);
    for(unsigned input=0;input<16;input++)for(unsigned blink=0;blink<2;blink++){
      Seed(f);g_ram[0xf34e]=selected;for(unsigned j=0;j<4;j++)g_ram[0xf35c+j]=(mask&(1<<j))?1+(f+j)%9:0;
      overworld_map_state=10;timer_for_flashing_circle=blink?15:0;
      filtered_joypad_H=(uint8[]){0,1,2,4,8,3,5,9,6,10,12,15,16,0,0,16}[input];
      filtered_joypad_L=input==13?kJoypadL_L:input==14?kJoypadL_R:input==15?kJoypadL_L:0;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));Check(10,Hud_BottleMenu);bottle++;
      while(overworld_map_state==11){Check(11,Hud_EraseBottleMenu);erase++;}
      if(overworld_map_state==12){Check(12,Hud_RestoreNormalMenu);restore++;}
    }
  }
  unsigned sequences=0, dispatch=0, uploads=0;
  for(unsigned f=0;f<64;f++) {
    Seed(f);overworld_map_state=0;BG3VOFS_copy2=0;
    // Alternate ordinary and bottle startup, and an empty inventory.
    if(f%4==0) {hud_cur_item=0;memset(g_ram+0xf340,0,20);memset(g_ram+0xf35c,0,4);}
    else if(f%4==1) hud_cur_item=1;
    else if(f%4==2) hud_cur_item=15;
    else {hud_cur_item=15;g_ram[0xf34e]=4;g_ram[0xf35f]=2;}
    g_ram[0x40c]=f%3==0?0xff:(f%9)*2;
    for(unsigned j=0;j<4;j++) {unsigned addr=0xf3f5+j*3;WORD(g_ram[addr])=f*257+j*733;g_ram[addr+2]=f%3;}
    for(unsigned j=0;j<4;j++)g_ram[0x4cb+j*2]=((f+j)%10)*2;
    WORD(g_ram[0x19ec])=f&1;
    ppu_reset(g_zenv.ppu);ppu_reset(sn->ppu);memcpy(ref_ram,g_ram,sizeof(ref_ram));
    for(unsigned n=0;n<180 && main_module_index==0x0a;n++) {
      unsigned st=overworld_map_state;
      // Give normal input only at the interactive state; close after
      // choosing the bow or boomerang, or after switching bottle contents.
      uint8 input=0;
      if(st==3 && f%4==0)input=kJoypadH_Start;
      else if(st==4)input= (n<40 ? (n&1?kJoypadH_Right:0) : kJoypadH_Start);
      else if(st==10)input=(n<40 ? (n&1?kJoypadH_Down:0) : kJoypadH_Start);
      filtered_joypad_H=ref_ram[0xf4]=input;joypad1H_last=ref_ram[0xf0]=input;
      Check(st,Hud_Module_Run);dispatch++;
      if(nmi_subroutine_index==1) {
        nmi_subroutine_index=ref_ram[0x17]=0;
        Cpu *c=sn->cpu;c->k=c->db=0x80;c->pc=0x8e76;c->dp=0;c->e=false;c->sp=0x1fd;
        cpu_setFlags(c,0x30);c->a=c->x=c->y=0;ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
        unsigned steps=0;while(c->k!=0x80||c->pc!=0x8000||c->sp!=0x1ff) {assert(++steps<20000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);}
        NMI_UploadTilemap();
        assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
        assert(nmi_disable_core_updates==ref_ram[0x710]);uploads++;
        memset(ref_ram+0x180,0,0x80);memset(g_ram+0x180,0,0x80);
      }
    }
    assert(main_module_index==3 && !submodule_index && !overworld_map_state);
    sequences++;
  }
  printf("week=%u calls=%u clear=%u slide=%u choose=%u close=%u bottle_draw=%u bottle=%u erase=%u init=%u restore=%u sequences=%u dispatch=%u uploads=%u instructions=%u\n",week,calls,open,slide,select,close,draw,bottle,erase,init,restore,sequences,dispatch,uploads,steps_total);
  snes_free(sn);return 0;
}
