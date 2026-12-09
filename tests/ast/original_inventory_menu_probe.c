#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/hud.h"

// The ordinary inventory interaction stage. These are synthetic valid menu
// states, not an assertion that Start/open/close is integrated in gameplay.
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1 && week<=4 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  static const uint8 counts[]={5,3,2,2,4,2,2,3,2,3,2,2,2,2,10};
  unsigned cases=0,moved=0,closed=0,bottles=0,submenus=0,steps_total=0;
  for(unsigned slot=1;slot<=15;slot++)for(unsigned fixture=0;fixture<48;fixture++)for(unsigned input=0;input<16;input++)for(unsigned held=0;held<2;held++){
    memset(g_ram,0,sizeof(ref_ram));
    // Preserve arbitrary existing tilemap contents outside the redraw region.
    for(unsigned i=0;i<0x800;i++){g_ram[0x1000+i]=i*17+fixture;g_ram[0xc980+i]=i*29+slot;}
    overworld_map_state=4;hud_cur_item=slot;
    for(unsigned j=0;j<15;j++) {
      bool own=j+1==slot || (fixture>=1 && (fixture==1 || ((fixture*40503u+j*12347u)>>(j%7))&1));
      if(own)g_ram[0xf340+j]=1+(fixture+j)%(counts[j]-1);
    }
    // All legitimate bottle selection/content values, independent of sword.
    if(g_ram[0xf34e]){g_ram[0xf34e]=1+fixture%4;g_ram[0xf35b+g_ram[0xf34e]]=1+fixture%9;}
    g_ram[0xf342]=g_ram[0xf342]?1+fixture:0;
    g_ram[0xf359]=fixture%6==5?255:fixture%5;
    timer_for_flashing_circle=fixture*7; BYTE(hud_tmp1)=held?8:0;
    filtered_joypad_H=0; joypad1H_last=held?8:0;
    if(input<12){filtered_joypad_H=(uint8[]){0,1,2,4,8,3,5,9,6,10,12,15}[input];joypad1H_last|=filtered_joypad_H;}
    else if(input==12)filtered_joypad_H=kJoypadH_Start;
    else if(input==13)filtered_joypad_L=kJoypadL_L;
    else if(input==14)filtered_joypad_L=kJoypadL_R;
    else { filtered_joypad_H=kJoypadH_Start; filtered_joypad_L=kJoypadL_L; }
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x8a;c->pc=0xc795-(week>=3?2:0);c->dp=0;c->e=false;c->sp=0x1ff;
    cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;
    while(!(c->k==0x8a && c->sp==0x1ff && snes_read(sn,0x8a0000|c->pc)==0x60)){
      assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    Hud_NormalMenu();
    unsigned diffs=0;
    if(memcmp(g_ram+16,ref_ram+16,minsp+1-16)||memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
      for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]){
        if(diffs++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);
      }
    if(diffs){fprintf(stderr,"week=%u slot=%u fixture=%u input=%u held=%u diffs=%u\n",week,slot,fixture,input,held,diffs);return 1;}
    cases++;steps_total+=steps;moved+=hud_cur_item!=slot;closed+=overworld_map_state==5;
    bottles+=overworld_map_state==7;submenus+=overworld_map_state==13;
  }
  printf("week=%u cases=%u moved=%u closed=%u bottles=%u submenus=%u instructions=%u\n",week,cases,moved,closed,bottles,submenus,steps_total);snes_free(sn);return 0;
}
