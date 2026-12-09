#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"

// Original active heart-container operation, including contact and receipt.
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,receipts=0,instructions=0,prep=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<128;f++) {
    memset(g_ram,0,sizeof ref);
    sprite_type[k]=0xea;sprite_state[k]=9;SpritePrep_LoadProperties(k);
    player_is_indoors=(f>>1)&1; main_module_index=player_is_indoors?3:5;
    dungeon_room_index=dungeon_room_index2=0x54;overworld_screen_index=0x20;
    cur_palace_index_x2=2;WORD(g_ram[0x2b2])=(week-1)*2;
    g_ram[0xf36e]=0x98;g_ram[0xf36f]=0x70;g_ram[0xf370]=64;
    link_sword_type=1;hud_cur_item=0;link_item_bow=1;
    BG2HOFS_copy2=(f&4)?0x1300:0x1200;BG2VOFS_copy2=0x1200;
    Sprite_SetX(k,BG2HOFS_copy2+0x80);Sprite_SetY(k,0x1240);
    link_x_coord=Sprite_GetX(k)+(f&1?0:0x50);link_y_coord=0x1240;
    sprite_G[k]=(f>>3)&1;sprite_A[k]=(f>>4)&1;
    sprite_z[k]=(f&32)?8:0;sprite_z_vel[k]=(f&32)?-4:0;
    link_auxiliary_state=(f>>6)&1; sprite_obj_prio[k]=0x20;
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    g_ram[0x1fe]=0xff;g_ram[0x1ff]=0x7f;memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
    unsigned n=0,low=c->sp;
    while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    SpriteActive_Main(k);
    unsigned diffs=0;
    for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&!(a>=0xc8&&a<=0xcd)&&g_ram[a]!=ref[a]){
      if(diffs++<20)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);
    }
    if(diffs){fprintf(stderr,"week=%u slot=%u fixture=%u diffs=%u\n",week,k,f,diffs);return 1;}
    cases++;receipts+=!sprite_state[k];instructions+=n;
  }
  // Exercise original preparation through the ordinary sprite initializer.
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    memset(g_ram,0,sizeof ref);
    sprite_type[k]=0xea;sprite_state[k]=8;player_is_indoors=(f>>3)&1;
    dungeon_room_index=dungeon_room_index2=(f&1)?0x6b:0x54;
    overworld_screen_index=(uint8[]){0x0f,0x3b,0x20,0x6b}[f&3];
    WORD(g_ram[0x2b2])=(f>>6)*2;
    g_ram[0x1e0a]=(f>>5)&1;
    g_ram[0xf280+BYTE(overworld_screen_index)]=(f&4?0x20:0)|(f&16?0x40:0);
    dung_savegame_state_bits=f&4?0x2000:0;dung_savegame_state_bits|=f&16?0x4000:0;
    Sprite_SetX(k,0x1200+((f&32)?0x100:0));
    g_ram[0x1fe]=0xff;g_ram[0x1ff]=0x7f;memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x8667;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x34);c->a=c->y=0;c->x=k;
    unsigned n=0,low=c->sp;
    while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<10000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    assert(Sprite_TryInitializeAst(k));
    for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){fprintf(stderr,"prep slot=%u f=%u WRAM %05x native=%02x ref=%02x\n",k,f,a,g_ram[a],ref[a]);return 1;}
    prep++;instructions+=n;
  }
  printf("week=%u cases=%u receipts=%u prep=%u instructions=%u\n",week,cases,receipts,prep,instructions);snes_free(sn);return 0;
}
