#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/overworld.h"
#include "snes/dma.h"

// Original player dispatch table $87:8041, handler 6 -> $87:86C5 in all weeks.
// Exercise independently advanced vertical ground-landing hops, in either direction,
// across fractional positions, velocities, heights and camera-page boundaries.
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  assert(rom[7*0x8000+0x41+12] == 0xc5 && rom[7*0x8000+0x41+13] == 0x86);
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned cases=0, landings=0, wet_landings=0, steps_total=0;
  for(unsigned wet=0;wet<3;wet++)for(unsigned dir=0;dir<2;dir++)for(unsigned speed=0;speed<8;speed++)
  for(unsigned pos=0;pos<8;pos++)for(unsigned frac=0;frac<4;frac++){
    snes_reset(sn,true); ppu_reset(g_zenv.ppu);
    memset(g_ram,0,sizeof(ref_ram)); memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
    ZeldaSetMainModule(9);
    tilemap_location_calc_mask=0xfff; overworld_offset_mask_x=0x3e; overworld_offset_mask_y=0x1f0;
    overworld_offset_base_x=0x80; overworld_offset_base_y=0x600;
    link_direction_facing=dir?2:0; link_last_direction_moved_towards=dir; link_player_handler_state=6; link_auxiliary_state=2;
    link_x_coord=0x500+(int[]){-2,-1,0,1,2,127,128,255}[pos];
    link_y_coord=0x600+(int[]){-2,-1,0,1,2,127,128,255}[7-pos];
    BG2HOFS_copy2=0x480; BG2VOFS_copy2=0x580;
    link_subpixel_x=frac*85; link_subpixel_y=(3-frac)*85; link_subpixel_z=frac*85;
    link_actual_vel_x=0;
    link_actual_vel_y=(dir?1:-1)*(int[]){16,20,24,28,32,36,40,48}[speed];
    link_actual_vel_z=(int[]){24,24,28,28,32,32,36,40}[speed];
    link_actual_vel_z_copy=link_actual_vel_z;
    link_disable_sprite_damage=1; link_incapacitated_timer=(int[]){16,20,24,28,32,36,40,48}[speed]; link_cant_change_direction=1;
    draw_water_ripples_or_grass=3; link_is_in_deep_water=wet==1;
    unsigned tile=0; const uint16 *m=GetMap16toMap8Table(); const uint8 *a=GetMap8toTileAttr();
    unsigned attr=wet==2?8:0;
    while(tile<4096 && (a[m[tile*4]&0x1ff]!=attr || a[m[tile*4+1]&0x1ff]!=attr || a[m[tile*4+2]&0x1ff]!=attr || a[m[tile*4+3]&0x1ff]!=attr)) tile++;
    assert(tile<4096); for(unsigned i=0;i<4096;i++) overworld_tileattr[i]=tile;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    unsigned frames=0,used_stack=0x1ff;
    while(link_player_handler_state==6){
      assert(++frames<=160);
      Cpu *c=sn->cpu;c->k=c->db=0x87;c->pc=0x86c5;c->dp=0;c->e=false;c->sp=0x1fd;
      cpu_setFlags(c,0x30);c->a=c->x=c->y=0;WORD(ref_ram[0x1fe])=0x7fff;
      unsigned steps=0,minsp=c->sp;
      while(c->k!=0x87||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      if(minsp<used_stack)used_stack=minsp;
      LinkState_Recoil();
      unsigned out=0;
      for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>used_stack&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(out++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
      if(out||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))){fprintf(stderr,"week=%u dir=%u speed=%u pos=%u frac=%u frame=%u diff=%u\n",week,dir,speed,pos,frac,frames,out);return 1;}
      cases++;steps_total+=steps;
    }
    assert(link_player_handler_state==(wet?4:0) && !link_auxiliary_state && link_z_coord==0);
    if(wet) { if(wet==1) assert(g_ram[0x2b8]==2); wet_landings++; }
    landings++;
  }
  printf("week=%u cases=%u landings=%u wet_landings=%u steps=%u\n",week,cases,landings,wet_landings,steps_total);snes_free(sn);return 0;
}
