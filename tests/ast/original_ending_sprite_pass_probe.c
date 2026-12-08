// Original $9C:CAD6 wrapper: submodule body, active sprite pass, player OAM.
// World construction and NMI are explicitly outside this probe.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player_oam.h"
#include "src/ending.h"
#include "src/ast_broadcast.h"
#include "src/messaging.h"
#include "src/sprite_main.h"
#include "src/ancilla.h"

uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {
  if (b >= 0x10 && b <= 0x12 && a >= 0x5000 && a < 0x6000)
    return c->ram[(b - 0x10) * 0x1000 + a - 0x5000];
  return __real_cart_read(c, b, a);
}
static unsigned minsp, cases, variant, pose, tick, witch_entry, witch_slot, witch_actor;
static bool dialogue_scratch;
static unsigned long long steps;
static void Run(Snes *sn, unsigned entry, unsigned end, bool local) {
  Cpu *c = sn->cpu;
  c->k = c->db = entry >> 16; c->pc = entry; c->dp = 0; c->e = false;
  c->sp = local ? 0x1fd : 0x1ff; cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
  if(entry==witch_entry||entry==0x86e2ff||entry==witch_actor)c->x=witch_slot;
  if (local) WORD(sn->ram[0x1fe]) = 0x7fff;
  unsigned n = 0;
  while (!(c->k == (entry >> 16) && c->sp == 0x1ff &&
           (end ? c->pc == end : snes_read(sn, (c->k << 16) | c->pc) == 0x6b))) {
    assert(++n < 100000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
  }
  // Direct page $00-$0f are CPU temporaries; preserve and compare $72-$75.
  for (unsigned i = 16; i < 0x20000; i++) if (!(i > minsp && i <= 0x1ff) && !(dialogue_scratch && i >= 0xbd && i <= 0xcd) && g_ram[i] != sn->ram[i]) {
    fprintf(stderr, "case=%u pose=%u variant=%u tick=%u entry=%06x WRAM %05x %02x != %02x\n",
            cases, pose, variant, tick, entry, i, g_ram[i], sn->ram[i]); abort();
  }
  assert(!memcmp(g_zenv.sram, sn->cart->ram, 0x4000));
  assert(!memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)));
  cases++; steps += n;
}
static void Init(Snes *sn, unsigned dir, unsigned floor, unsigned sort,
                 unsigned hidden, unsigned f) {
  snes_reset(sn, true); ppu_reset(g_zenv.ppu);
  memset(g_ram, 0, 0x20000); memset(g_zenv.sram, 0, 0x4000);
  main_module_index = 0x17; link_direction_facing = dir * 2;
  link_is_on_lower_level = floor; sort_sprites_setting = sort;
  link_visibility_status = hidden ? 12 : 0;
  link_x_coord = 0x100 + ((f & 1) ? 0xfa : 0x70);
  link_y_coord = 0x200 + ((f & 2) ? 0xf8 : 0x78);
  BG2HOFS_copy2 = 0x100; BG2VOFS_copy2 = 0x200;
  memset(g_ram + 0x800, 0x55, 0x280); scratch_0 = 0x1234; scratch_1 = 0x5678;
}
static uint8 Counter(void *unused) { (void)unused; return 0xff; }
static void Seed(Snes *sn) {
  memcpy(sn->ram, g_ram, 0x20000); memcpy(sn->cart->ram, g_zenv.sram, 0x4000); minsp = 0x1ff;
}
int main(int argc, char **argv) {
  assert(argc == 4); size_t os, as;
  uint8 *rom = ReadWholeFile(argv[1], &os), *assets = ReadWholeFile(argv[2], &as);
  unsigned week = atoi(argv[3]);
  static const unsigned witch_entries[]={0x9f9e52,0x9fa400,0x9fab44,0x9fa5f8};
  witch_entry=witch_entries[week-1];
  static const unsigned witch_actors[]={0x9f9c10,0x9fa1be,0x9fa902,0x9fa3b6};
  witch_actor=witch_actors[week-1];
  assert(ZeldaInstallAssetPack(assets, as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom, os, week, false)); assert(ZeldaConfigureAstCampaign(rom, os, week));
  // Existing headless PPU returns FF for $213C; not a physical H-counter model.
  Sprite_SetAstCounterSource(Counter,NULL);
  AstEndingPoseTables poses; assert(ZeldaAstExtractEndingPoseTables(rom, os, &poses));
  uint8 ref_ram[0x20000]; Snes *sn = snes_init(ref_ram); cart_load(sn->cart, 1, rom, os, 0x4000);
  AstEndingTables tables; assert(AstBroadcast_ExtractEndingTables(rom, os, &tables));
  // Exhaust the wrapper's saved-module gate, both indoors and outdoors,
  // including active actors. The original $0A path skips both consumers.
  for (unsigned saved=0;saved<256;saved++) for (unsigned indoor=0;indoor<2;indoor++)
    for (variant=0;variant<4;variant++) {
      Init(sn,1,variant&1,variant%3,variant==3,variant);
      player_is_indoors=indoor;submodule_index=8;g_ram[0x1e86]=saved;
      WORD(g_ram[0x1e83])=20;g_ram[0x2b2]=0;
      if(variant&1){
        int j=Sprite_AstSpawnScripted(0,0x16);assert(j>=0);
        Sprite_SetX(j,link_x_coord);Sprite_SetY(j,link_y_coord);sprite_subtype2[j]=0x14;
      }
      Seed(sn);assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);
    }
  unsigned isolated=cases;
  // Real constructor and original countdown for each scene whose active
  // actor types are covered here. Other scene types still require their AI.
  AstEndingSceneMessages messages;assert(ZeldaAstExtractEndingSceneMessages(rom,os,&messages));
  unsigned sequences=0, frames=0;
  dialogue_scratch=true;
  for(unsigned ep=0;ep<4;ep++)for(unsigned scene=0;scene<(ep<2?3:4);scene++) {
    unsigned index=ep*4+scene;
    bool supported=tables.spawn_count[index]!=0;
    for(unsigned i=0;i<tables.spawn_count[index];i++)
      if(tables.spawn[index][i].type!=0x16 && tables.spawn[index][i].type!=0x73 && tables.spawn[index][i].type!=0x76 && tables.spawn[index][i].type!=0x36) supported=false;
    if(!supported)continue;
    for(variant=0;variant<2;variant++) {
      Init(sn,1,variant,variant,0,variant);g_ram[0x2b2]=ep*2;g_ram[0x1e81]=scene;
      submodule_index=ep==3?(scene==0?0x2e:0x2c+scene*8):8+scene*8;ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();text_render_state=6;
      // Explicit common camera/Link fixture, not a port of the world loader.
      BG2HOFS_copy2=tables.spawn[index][0].x-0x80;
      BG2VOFS_copy2=tables.spawn[index][0].y-0x80;
      link_x_coord=BG2HOFS_copy2+0x70;link_y_coord=BG2VOFS_copy2+0x90;
      if(ep==3&&scene==3) {
        // Original destination is local to this scene. Camera explicitly
        // initialized, since the common loader is outside this probe.
        BG2HOFS_copy2=0;BG2VOFS_copy2=0;
        link_x_coord=0x70;link_y_coord=0x90;
      }
      if(ep==3&&scene>=2)g_ram[0x1e8c]=scene==2?3:6;
      Seed(sn);assert(AstBroadcast_EndingSceneSelect(g_ram,&tables));Run(sn,0x828632,0x8656,false);
      assert(ZeldaAstEndingSceneFinishGraphics(&messages));Run(sn,0x8286ec,0x872b,false);
      assert(AstBroadcast_EndingSpawnSceneActors(&tables));Run(sn,0x9ccf13,0x8000,true);
      unsigned start=submodule_index,limit=WORD(g_ram[0x1e83])+2;
      for(tick=0;submodule_index==start;tick++) {
        assert(tick<limit);frame_counter=sn->ram[0x1a]=tick;
        assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);frames++;
      }
      printf("ep=%u scene=%u fixture=%u ticks=%u end=%02x\n",ep,scene,variant,tick,submodule_index);sequences++;
    }
  }
  assert(sequences==28);
  dialogue_scratch=false;
  unsigned pose_start=cases;
  for(variant=0;variant<12;variant++) {
    Init(sn,1,variant&1,variant%3,(variant>>1)&1,variant);
    submodule_index=0x2a;WORD(g_ram[0x1e83])=0x200;g_ram[0x1e86]=variant&4?0x0a:0;
    Seed(sn);tick=0;
    while(submodule_index==0x2a||submodule_index==0x2c) {
      assert(++tick<200);frame_counter=sn->ram[0x1a]=tick;
      assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);
    }
    assert(submodule_index==0x2e&&music_control==0x14);
  }
  // Original elder state $15 follows three ROM-backed waypoints and returns
  // to standing state $14. Exercise the complete wrapper, including drawing
  // before movement, with both integer and fractional starting positions.
  unsigned move_start=cases;
  for (variant=0;variant<16;variant++) {
    Init(sn,1,variant&1,variant%3,0,variant);
    BG2HOFS_copy2=0;BG2VOFS_copy2=0x80;
    link_x_coord=0x40;link_y_coord=0x100;
    submodule_index=8;WORD(g_ram[0x1e83])=0x700;g_ram[0x2b2]=0;
    int j=Sprite_AstSpawnScripted(0,0x16);assert(j>=0);
    Sprite_SetX(j,0x58+(variant&3)*8);Sprite_SetY(j,0x90+(variant>>2)*8);
    sprite_x_subpixel[j]=variant*17;sprite_y_subpixel[j]=255-variant*17;
    sprite_subtype2[j]=21;Seed(sn);
    for(tick=0;sprite_subtype2[j]==21;tick++) {
      if(tick>=512){fprintf(stderr,"elder timeout variant=%u position=%04x,%04x waypoint=%u active=%u\n",variant,Sprite_GetX(j),Sprite_GetY(j),sprite_E[j],sprite_state[j]);abort();}frame_counter=sn->ram[0x1a]=tick;
      assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);
    }
    assert(sprite_subtype2[j]==20&&sprite_E[j]==3);
    assert(Sprite_GetX(j)==0x70&&Sprite_GetY(j)==0x140);
  }
  printf("elder movement sequences=16 frames=%u\n",cases-move_start);
  unsigned zelda_start=cases;
  for (variant=0;variant<16;variant++) {
    Init(sn,1,variant&1,variant%3,0,variant);
    BG2HOFS_copy2=0;BG2VOFS_copy2=0x80;
    link_x_coord=0x40;link_y_coord=0x100;
    submodule_index=8;WORD(g_ram[0x1e83])=0x700;g_ram[0x2b2]=0;
    int j=Sprite_AstSpawnScripted(0,0x76);assert(j>=0);
    Sprite_SetX(j,0x58+(variant&3)*8);Sprite_SetY(j,0x90+(variant>>2)*8);
    sprite_x_subpixel[j]=variant*17;sprite_y_subpixel[j]=255-variant*17;
    sprite_ai_state[j]=19;sprite_D[j]=variant%4;Seed(sn);
    for(tick=0;sprite_ai_state[j]!=11;tick++) {
      assert(tick<2048);frame_counter=sn->ram[0x1a]=tick;
      assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);
    }
    assert(Sprite_GetX(j)==0x70&&Sprite_GetY(j)==0x140);
  }
  printf("zelda movement sequences=16 frames=%u\n",cases-zelda_start);
  // Original witch stirring renderer: all graphics, both orientations,
  // floor/OAM order, and edge positions. Call the actual local RTS routine.
  unsigned witch_start=cases;
  for (unsigned dir=0;dir<4;dir++)for(unsigned g=0;g<8;g++)for(variant=0;variant<48;variant++) {
    Init(sn,1,variant&1,variant%3,0,variant);
    witch_slot=variant%16;
    for(unsigned i=witch_slot+1;i<16;i++)sprite_state[i]=9;
    int j=Sprite_AstSpawnScripted(0,0x36);assert(j==(int)witch_slot);
    sprite_D[j]=dir;sprite_graphics[j]=g;sprite_floor[j]=(variant>>1)&1;
    static const int dx[]={0x70,0,0xff,0x100,-1,-32,0x110,0x130};
    static const int dy[]={0x78,0,0xff,-8,0xf0,0x100};
    Sprite_SetX(j,BG2HOFS_copy2+dx[variant%8]);Sprite_SetY(j,BG2VOFS_copy2+dy[variant/8]);
    cur_sprite_x=Sprite_GetX(j);cur_sprite_y=Sprite_GetY(j);
    sprite_z[j]=variant%7;sprite_oam_flags[j]=variant&15;sprite_obj_prio[j]=0x20;
    oam_cur_ptr=0x840;oam_ext_cur_ptr=0xa30;
    oam_region_base[1]=0x80;oam_region_base[2]=0x100;
    WORD(g_ram[4])=variant*0x101;
    Seed(sn);assert(Sprite_AstDrawWitch(j));
    // Reference local call requires sprite slot X, unlike the main wrapper.
    Run(sn,witch_entry,0x8000,true);
  }
  printf("witch renderer cases=%u\n",cases-witch_start);
  unsigned barrier_start=cases, contacts=0, blinks=0;
  for(unsigned shape=1;shape<=31;shape++)for(variant=0;variant<128;variant++) {
    Init(sn,1,0,0,0,variant);witch_slot=15;
    int j=Sprite_AstSpawnScripted(0,0x36);assert(j==15);
    Sprite_SetX(j,0x180);Sprite_SetY(j,0x280);
    sprite_flags4[j]=shape;sprite_floor[j]=(variant>>6)&1;
    sprite_z[j]=variant%8;countdown_for_blink=variant&1?0:4;
    static const int off[]={-40,-16,-8,0,8,16,40,128};
    link_x_coord=0x180+off[variant&7];link_y_coord=0x280+off[(variant>>3)&7];
    link_x_coord_prev=0x180+off[(variant+3)&7];link_y_coord_prev=0x280+off[((variant>>3)+3)&7];
    Seed(sn);bool contact;assert(Sprite_AstBarrierContact(j,&contact));Run(sn,0x86e2ff,0,false);
    assert(contact==!!(cpu_getFlags(sn->cpu)&1));contacts+=contact;blinks+=countdown_for_blink==0x3a;
  }
  assert(contacts&&blinks);printf("barrier cases=%u contacts=%u blinks=%u\n",cases-barrier_start,contacts,blinks);
  unsigned active_start=cases, rollbacks=0, cancels=0;
  for(variant=0;variant<16;variant++) {
    Init(sn,1,variant&1,variant%3,0,variant);
    submodule_index=8;WORD(g_ram[0x1e83])=0x700;g_ram[0x2b2]=0;
    int j=Sprite_AstSpawnScripted(0,0x36);assert(j>=0);
    Sprite_SetX(j,0x180);Sprite_SetY(j,0x280);sprite_D[j]=variant%4;sprite_floor[j]=variant&1;
    link_x_coord_prev=0x150;link_y_coord_prev=0x250;
    if(variant&2){link_x_coord=0x180;link_y_coord=0x280;}
    if(variant&4){link_x_coord_prev=0x180;link_y_coord_prev=0x280;}
    if(variant&8){link_is_running=1;ancilla_type[4]=0x1e;g_ram[0x32c]=0x77;}
    Seed(sn);
    for(tick=0;tick<512;tick++){
      frame_counter=sn->ram[0x1a]=tick;
      uint16 oldx=link_x_coord,oldy=link_y_coord;bool running=link_is_running;
      assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);
      rollbacks+=oldx!=link_x_coord||oldy!=link_y_coord;cancels+=running&&!link_is_running;
    }
  }
  assert(rollbacks&&cancels);printf("witch active sequences=16 frames=%u rollbacks=%u dash_cancels=%u\n",cases-active_start,rollbacks,cancels);
  // A hookshot in flight also engages a separate player-OAM path; exercise
  // the actual witch actor entry independently of that unverified consumer.
  unsigned hook_start=cases, hook_cancels=0;
  for(variant=0;variant<32;variant++) {
    Init(sn,1,0,variant%3,0,variant);witch_slot=15;
    int j=Sprite_AstSpawnScripted(0,0x36);assert(j==15);
    submodule_index=8;Sprite_SetX(j,0x180);Sprite_SetY(j,0x280);sprite_D[j]=variant%4;
    cur_sprite_x=Sprite_GetX(j);cur_sprite_y=Sprite_GetY(j);
    sprite_obj_prio[j]=0x20;oam_cur_ptr=0x840;oam_ext_cur_ptr=0xa30;
    oam_region_base[1]=0x80;oam_region_base[2]=0x100;
    link_x_coord=0x180;link_y_coord=0x280;link_x_coord_prev=0x150;link_y_coord_prev=0x250;
    related_to_hookshot=1;ancilla_type[variant%5]=0x1f;
    if(variant&8){link_is_running=1;g_ram[0x32c]=0x77;}
    frame_counter=(variant&16)?0:1;byte_7E0FA1=variant*11;
    Seed(sn);SpriteActive_Main(j);Run(sn,witch_actor,0,false);hook_cancels+=!related_to_hookshot;
  }
  assert(hook_cancels);printf("witch hookshot cases=%u cancellations=%u\n",cases-hook_start,hook_cancels);
  unsigned sword_start=cases;
  for(unsigned type=0;type<3;type++)for(variant=0;variant<8;variant++) {
    Init(sn,1,variant&1,variant%3,0,variant);submodule_index=8;WORD(g_ram[0x1e83])=0x700;
    BG2HOFS_copy2=BG2VOFS_copy2=0;link_x_coord=0x60;link_y_coord=0x60;
    if(type==2) Ancilla_AstEndingEffect(tables.effect_pflags);
    else {
      int j=Sprite_AstSpawnScripted(0,type?0x62:0xe8);assert(j>=0);
      Sprite_SetX(j,0x70);Sprite_SetY(j,0x72);sprite_subtype2[j]=type?0:1;
      sprite_A[j]=type?0:(variant&1)*4;
    }
    if(type==1) {
      // An unrelated A press or a press before the acquisition threshold
      // must not enter the unsupported inventory-acquisition branch.
      if(variant&2)g_ram[0xf36e]=0x58;
      filtered_joypad_L=0x80;
    }
    Seed(sn);
    for(tick=0;tick<256;tick++) {
      frame_counter=sn->ram[0x1a]=tick;
      assert(ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));Run(sn,0x9ccad6,0,false);
    }
  }
  printf("sword/effect calls=%u\n",cases-sword_start);
  // Unimplemented loader/terminal entries are rejected without mutation.
  Init(sn,1,0,0,0,0);submodule_index=4;Seed(sn);
  assert(!ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));assert(!memcmp(g_ram,sn->ram,0x20000));
  submodule_index=0x24;Seed(sn);assert(!ZeldaAstEndingRunLocalFrame(&tables,&poses,NULL));assert(!memcmp(g_ram,sn->ram,0x20000));
  printf("week=%u isolated=%u scenes=%u scene_frames=%u poses=12 pose_frames=%u calls=%u instructions=%llu\n",week,isolated,sequences,frames,move_start-pose_start,cases,steps);
  snes_free(sn);
}
