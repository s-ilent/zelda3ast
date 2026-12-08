#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"

// Explicit synthetic player inventory fixtures. The original routine is run
// to its caller's return address; native never consumes reference outputs.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  if (week) {
    ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
    assert(ZeldaConfigureAstCampaign(rom, rs, week));
  } else { ZeldaInitialize(); ZeldaSetLanguage(NULL); }
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned cases=0, flames=0, steps_total=0;
  for(unsigned d=0;d<4;d++)for(unsigned owned=0;owned<2;owned++)for(unsigned m=0;m<5;m++)for(unsigned flags=0;flags<16;flags++)for(unsigned torch=0;torch<4;torch++)for(unsigned select=0;select<2;select++){
    memset(g_ram,0,sizeof(ref_ram));
    current_item_y=9;current_item_active=select?0:9;
    link_direction_facing=d*2;link_x_coord=link_y_coord=0x1280;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;player_is_indoors=1;
    main_module_index=week?3:7;tilemap_location_calc_mask=0x1ff;
    g_ram[week?0xf345:0xf34a]=owned;
    g_ram[week?0xf34a:0xf345]=!owned;
    g_ram[week?0xf370:0xf36e]=(uint8[]){0,1,4,8,128}[m];
    filtered_joypad_H=flags&1?kJoypadH_Y:0;joypad1H_last=filtered_joypad_H;
    is_standing_in_doorway=(flags>>1)&1;link_incapacitated_timer=(flags>>2)&1;
    button_mask_b_y=flags&8?0x40:0;
    if(torch) {
      memset(dung_bg2_attr_table,0xc0,0x2000);
      dungeon_room_index=0x10;
      dung_object_tilemap_pos[0]=0x104 | (torch==3?0x8000:0);
      dung_want_lights_out=torch==2;
    }
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x87;c->pc=0x9d25-(week>=3?5:0);c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0x30);c->a=c->x=c->y=0;ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x87||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    Link_HandleYItem();
    unsigned out=0;
    for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(out++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
    if(out){fprintf(stderr,"week=%u d=%u owned=%u magic=%u flags=%u torch=%u select=%u diff=%u\n",week,d,owned,m,flags,torch,select,out);return 1;}
    cases++;steps_total+=steps;
    for(unsigned i=0;i<10;i++)flames+=ancilla_type[i]==0x2f;
  }
  printf("week=%u cases=%u flames=%u steps=%u\n",week,cases,flames,steps_total);snes_free(sn);return 0;
}
