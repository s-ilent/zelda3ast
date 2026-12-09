#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "src/ast_broadcast.h"

static bool Matches(const uint8 *ref, unsigned start, unsigned low, bool receipt) {
  // Use the same compared ranges on the fast path and in diagnostics.
  if (receipt) {
    if (memcmp(g_ram+start,ref+start,0xc8-start) || memcmp(g_ram+0xce,ref+0xce,low+1-0xce)) return false;
  } else if (memcmp(g_ram+start,ref+start,low+1-start)) return false;
  return !memcmp(g_ram+0x200,ref+0x200,0x1fe00);
}

// Original ordinary heart-piece actor. Uses the existing actor comparison
// boundary used by original_heart_container_actor_probe (direct-page call
// scratch, actual CPU stack, and receipt decompression pointers).
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,receipts=0,instructions=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<512;f++) {
    memset(g_ram,0,sizeof ref);
    sprite_type[k]=0xeb;sprite_state[k]=9;SpritePrep_LoadProperties(k);
    player_is_indoors=(f>>1)&1; main_module_index=player_is_indoors?7:9;
    dungeon_room_index=dungeon_room_index2=0x54;overworld_screen_index=0x15; WORD(g_ram[0x1e70])=1; g_ram[0xf404]=1;
    cur_palace_index_x2=2;WORD(g_ram[0x2b2])=(week-1)*2;
    g_ram[0xf36e]=0x98;g_ram[0xf36f]=0x70;g_ram[0xf370]=64;
    link_sword_type=1;hud_cur_item=0;link_item_bow=1;
    BG2HOFS_copy2=(f&4)?0x1300:0x1200;BG2VOFS_copy2=0x1200;
    Sprite_SetX(k,BG2HOFS_copy2+0x80);Sprite_SetY(k,0x1240);
    link_x_coord=Sprite_GetX(k)+(f&1?0:0x50);link_y_coord=0x1240;
    sprite_ai_state[k]=(f>>3)&1; g_ram[0xf36d]=((f>>4)&1)|((f>>7)&2);
    sprite_z[k]=(f&32)?8:0;sprite_z_vel[k]=(f&32)?-4:0;
    sprite_x_vel[k]=(f&128)?-23:23; sprite_y_vel[k]=(f&128)?5:-5; sprite_z_subpos[k]=f*17;
    sprcoll_x_base=0x1200;sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;
    link_auxiliary_state=(f>>6)&1; sprite_obj_prio[k]=0x20;
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    g_ram[0x1fe]=0xff;g_ram[0x1ff]=0x7f;memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
    unsigned n=0,low=c->sp;
    while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    SpriteActive_Main(k);
    unsigned diffs=0;
    bool receipt=g_ram[0xf36d]==0 && !sprite_state[k];
    if(!Matches(ref,16,low,receipt))for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&!(receipt && a>=0xc8&&a<=0xcd)&&g_ram[a]!=ref[a]){
      if(diffs++<20)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);
    }
    if(diffs){fprintf(stderr,"week=%u slot=%u fixture=%u diffs=%u\n",week,k,f,diffs);return 1;}
    cases++;receipts+=!sprite_state[k];instructions+=n;
  }
  printf("week=%u cases=%u receipts=%u instructions=%u\n",week,cases,receipts,instructions);fflush(stdout);
  unsigned transactions=0,claimed=0,full=0;
  const unsigned prize_entry=(unsigned[]){0xc19e,0xc74c,0xce90,0xc944}[week-1];
  const uint8 *bank=rom+31*0x8000;
  for(unsigned selection=1;selection<=16;selection++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<32;f++) {
    memset(g_ram,0,sizeof ref);
    sprite_type[k]=0xeb;sprite_state[k]=9;SpritePrep_LoadProperties(k);
    player_is_indoors=(f>>2)&1;main_module_index=player_is_indoors?7:9;
    dungeon_room_index=dungeon_room_index2=0x54;
    overworld_screen_index=(f&8)?0x20:bank[prize_entry-0x8000+0x28+2*(selection-1)];
    WORD(g_ram[0x2b2])=(week-1)*2;
    g_ram[0xf36e]=0x98;g_ram[0xf36f]=0x70;g_ram[0xf370]=64;
    g_ram[0xf36d]=f&3;g_ram[0xf404]=0xab;g_ram[0x1e70]=selection;g_ram[0x2b9]=selection-1;
    g_ram[0xf2d5]=0x80;g_ram[0x1e71]=0;g_ram[0x2ba]=0x43;
    g_ram[0xf2c0+BYTE(overworld_screen_index)]=0x80;
    link_sword_type=1;hud_cur_item=0;link_item_bow=1;
    BG2HOFS_copy2=0x1200;BG2VOFS_copy2=0x1200;
    Sprite_SetX(k,0x1200+(f&16?0x100:0x80));Sprite_SetY(k,0x1240);
    link_x_coord=Sprite_GetX(k);link_y_coord=0x1240;
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;
    memset(g_ram,0x87,16);
    memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu;c->k=c->db=0x85;c->pc=0xee1a;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
    ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
    unsigned n=0,low=c->sp;
    while(c->k!=0x85||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    Sprite_AstCollectHeartPiece(k);
    unsigned diffs=0;
    if(!Matches(ref,(f&3)==3?16:0,low,(f&3)==3))for(unsigned a=0;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&!((f&3)==3&&(a<16||(a>=0xc8&&a<=0xcd)))&&g_ram[a]!=ref[a]) {
      if(diffs++<20)fprintf(stderr,"transaction WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);
    }
    if(diffs){fprintf(stderr,"week=%u selection=%u slot=%u fixture=%u diffs=%u\n",week,selection,k,f,diffs);return 1;}
    assert(!sprite_state[k]&&g_ram[0xf36d]==((f+1)&3));
    transactions++;claimed+=!g_ram[0x1e70];full+=(f&3)==3;instructions+=n;
  }
  printf("week=%u transactions=%u claims=%u completed_hearts=%u instructions=%u\n",week,transactions,claimed,full,instructions);fflush(stdout);
  // Real ROM reservation records, synthetic soil/player setup. Advance the
  // original allocator and both sprite lifecycles independently. A fixed
  // player approach after 110 frames is input to the fixture, not a copy of
  // either result. Exercise the actual sprite timer + OAM dispatcher.
  unsigned chains=0,frames=0,landings=0;
  for(unsigned selection=1;selection<=16;selection++)for(unsigned slot=0;slot<16;slot++)for(unsigned dir=0;dir<2;dir++) {
    memset(g_ram,0,sizeof ref);main_module_index=9;
    overworld_screen_index=overworld_area_index=bank[prize_entry-0x8000+0x28+2*(selection-1)];
    WORD(g_ram[0x2b2])=(week-1)*2;
    WORD(g_ram[0x1e70])=selection;g_ram[0x2b9]=selection-1;g_ram[0xf404]=1;
    word_7E04B2=WORD(bank[prize_entry-0x8000+8+2*(selection-1)]);
    g_ram[0xf36d]=0;g_ram[0xf36e]=0x98;g_ram[0xf36f]=0x70;g_ram[0xf370]=64;
    link_direction_facing=dir?6:4;link_x_coord=link_y_coord=0x1240;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
    sprcoll_x_base=sprcoll_y_base=0x1200;sprcoll_x_size=sprcoll_y_size=0x200;
    tilemap_location_calc_mask=0xfff;overworld_offset_base_y=0x1200;overworld_offset_base_x=0x240;
    overworld_offset_mask_y=0x3f0;overworld_offset_mask_x=0x7e;
    for(unsigned k=slot+1;k<16;k++)sprite_state[k]=9;
    memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu;c->k=c->db=0x9f;c->pc=prize_entry;c->dp=0;c->e=false;c->sp=0x1fc;cpu_setFlags(c,0x30);c->a=c->y=c->x=0;
    ref[0x1fd]=0xff;ref[0x1fe]=0x7f;ref[0x1ff]=0x9f;
    unsigned n=0,low=c->sp;
    while(c->k!=0x9f||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    AstRental_SpawnDigPrize(0,false);instructions+=n;
    if(!Matches(ref,0,low,false))for(unsigned a=0;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]) {
      fprintf(stderr,"spawn week=%u selection=%u slot=%u dir=%u WRAM %05x %02x %02x\n",week,selection,slot,dir,a,g_ram[a],ref[a]);return 1;
    }
    assert(sprite_type[slot]==0xeb&&sprite_state[slot]==9);
    unsigned frame;
    for(frame=0;frame<240 && sprite_state[slot];frame++) {
      // Player remains away until the pickup delay expires; then moves
      // toward the known synthetic landing area on a fixed trajectory.
      link_x_coord=WORD(ref[0x22])=frame<110?0x12d0:(dir?0x1290:0x1200)+(dir?-1:1)*(int)(frame-110);
      link_y_coord=WORD(ref[0x20])=0x1250;
      frame_counter++;ref[0x1a]++;
      cur_object_index=ref[0xfa0]=slot;
      // Reset OAM allocator bases independently with the original routine.
      c->k=c->db=0x86;c->pc=0x83ed;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=slot;ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
      n=0;while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<10000);cpu_runOpcode(c);}
      instructions+=n;Oam_ResetRegionBases();
      c->k=c->db=0x86;c->pc=0x84fc;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=slot;ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
      n=0;low=c->sp;while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
      Sprite_ExecuteSingle(slot);instructions+=n;frames++;
      if(!Matches(ref,16,low,false))for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]) {
        fprintf(stderr,"chain week=%u selection=%u slot=%u dir=%u frame=%u WRAM %05x %02x %02x\n",week,selection,slot,dir,frame,a,g_ram[a],ref[a]);return 1;
      }
      if(!sprite_z[slot]&&!sprite_z_vel[slot])landings++;
    }
    if(sprite_state[slot]||g_ram[0xf36d]!=1||g_ram[0x1e70]||g_ram[0x2b9]||(g_ram[0xf404]&1)) {
      fprintf(stderr,"uncollected selection=%u slot=%u dir=%u frame=%u position=%04x,%04x z=%u\n",selection,slot,dir,frame,Sprite_GetX(slot),Sprite_GetY(slot),sprite_z[slot]);return 1;
    }
    chains++;
  }
  printf("week=%u chains=%u frames=%u settled_frames=%u instructions=%u\n",week,chains,frames,landings,instructions);fflush(stdout);
  unsigned prep=0,prep_instructions=0;
  // Exercise original preparation through the ordinary sprite initializer.
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    memset(g_ram,0,sizeof ref);
    sprite_type[k]=0xeb;sprite_state[k]=8;player_is_indoors=(f>>3)&1;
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
    prep++;prep_instructions+=n;
  }
  printf("week=%u prep=%u instructions=%u\n",week,prep,prep_instructions);snes_free(sn);return 0;
}
