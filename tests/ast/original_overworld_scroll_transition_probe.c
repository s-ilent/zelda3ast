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
  if(c->sp<*minsp)*minsp=c->sp;
  unsigned steps=0;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++steps<2000000); cpu_runOpcode(c);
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
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  const unsigned dirs[]={8,4,2,1};
  // Rebuild the original destination terrain, then construct and upload its
  // initial transition stripes without reseeding either map or VRAM.
  for(unsigned sc=0;sc<56;sc++) {
    if((sc&7)==7)continue;
    for(unsigned d=0;d<4;d++)for(unsigned f=0;f<4;f++) {
      Clear(sn);overworld_screen_index=overworld_area_index=sc;
      submodule_index=3;save_ow_event_info[sc]=(f&1?2:0)|(f&2?0x20:0);
      overworld_screen_trans_dir_bits=overworld_screen_trans_dir_bits2=dirs[d];
      map16_load_src_off=0x830;map16_load_var2=17;map16_load_dst_off=9;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
      unsigned steps=RunReturn(sn,0x82,0xe43f,false,0x30,0,0,&minsp);
      SomeTileMapChange();
      if(!Compare(sn,ref_ram,minsp,week,sc,d*4+f,"rebuild",steps))return 1;
      steps=RunReturn(sn,0x82,0xe488,false,0x30,0,0,&minsp);
      CreateInitialNewScreenMapToScroll();
      if(!Compare(sn,ref_ram,minsp,week,sc,d*4+f,"initial",steps))return 1;
      steps=RunReturn(sn,0x80,0x8f3b,false,0x30,0,0,&minsp);
      NMI_UpdateOWScroll();
      if(!Compare(sn,ref_ram,minsp,week,sc,d*4+f,"initial_upload",steps))return 1;
    }
  }
  // Actual destination themes for every ordinary screen, two prior pack
  // states. No fixture-specific production eligibility.
  for(unsigned sc=0;sc<64;sc++)for(unsigned f=0;f<2;f++) {
    Clear(sn);overworld_screen_index=overworld_area_index=sc;
    memcpy(overworld_sprite_gfx,rom+0x621b+(week-1)*64,64);
    Overworld_LoadGFXAndScreenSize();
    for(unsigned i=0x6000;i<0x9000;i++)g_ram[i]=f?i*13+7:0;
    for(unsigned i=0x10000;i<0x12000;i++)g_ram[i]=f?i*7+3:0;
    sprite_gfx_subset_0=sprite_gfx_subset_1=sprite_gfx_subset_2=sprite_gfx_subset_3=f?0x46:0x52;
    save_ow_event_info[0x3b]=save_ow_event_info[0x7b]=0xff;
    save_dung_info[267]=save_dung_info[40]=0xffff;
    incremental_counter_for_vram=13;submodule_index=1;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
    unsigned steps=RunReturn(sn,0x82,0xa9cb,false,0x30,0,0,&minsp);
    Module09_LoadAuxGFX();
    assert(!memcmp(g_ram+3,ref_ram+3,3));
    if(!Compare(sn,ref_ram,minsp,week,sc,f,"aux",steps))return 1;
    steps=RunReturn(sn,0x80,0x910f,false,0x30,0,0,&minsp);
    NMI_UpdateBGChar3and4();
    if(!Compare(sn,ref_ram,minsp,week,sc,f,"aux_upload0",steps))return 1;
    steps=RunReturn(sn,0x82,0xa9ff,false,0x30,0,0,&minsp);
    Overworld_FinishTransGfx();
    if(!Compare(sn,ref_ram,minsp,week,sc,f,"aux_finish",steps))return 1;
    steps=RunReturn(sn,0x80,0x913e,false,0x30,0,0,&minsp);
    NMI_UpdateBGChar5and6();
    if(!Compare(sn,ref_ram,minsp,week,sc,f,"aux_upload1",steps))return 1;
    if(sc>=56||(sc&7)==7)continue;
    // Stage 3 uses the preceding decoded sprite packs to prepare incremental
    // sprite VRAM source. Terrain and stripe builders consume their own data.
    overworld_screen_trans_dir_bits=overworld_screen_trans_dir_bits2=f?2:4;
    WORD(ref_ram[0x410])=WORD(ref_ram[0x416])=overworld_screen_trans_dir_bits;
    map16_load_src_off=0x830;map16_load_var2=17;map16_load_dst_off=9;
    WORD(ref_ram[0x84])=0x830;WORD(ref_ram[0x88])=17;WORD(ref_ram[0x86])=9;
    steps=RunReturn(sn,0x82,0xaa09,false,0x30,0,0,&minsp);
    Module09_LoadNewMapAndGFX();
    assert(!memcmp(g_ram+3,ref_ram+3,3));
    if(!Compare(sn,ref_ram,minsp,week,sc,f,"map_gfx",steps))return 1;
    steps=RunReturn(sn,0x80,0x8f3b,false,0x30,0,0,&minsp);
    NMI_UpdateOWScroll();
    if(!Compare(sn,ref_ram,minsp,week,sc,f,"map_gfx_upload",steps))return 1;
  }
  // Actor reload and start caller, all ordinary screens, three broadcast
  // modes and every direction. Use actual original sprite placement lists.
  for(unsigned sc=0;sc<64;sc++)for(unsigned d=0;d<4;d++)for(unsigned mode=0;mode<3;mode++) {
    Clear(sn);overworld_screen_index=overworld_area_index=sc;
    g_ram[0x2b2]=(week-1)*2;g_ram[0x4db]=mode;
    submodule_index=4;overworld_screen_transition=d;overworld_screen_trans_dir_bits=dirs[d];
    BG2HOFS_copy2=((sc&7)<<9)+0x40;BG2VOFS_copy2=((sc>>3)<<9)+0x60;
    BG1HOFS_copy2=BG2HOFS_copy2+0x20;BG1VOFS_copy2=BG2VOFS_copy2+0x10;
    link_x_coord=BG2HOFS_copy2+0x80;link_y_coord=BG2VOFS_copy2+0x80;
    num_memorized_tiles=10;map16_load_src_off=0x830;map16_load_var2=17;map16_load_dst_off=9;
    for(unsigned i=0x2000;i<0x4000;i+=2) WORD(g_ram[i])=(i/2+sc*17+mode)&0xfff;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
    unsigned steps=RunReturn(sn,0x82,0xaa30,false,0x30,0,0,&minsp);
    Module09_LoadNewSprites();
    if(!Compare(sn,ref_ram,minsp,week,sc,d*3+mode,"reload",steps))return 1;
  }
  // Scroll-camera core from each ordinary physical cell to an in-grid
  // neighbor. 32 steps at 8 pixels per call, with unequal initial BG offsets.
  for(unsigned area=0;area<64;area++)for(unsigned d=0;d<4;d++) {
    int target=(int)area+(int[]){-8,8,-1,1}[d];
    if(target<0||target>=64||(d==2&&!(area&7))||(d==3&&(area&7)==7))continue;
    for(unsigned f=0;f<2;f++) {
      Clear(sn);unsigned sc=rom[0x1241a+target];
      overworld_screen_index=overworld_area_index=sc;current_area_of_player=area*2;
      Overworld_LoadGFXAndScreenSize();
      submodule_index=6;overworld_screen_transition=d;overworld_screen_trans_dir_bits=dirs[d];
      link_x_coord=0x710+f*7;link_y_coord=0x810+f*7;
      BG2HOFS_copy2=0x700;BG2VOFS_copy2=0x800;
      BG1HOFS_copy2=BG2HOFS_copy2+f*0x20;BG1VOFS_copy2=BG2VOFS_copy2+f*0x30;
      (&up_down_scroll_target)[d]=(d<2?BG2VOFS_copy2:BG2HOFS_copy2)+(d&1?256:-256);
      overworld_unk1=7;overworld_unk1_neg=-7;overworld_unk3=3;overworld_unk3_neg=-3;
      // Different slot states and room identities exercise cleanup on arrival.
      for(unsigned k=0;k<16;k++) {
        sprite_state[k]=k%3==0?0:k%3==1?9:10;
        sprite_type[k]=(uint8[]){0x6c,0xec,0xd2,0x11}[k%4];
        sprite_room[k]=k&1?sc:sc^1;
      }
      for(unsigned k=0;k<8;k++){overlord_type[k]=1;overlord_spawned_in_area[k]=k&1?sc:sc^1;}
      link_picking_throw_state=2;link_state_bits=0x80;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));
      unsigned minsp=0x1ff;
      for(unsigned n=0;n<32;n++) {
        unsigned steps=RunReturn(sn,0x82,0xbe8a,false,0x30,0,0,&minsp);
        int result=OverworldScrollTransition();
        assert((uint8)result==(uint8)sn->cpu->a);
        if(!Compare(sn,ref_ram,minsp,week,area,(d*2+f)*32+n,"camera",steps))return 1;
      }
      assert(submodule_index==7&&!transition_counter);
    }
  }
  // Entire scrolling handler (animation, incremental sprite upload request,
  // camera, terrain stripes) on in-grid destinations and real original maps.
  for(unsigned sc=0;sc<56;sc++) {
    if((sc&7)==7)continue;
    for(unsigned d=0;d<4;d++) {
      int old=(int)sc-(int[]){-8,8,-1,1}[d];
      if(old<0||old>=64||(d==2&&(sc&7)==7)||(d==3&&!(sc&7)))continue;
      Clear(sn);overworld_screen_index=overworld_area_index=sc;current_area_of_player=old*2;
      Overworld_LoadGFXAndScreenSize();
      submodule_index=3;overworld_screen_transition=d;overworld_screen_trans_dir_bits=overworld_screen_trans_dir_bits2=dirs[d];
      map16_load_src_off=0x830;map16_load_var2=17;map16_load_dst_off=9;
      // Use an explicit scroll caller setup: target and starting offsets
      // differ by 256 pixels. The caller is not a controller-driven edge.
      BG2HOFS_copy2=0x700;BG2VOFS_copy2=0x800;
      BG1HOFS_copy2=0x720;BG1VOFS_copy2=0x830;
      link_x_coord=0x780;link_y_coord=0x880;
      (&up_down_scroll_target)[d]=(d<2?BG2VOFS_copy2:BG2HOFS_copy2)+(d&1?256:-256);
      link_direction_last=dirs[d];
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
      unsigned steps=RunReturn(sn,0x82,0xe43f,false,0x30,0,0,&minsp);
      SomeTileMapChange();
      if(!Compare(sn,ref_ram,minsp,week,sc,d,"scroll_rebuild",steps))return 1;
      steps=RunReturn(sn,0x82,0xe488,false,0x30,0,0,&minsp);
      CreateInitialNewScreenMapToScroll();
      if(!Compare(sn,ref_ram,minsp,week,sc,d,"scroll_initial",steps))return 1;
      steps=RunReturn(sn,0x80,0x8f3b,false,0x30,0,0,&minsp);
      NMI_UpdateOWScroll();
      if(!Compare(sn,ref_ram,minsp,week,sc,d,"scroll_initial_upload",steps))return 1;
      submodule_index=ref_ram[0x11]=5;
      nmi_subroutine_index=ref_ram[0x17]=0;
      steps=RunReturn(sn,0x82,0xaa67,false,0x30,0,0,&minsp);
      Overworld_StartScrollTransition();
      if(!Compare(sn,ref_ram,minsp,week,sc,d,"scroll_start",steps))return 1;
      if(nmi_subroutine_index==3){
        steps=RunReturn(sn,0x80,0x8f3b,false,0x30,0,0,&minsp);
        NMI_UpdateOWScroll();
        if(!Compare(sn,ref_ram,minsp,week,sc,d,"scroll_start_upload",steps))return 1;
      }
      for(unsigned n=0;n<32;n++) {
        nmi_subroutine_index=ref_ram[0x17]=0;
        steps=RunReturn(sn,0x82,0xaa1d,false,0x30,0,0,&minsp);
        Overworld_RunScrollTransition();
        if(!Compare(sn,ref_ram,minsp,week,sc,d*32+n,"scroll_run",steps))return 1;
        if(nmi_subroutine_index==3){
          steps=RunReturn(sn,0x80,0x8f3b,false,0x30,0,0,&minsp);
          NMI_UpdateOWScroll();
          if(!Compare(sn,ref_ram,minsp,week,sc,d*32+n,"scroll_run_upload",steps))return 1;
        }
      }
      assert(submodule_index==7&&!transition_counter);
      for(unsigned n=0;n<((d==0||d==2)?9:8);n++) {
        nmi_subroutine_index=ref_ram[0x17]=0;
        steps=RunReturn(sn,0x82,0xaa7a,false,0x30,0,0,&minsp);
        Overworld_EaseOffScrollTransition();
        if(!Compare(sn,ref_ram,minsp,week,sc,d*9+n,"scroll_ease",steps))return 1;
        if(nmi_subroutine_index==3){
          steps=RunReturn(sn,0x80,0x8f3b,false,0x30,0,0,&minsp);
          NMI_UpdateOWScroll();
          if(!Compare(sn,ref_ram,minsp,week,sc,d*9+n,"scroll_ease_upload",steps))return 1;
        }
      }
      assert(submodule_index==8);
    }
  }
  // Start/ease routines with valid synthetic stripe data and varied follower
  // states. Run each ease-off sequence to completion independently.
  for(unsigned sc=0;sc<64;sc++)for(unsigned d=0;d<4;d++)for(unsigned f=0;f<3;f++) {
    Clear(sn);overworld_screen_index=overworld_area_index=sc;
    for(unsigned i=0x2000;i<0x12000;i+=2) WORD(g_ram[i])=(i/2+sc*17+f)&0xfff;
    submodule_index=5;overworld_screen_trans_dir_bits=dirs[d];
    map16_load_src_off=0x830;map16_load_var2=17;map16_load_dst_off=9;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
    unsigned steps=RunReturn(sn,0x82,0xaa67,false,0x30,0,0,&minsp);
    Overworld_StartScrollTransition();
    if(!Compare(sn,ref_ram,minsp,week,sc,d*3+f,"start",steps))return 1;
    // Independent explicit caller fixture for the ease-off entry; not a claim
    // of chaining through the intervening graphics and camera stage.
    submodule_index=ref_ram[0x11]=7;
    subsubmodule_index=ref_ram[0xb0]=0;
    g_ram[0xf3ce]=ref_ram[0xf3ce]=(uint8[]){0,9,10}[f];
    g_ram[0x1e8a]=ref_ram[0x1e8a]=1;
    orange_blue_barrier_state=0x410;word_7EC174=13;word_7EC176=19;
    WORD(ref_ram[0xc172])=0x410;WORD(ref_ram[0xc174])=13;WORD(ref_ram[0xc176])=19;
    unsigned count=(d==0||d==2)?9:8;
    for(unsigned n=0;n<count;n++) {
      steps=RunReturn(sn,0x82,0xaa7a,false,0x30,0,0,&minsp);
      Overworld_EaseOffScrollTransition();
      if(!Compare(sn,ref_ram,minsp,week,sc,(d*3+f)*9+n,"ease",steps))return 1;
    }
    assert(submodule_index==8&&!subsubmodule_index);
  }
  // Final arrival step, including camera/terrain updates, with both normal
  // and $F1 music latch states. All ordinary in-grid map origins.
  for(unsigned sc=0;sc<56;sc++) {
    if((sc&7)==7)continue;
    for(unsigned d=0;d<4;d++)for(unsigned f=0;f<2;f++) {
      Clear(sn);overworld_screen_index=overworld_area_index=sc;
      Overworld_LoadNewScreenProperties();
      submodule_index=8;byte_7E069C=overworld_screen_transition=d;
      link_direction_last=dirs[d];
      BG2HOFS_copy2=BG1HOFS_copy2=ow_scroll_vars0.xstart;
      BG2VOFS_copy2=BG1VOFS_copy2=ow_scroll_vars0.ystart;
      link_x_coord=BG2HOFS_copy2+0x80;link_y_coord=BG2VOFS_copy2+0x80;
      unsigned limit=(uint8[]){0xe0,8,0xe0,0x10}[d];
      uint16 *pos=d<2?&link_y_coord:&link_x_coord;
      unsigned count=f?4:1;
      *pos=(*pos&0xff00)|((limit+(d&1?-2:2)*(int)count)&255);
      camera_x_coord_scroll_hi=link_x_coord-2;camera_x_coord_scroll_low=link_x_coord;
      camera_y_coord_scroll_hi=link_y_coord-2;camera_y_coord_scroll_low=link_y_coord;
      map16_load_src_off=0x830;map16_load_var2=17;map16_load_dst_off=9;
      music_unk1=f?0xf1:5;music_control=0x66;sound_effect_ambient=5;
      for(unsigned i=0x2000;i<0x12000;i+=2) WORD(g_ram[i])=(i/2+sc*17+f)&0xfff;
      memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp=0x1ff;
      for(unsigned n=0;n<count;n++) {
        unsigned steps=RunReturn(sn,0x82,0xc0d7,false,0x30,0,0,&minsp);
        Overworld_FinalizeEntryOntoScreen();
        if(!Compare(sn,ref_ram,minsp,week,sc,(d*2+f)*4+n,"finalize",steps))return 1;
      }
      assert(submodule_index==0&&!subsubmodule_index);
    }
  }
  snes_free(sn);return 0;
}
