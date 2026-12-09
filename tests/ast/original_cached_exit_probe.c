#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
// The builder is invoked at the original JSR target, stopping at its outer RTS.
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); assert(week>=1 && week<=4);
  size_t os,as; uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,exit_index,room,fixture,steps,wram_raw,wram_outside_stack,vram,cgram,oam,screen,x,y,area_size,scroll_x,scroll_y");
  for(unsigned i=0;i<46;i++)for(unsigned f=0;f<128;f++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
    dungeon_room_index=0x62+i;
    main_module_index=8;player_is_indoors=1;hdr_dungeon_dark_with_lantern=f&1;
    WORD(overworld_fixed_color_plusminus)=0x1234;cur_palace_index_x2=0x75;num_memorized_tiles=8;
    overworld_area_is_big=(f%3)*0x20;
    for(int j=0;j<64;j++)overworld_sprite_gfx[j]=(j+f*13)&0xff;
    link_x_coord=(f&1)?0x13fe:0x12fe;link_y_coord=0x2345;link_z_coord=0x12;link_actual_vel_z=9;
    BG2HOFS_copy2=0x234;BG2VOFS_copy2=0x345;link_quadrant_x=f&2;link_quadrant_y=f&2;
    overworld_area_index_exit=overworld_screen_index_exit=(f>>1)&63;
    TM_copy_exit=0x0216; BG2VOFS_copy2_exit=0x123; BG2HOFS_copy2_exit=0x456;
    link_x_coord_exit=0x456+f; link_y_coord_exit=(f&8)?0x8:0x6f0;
    map16_load_src_off_exit=(f*37)&0xffe; camera_y_coord_scroll_low_exit=0x152+f;camera_x_coord_scroll_low_exit=0x666+f;
    ow_scroll_vars0_exit=(OwScrollVars){0x111,0x222,0x333,0x444};
    up_down_scroll_target_exit=0x555;up_down_scroll_target_end_exit=0x666;left_right_scroll_target_exit=0x777;left_right_scroll_target_end_exit=0x888;
    overworld_unk1_exit=0xfffe;overworld_unk1_neg_exit=2;overworld_unk3_exit=1;overworld_unk3_neg_exit=0xffff;
    byte_7EC164=f;main_tile_theme_index_exit=f+1;aux_tile_theme_index_exit=f+2;sprite_graphics_index_exit=f+3;
    ow_entrance_value=(f&2)?0xffff:0x1234;
    memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=0x82;c->pc=0xd7bd;c->db=0x82;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;while(c->k!=0x82||c->pc!=0xd8f9||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    LoadOverworldFromDungeon();
    unsigned raw=0,out=0;for(unsigned a=0;a<0x20000;a++)if(g_ram[a]!=ref_ram[a]){raw++;if(!(a>minsp&&a<=0x1ff)){out++;fprintf(stderr,"WRAM %05x %02x %02x\n",a,g_ram[a],ref_ram[a]);}}
    unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0,cg=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0,oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,%u,%04x,%u,%u,%u,%u,%u,%u,%u,%04x,%04x,%04x,%04x,%04x,%04x\n",week,i,dungeon_room_index,f,steps,raw,out,v,cg,oam,overworld_screen_index,link_x_coord,link_y_coord,overworld_area_is_big,BG2HOFS_copy2,BG2VOFS_copy2);fflush(stdout);if(out||v||cg||oam)return 1;
  }
  snes_free(sn);return 0;
}
