#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/overworld.h"
#include "snes/dma.h"

// Original $87:9676: independently advance native and reference swimming.
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); assert(week>=1&&week<=4);
  size_t rs,as; uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(rs==0x100000&&ZeldaInstallAssetPack(assets,as));
  unsigned entry=rom[7*0x8000+0x49]|rom[7*0x8000+0x4a]<<8;
  assert(entry==(week<=2?0x9676:0x9671));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,steps_total=0,moved=0;
  const uint16 *m=GetMap16toMap8Table();const uint8 *a=GetMap8toTileAttr();unsigned tile=0;
  while(tile<4096&&(a[m[tile*4]&0x1ff]!=8||a[m[tile*4+1]&0x1ff]!=8||a[m[tile*4+2]&0x1ff]!=8||a[m[tile*4+3]&0x1ff]!=8))tile++;
  assert(tile<4096);
  for(unsigned equip=0;equip<2;equip++)for(unsigned pos=0;pos<8;pos++)for(unsigned dir=0;dir<8;dir++)for(unsigned scenario=0;scenario<4;scenario++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref_ram));memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    ZeldaSetMainModule(9);tilemap_location_calc_mask=0xfff;overworld_offset_mask_x=0x3e;overworld_offset_mask_y=0x1f0;overworld_offset_base_x=0x80;overworld_offset_base_y=0x600;
    for(unsigned i=0;i<4096;i++)overworld_tileattr[i]=tile;
    link_x_coord=0x500+(int[]){-2,-1,0,1,2,127,128,255}[pos];link_y_coord=0x600+(int[]){-2,-1,0,1,2,127,128,255}[7-pos];
    BG2HOFS_copy2=0x480;BG2VOFS_copy2=0x580;link_z_coord=0xffff;link_actual_vel_z=0xff;
    link_player_handler_state=4;link_is_in_deep_water=1;link_item_flippers=equip;g_ram[0x2b8]=2;
    link_direction_facing=(dir&3)*2;link_animation_steps=pos&3;link_counter_var1=pos*2;
    if(!equip){link_auxiliary_state=scenario;button_mask_b_y=0x80;link_state_bits=0x12;link_picking_throw_state=0x56;}
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned used_stack=0x1ff;
    for(unsigned f=0;f<32;f++) {
      uint8 input=(uint8[]){8,4,2,1,10,9,6,5}[dir];if(scenario==1&&f>=12)input=0;if(scenario==2&&f>=12)input^=dir<2?12:dir<4?3:15;if(scenario==3&&f>=20)input=0;
      joypad1H_last=input;ref_ram[(uint8*)&joypad1H_last-g_ram]=input;
      frame_counter=ref_ram[0x1a]=f;
      Cpu *c=sn->cpu;c->k=c->db=0x87;c->pc=entry;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;WORD(ref_ram[0x1fe])=0x7fff;
      unsigned steps=0;while(c->k!=0x87||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<used_stack)used_stack=c->sp;}
      uint16 x=link_x_coord,y=link_y_coord;PlayerHandler_04_Swimming();moved+=x!=link_x_coord||y!=link_y_coord;
      unsigned diff=0;for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>used_stack&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
      if(diff||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))){fprintf(stderr,"week=%u equip=%u pos=%u dir=%u scenario=%u frame=%u diff=%u\n",week,equip,pos,dir,scenario,f,diff);return 1;}
      assert(link_player_handler_state==4);cases++;steps_total+=steps;
    }
  }
  printf("week=%u cases=%u moved=%u steps=%u\n",week,cases,moved,steps_total);snes_free(sn);return 0;
}
