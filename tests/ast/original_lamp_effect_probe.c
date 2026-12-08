#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"
#include "src/player.h"
#include "src/nmi.h"
#include "src/ancilla.h"
static unsigned minsp;
static void RunTo(Snes *sn, unsigned start, unsigned end, uint8 db, uint8 flags, unsigned sp) {
  Cpu *c=sn->cpu;
  c->k=start>>16;c->pc=start;c->db=db;c->dp=0;c->e=false;c->sp=sp;
  cpu_setFlags(c,flags);c->a=c->x=c->y=0;minsp=sp;
  unsigned steps=0;
  while(c->k!=(end>>16)||c->pc!=(uint16)end||c->sp!=0x1ff) {
    assert(++steps<1000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
  }
}
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false)); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned brightness=0,flames=0;
  for(unsigned direction=0;direction<4;direction++)for(unsigned dark=0;dark<2;dark++)for(unsigned start=0;start<32;start++)for(unsigned target=0;target<32;target++) {
    memset(g_ram,0,0x20000);submodule_index=10;hdr_dungeon_dark_with_lantern=dark;
    player_is_indoors=1;link_direction_facing=direction*2;link_x_coord=0x1280;link_y_coord=0x1260;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
    COLDATA_copy0=start|0x20;COLDATA_copy1=start|0x40;COLDATA_copy2=start|0x80;
    overworld_fixed_color_plusminus=target;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    RunTo(sn,0x8290b3,0x828000,0,0x30,0x1fd);
    Module07_0A_ChangeBrightness();
    for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]){
      fprintf(stderr,"brightness week=%u direction=%u dark=%u start=%u target=%u WRAM %05x %02x %02x\n",week,direction,dark,start,target,j,g_ram[j],ref_ram[j]);return 1;
    }
    brightness++;
  }
  // Exercise the actual auxiliary-object dispatcher, including timer expiry.
  for(unsigned slot=0;slot<5;slot++)for(unsigned direction=0;direction<4;direction++)for(unsigned timer=1;timer<=23;timer++)for(unsigned paused=0;paused<2;paused++) {
    memset(g_ram,0,0x20000);player_is_indoors=1;submodule_index=paused?2:0;
    ancilla_type[slot]=0x2f;ancilla_timer[slot]=timer;ancilla_numspr[slot]=8;ancilla_dir[slot]=direction;
    ancilla_x_lo[slot]=0x80;ancilla_x_hi[slot]=0x12;ancilla_y_lo[slot]=0x60;ancilla_y_hi[slot]=0x12;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Oam_ResetRegionBases();cur_object_index=slot;
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    Cpu *c=sn->cpu;c->k=c->db=0x88;c->pc=0x8348;c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0x30);c->a=0x2f;c->x=slot;c->y=0;minsp=c->sp;unsigned steps=0;
    while(c->k!=0x88||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    Ancilla_ExecuteOne(0x2f,slot);
    for(unsigned j=16;j<sizeof(ref_ram);j++)if(!(j>minsp&&j<=0x1ff)&&g_ram[j]!=ref_ram[j]){
      fprintf(stderr,"flame week=%u slot=%u dir=%u timer=%u paused=%u WRAM %05x %02x %02x\n",week,slot,direction,timer,paused,j,g_ram[j],ref_ram[j]);return 1;
    }
    flames++;
  }
  printf("week=%u brightness=%u flame_calls=%u\n",week,brightness,flames);snes_free(sn);return 0;
}
