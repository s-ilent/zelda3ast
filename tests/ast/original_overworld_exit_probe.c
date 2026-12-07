#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
// The builder is invoked at the original JSR target, stopping at its outer RTS.
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {return __real_cart_read(c,b,a);}
void __wrap_cart_write(Cart *c, uint8_t b, uint16_t a,uint8_t v) {__real_cart_write(c,b,a,v);}
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); assert(week<=4);
  size_t os,as; uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000 && ZeldaInstallAssetPack(assets,as));
  if (week) {ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,os,week));} else {ZeldaInitialize(); ZeldaSetLanguage(NULL); }
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,exit_index,room,fixture,steps,wram_raw,wram_outside_stack,vram,cgram,oam,screen,x,y,area_size,scroll_x,scroll_y");
  for(unsigned i=0;i<(week?31:79);i++)for(unsigned f=0;f<8;f++){
    // The ALTTP control covers ordinary light-world exit records; cached/special paths are untouched.
    if(!week && (kExitDataRooms[i]>=0x100 || kExitData_ScreenIndex[i]>=0x40))continue;
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
    unsigned o=0x15384+i*2;dungeon_room_index=week?(rom[o]|rom[o+1]<<8):kExitDataRooms[i];
    main_module_index=week?4:8;player_is_indoors=1;hdr_dungeon_dark_with_lantern=f&1;
    WORD(overworld_fixed_color_plusminus)=0x1234;cur_palace_index_x2=0x75;num_memorized_tiles=8;
    overworld_area_is_big=(f%(week?3:2))*0x20;
    for(int j=0;j<64;j++)overworld_sprite_gfx[j]=(j+f*13)&0xff;
    // Legal but nonzero prior player/camera and tilemap state.
    link_x_coord=0x1234;link_y_coord=0x2345;link_z_coord=0x12;link_actual_vel_z=9;
    BG2HOFS_copy2=0x234;BG2VOFS_copy2=0x345;link_quadrant_x=f&2;link_quadrant_y=f&2;
    memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=0x82;c->pc=week?0xd7bd:0xe4a3;c->db=0x82;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;while(c->k!=0x82||c->pc!=(week?0xd8f9:0xe5d3)||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    LoadOverworldFromDungeon();
    unsigned raw=0,out=0;for(unsigned a=0;a<0x20000;a++)if(g_ram[a]!=ref_ram[a]){raw++;if(!(a>minsp&&a<=0x1ff)){out++;fprintf(stderr,"WRAM %05x %02x %02x\n",a,g_ram[a],ref_ram[a]);}}
    unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0,cg=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0,oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,%u,%04x,%u,%u,%u,%u,%u,%u,%u,%04x,%04x,%04x,%04x,%04x,%04x\n",week,i,dungeon_room_index,f,steps,raw,out,v,cg,oam,overworld_screen_index,link_x_coord,link_y_coord,overworld_area_is_big,BG2HOFS_copy2,BG2VOFS_copy2);fflush(stdout);if(out||v||cg||oam)return 1;
  }
  snes_free(sn);return 0;
}
