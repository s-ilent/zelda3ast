#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

static bool Compare(Snes *sn, const uint8 *ref_ram, unsigned minsp,
                    unsigned week, unsigned sc, unsigned f,
                    const char *stage, unsigned steps) {
  unsigned diff = 0;
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    // Same direct-page/stack exclusions as AST83; no movement/OAM exceptions.
    if (i < 16 || (i >= 0xbd && i <= 0xcd) || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

static unsigned WordAt(const uint8 *rom, unsigned address) {
  unsigned offset = ((address >> 16) & 127) * 0x8000 + (address & 0x7fff);
  return rom[offset] | rom[offset+1] << 8;
}
static unsigned RunReturn(Snes *sn, unsigned bank, unsigned entry, bool long_return,
                          unsigned flags, unsigned x, unsigned y, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=c->db=bank; c->pc=entry; c->dp=0; c->e=false;
  c->sp=long_return?0x1fc:0x1fd; cpu_setFlags(c,flags);
  c->a=0; c->x=x; c->y=y;
  WORD(sn->ram[c->sp+1])=0x7fff;
  if(long_return) sn->ram[0x1ff]=bank;
  *minsp=c->sp;
  unsigned steps=0;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++steps<200000); cpu_runOpcode(c);
    while(sn->dma->dmaBusy) dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
static void Clear(Snes *sn) {
  snes_reset(sn,true); ppu_reset(g_zenv.ppu);
  memset(g_ram,0,0x20000);
  memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
  ZeldaSetMainModule(9);
}
static unsigned ScanEntrance(Snes *sn,unsigned entry,unsigned hit,unsigned miss,
                             unsigned a,unsigned b,unsigned pos,unsigned area,int *result) {
  Cpu *c=sn->cpu;
  c->k=c->db=0x9b;c->pc=entry;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x00);c->a=c->x=0;c->y=pos;
  WORD(sn->ram[0])=a;WORD(sn->ram[2])=b;WORD(sn->ram[0x40a])=area;
  unsigned steps=0;
  while(c->pc!=hit&&c->pc!=miss){assert(++steps<2000);cpu_runOpcode(c);}
  assert(c->k==0x9b && c->sp==0x1ff);
  *result=c->pc==hit ? c->x/2 : -1;
  return steps;
}
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  // All four adjacent directions from every physical cell with an in-grid
  // destination. Exercise transition palettes, both music progress branches,
  // and recoil blocking independently of a natural gameplay fixture.
  const unsigned dirs[]={1,2,4,8};
  for(unsigned area=0;area<64;area++)for(unsigned d=0;d<4;d++) {
    if((d==0&&(area&7)==7)||(d==1&&!(area&7))||(d==2&&area>=56)||(d==3&&area<8))continue;
    for(unsigned f=0;f<4;f++) {
      Clear(sn);
      unsigned sc=rom[2*0x8000+0x241a+area];
      overworld_screen_index=overworld_area_index=sc;
      current_area_of_player=area*2;
      for(unsigned i=0;i<64;i++){overworld_sprite_gfx[i]=i;overworld_sprite_palettes[i]=(i+f)%20;}
      Overworld_LoadGFXAndScreenSize();BYTE(overworld_right_bottom_bound_for_scroll)=0xe4;
      unsigned bx=WordAt(rom,0x82a772+2*area),by=WordAt(rom,0x82a6f2+2*area);
      link_x_coord=bx+0x80;link_y_coord=by+0x80;
      link_direction=dirs[d];
      if(d<2){link_x_vel=d?0xff:1;link_x_coord=bx+(d?2:overworld_right_bottom_bound_for_scroll+4);}
      else {link_y_vel=d==3?0xff:1;link_y_coord=by+(d==3?2:overworld_right_bottom_bound_for_scroll);}
      link_x_coord_prev=link_x_coord-1;link_y_coord_prev=link_y_coord-1;
      link_actual_vel_x=5;link_actual_vel_y=3;
      if(f==3)link_incapacitated_timer=7;
      g_ram[0xf3c7]=f&1?3:1; music_control=0x66;sound_effect_ambient=5;
      map16_load_src_off=0x830+2*f;ow_entrance_value=0x1234;big_rock_starting_address=0x5678;
      transition_counter=9;MOSAIC_copy=0x23;mosaic_level=0x20;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
      unsigned steps=RunReturn(sn,0x82,0xa7f2,false,0x30,0,0,&minsp);
      OverworldHandleTransitions();
      if(!Compare(sn,ref_ram,minsp,week,area,d*4+f,"edge",steps))return 1;
    }
  }
  // Special switch dispatcher: actual map tile values from the original
  // definition table, every screen and both matching and nonmatching tiles.
  unsigned special=0x8f0000|WordAt(rom,0x82a85d);
  const uint16 *map8=GetMap16toMap8Table();
  for(unsigned i=0;i<4;i++) {
    unsigned tile=WordAt(rom,special-32+2*i), target=WordAt(rom,special-24+2*i);
    unsigned t=0;while(t<4096&&(map8[t*4]&511)!=tile)t++;
    assert(t<4096);
    for(unsigned screen=0;screen<65;screen++)for(unsigned f=0;f<2;f++) {
      Clear(sn);overworld_screen_index=screen==64?target:screen;
      overworld_offset_base_x=0x40;overworld_offset_base_y=0x200;
      overworld_offset_mask_x=0x3e;overworld_offset_mask_y=0x1f0;
      link_x_coord=0x200-8;link_y_coord=0x200-12;
      dung_bg2[0]=f?t:0;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
      unsigned steps=RunReturn(sn,0x8f,special&65535,true,0x30,0,0,&minsp);
      Overworld_CheckSpecialSwitchArea();
      if(!Compare(sn,ref_ram,minsp,week,screen,i*2+f,"special",steps))return 1;
    }
  }
  // Original inlined entrance table searches, stopping before activation.
  // The ROM supplies fixture values only; expected result is CPU execution.
  unsigned long long steps_total=0;unsigned cases=0;
  Clear(sn);
  for(unsigned i=0;i<32;i++)for(unsigned j=0;j<32;j++) {
    unsigned a=WordAt(rom,0x9bb458+2*i),b=WordAt(rom,0x9bb498+2*j);int match;
    steps_total+=ScanEntrance(sn,0xb772,0xb7aa,0xb789,a,b,0,0,&match);
    assert(LookupInOwEntranceTab(a,b)==(match>=0));cases++;
  }
  fprintf(stderr,"ENTRANCE,%u,tiles,%u,%llu\n",week,cases,steps_total);
  steps_total=cases=0;
  for(unsigned i=0;i<87;i++)for(unsigned j=0;j<87;j++) {
    unsigned pos=WordAt(rom,0x9bb586+2*i),area=WordAt(rom,0x9bb4d8+2*j);int match;
    steps_total+=ScanEntrance(sn,0xb7aa,0xb7c5,0xb7a7,0,0,pos,area,&match);
    overworld_area_index=area;
    assert(LookupInOwEntranceTab2(pos)==match);cases++;
  }
  fprintf(stderr,"ENTRANCE,%u,positions,%u,%llu\n",week,cases,steps_total);
  // Mirror portal direct routine with all 16 slots, two horizontal offscreen
  // directions, varied world positions, and inactive/busy/dark/hidden paths.
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<128;f++) {
    Clear(sn);overworld_screen_index=(f&8)?0x81:(k*3)&63;
    ZeldaSetMainModule(f&1?16:9);submodule_index=f&1?1:0;
    BG2HOFS_copy2=0x400+16*k;BG2VOFS_copy2=0x600;
    sprite_type[k]=0x6c;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    Sprite_SetX(k,BG2HOFS_copy2+(f&2?0x130:-0x41));Sprite_SetY(k,BG2VOFS_copy2+0x20+k);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    bird_travel_x_lo[15]=0x30+k;bird_travel_x_hi[15]=5;
    bird_travel_y_lo[15]=0x60+k;bird_travel_y_hi[15]=6;
    link_x_coord=BG2HOFS_copy2+0x80;link_y_coord=BG2VOFS_copy2+0x80;
    sprite_B[k]=f&1?0xff:7;frame_counter=k*4;
    g_ram[0xf3cc]=f&4?0x40:0;WORD(g_ram[4])=0x7f00+f*16+k;
    if(f&16) link_pose_for_item=1;
    if(f&32) {byte_7E0FC6=3;Sprite_SetX(k,BG2HOFS_copy2+0x20);cur_sprite_x=Sprite_GetX(k);}
    if(f&64) {
      Sprite_SetX(k,BG2HOFS_copy2+0x20);cur_sprite_x=Sprite_GetX(k);
      Sprite_SetY(k,BG2VOFS_copy2+(f&2?0x130:-0x41));cur_sprite_y=Sprite_GetY(k);
    }
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x85,0xad37,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"portal",steps))return 1;
  }
  // Exhaust all frame counters, animation phases and original weather/event
  // conditions. Scope is the rain tail of the original overworld wrapper.
  for(unsigned mode=0;mode<3;mode++)for(unsigned f=0;f<256;f++)for(unsigned e=0;e<2;e++)for(unsigned phase=0;phase<4;phase++) {
    Clear(sn);g_ram[0x4db]=mode;g_ram[0xf2f0]=e?0x20:0;
    frame_counter=f;move_overlay_ctr=phase;CGADSUB_copy=0x42;sound_effect_1=7;
    BG1HOFS_copy2=0xff55;BG1VOFS_copy2=0xf8aa;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x82,0xa302,true,0x30,0,0,&minsp);
    OverworldOverlay_HandleRain();
    if(!Compare(sn,ref_ram,minsp,week,mode,f*8+e*4+phase,"rain",steps))return 1;
  }
  snes_free(sn);return 0;
}
