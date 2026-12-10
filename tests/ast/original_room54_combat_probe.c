#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
// Test-only mapping of the documented original broadcast save window.
// Never maps other broadcast devices or claims full hardware emulation.
static bool original_map;
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (supplement && bank >= 0x4a && bank <= 0x4f && addr >= 0x8000) return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) return c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000];
  return __real_cart_read(c, bank, addr);
}
void __wrap_cart_write(Cart *c, uint8_t bank, uint16_t addr, uint8_t v) {
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) { c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000] = v; return; }
  __real_cart_write(c, bank, addr, v);
}
#include "src/ending.h"
#include "src/misc.h"
#include "src/dungeon.h"
#include "src/load_gfx.h"
#include "src/nmi.h"
#include "src/messaging.h"
#include "src/overworld.h"
#include "src/player.h"
// Supply external counter samples independently to the original
// $213C read and the native AST counter-source API. No reference state is
// read by the native callback. The fixture is not physical PPU timing.
static uint8 samples[2];
static unsigned native_samples, reference_samples;
static bool patrol, moving_attack, progression, broadcast, bow_route;
static unsigned patrol_seed;
static uint8 PatrolSample(unsigned index) { return (uint8)(index * 73 + patrol_seed); }
static uint8 SampleCounter(void *unused) {
  if (patrol) return PatrolSample(native_samples++);
  if ((progression || broadcast || bow_route) && native_samples >= 2) return (uint8)(native_samples++ * 73 + 29);
  assert(native_samples < 2);
  return samples[native_samples++];
}
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  if (adr == 0x3c && patrol) return PatrolSample(reference_samples++);
  if (adr == 0x3c && reference_samples < 2)
    return samples[reference_samples++];
  if (adr == 0x3c && (progression || broadcast || bow_route)) return (uint8)(reference_samples++ * 73 + 29);
  return __real_ppu_read(p, adr);
}
static unsigned ScoreGoal(void) {
  return WORD(g_ram[0xf360]) | ((unsigned)g_ram[0xf362] << 16);
}
static unsigned DisplayedScore(void) {
  return WORD(g_ram[0xf363]) | ((unsigned)g_ram[0xf365] << 16);
}
int main(int argc, char **argv) {
  assert(argc==6 || argc==7);
  bool ether = !strcmp(argv[5], "broadcast-ether");
  broadcast = ether || !strcmp(argv[5], "broadcast-bombos");
  bool potion = !strncmp(argv[5], "potion-", 7);
  unsigned potion_kind = potion ? atoi(argv[5]+7) : 0;
  assert(!potion || potion_kind==3 || potion_kind==4 || potion_kind==5 || potion_kind==9);
  bool power_expiry = !strcmp(argv[5], "power-expiry");
  bow_route = !strcmp(argv[5], "bow-route");
  bool acquisition = !strcmp(argv[5], "acquisition");
  bool basement_route = !strcmp(argv[5], "basement-route");
  bool stalfos_route = basement_route || !strcmp(argv[5], "stalfos-route");
  bool bomb_route = stalfos_route || !strcmp(argv[5], "bomb-route");
  bool recovery = !strcmp(argv[5], "death-recovery");
  progression = bomb_route || recovery || acquisition || !strcmp(argv[5], "progression");
  moving_attack = !strcmp(argv[5], "moving-attack");
  patrol = moving_attack || !strncmp(argv[5], "patrol-", 7);
  if (patrol) {
    patrol_seed = moving_attack ? 29 : atoi(argv[5] + 7);
    assert(patrol_seed <= 255);
  }
  bool contact = patrol || !strcmp(argv[5], "contact");
  bool no_source = !strcmp(argv[5], "no-source");
  unsigned expected_drop_mask = 0, expected_score = 0;
  if (bow_route || broadcast || potion || power_expiry || progression || !strcmp(argv[5], "sword")) {
    samples[0] = samples[1] = 255; expected_drop_mask = 3; expected_score = 6;
  } else if (!strcmp(argv[5], "right-only")) {
    samples[0] = 0; samples[1] = 1; expected_drop_mask = 2; expected_score = 5;
  } else if (!strcmp(argv[5], "left-only")) {
    samples[0] = samples[1] = 1; expected_drop_mask = 1; expected_score = 5;
  } else if (!strcmp(argv[5], "no-drop")) {
    samples[0] = 1; samples[1] = 0;
  } else assert(contact || no_source);
  bool boundary_test = argc==7 && !strcmp(argv[6], "boundary");
  assert(argc==6 || boundary_test);
  size_t os,as; uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week==1);
  if (!assets || !ZeldaInstallAssetPack(assets,as)) abort();
  ZeldaInitializeAst();
  if (!g_zenv.sram || g_zenv.sram_size != 0x4000) abort();
  ZeldaSetLanguage(NULL);
  if (!Sprite_ConfigureAst(orig,os,week,false) ||
      !ZeldaConfigureAstCampaign(orig,os,week) || !ZeldaAstOriginalCampaign()) abort();
  size_t fs; supplement=ReadWholeFile(argv[4],&fs);
  if (!supplement || !ZeldaConfigureAstDungeonFloors(supplement,fs)) abort();
  static const unsigned starts[]={0xcee6,0xdd8a,0xe0a0,0xe721}, ends[]={0xd1ba,0xe05e,0xe374,0xe9f5};
  unsigned start=starts[week-1], end=ends[week-1];
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); original_map=true; cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,identity,fixture,frame,steps,wram_raw,wram_outside_scratch,player_oam_scratch,sram,vram,cgram,oam,ref_pc,module,submodule,route,input,previous_x,previous_y,native_x,native_y,reference_x,reference_y,player_state,sleep_state,sleep_timer,pose,text_state,message_module,message_index,immobilized,item_pose,free_frames");
  const unsigned id=1, f=2;
  {
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); memset(g_ram,0,0x20000); memset(g_zenv.sram,0,0x4000);
    g_ram[0x11]=2;g_ram[0xb0]=6; g_ram[0x40c]=0xff;
    g_ram[0x1fff0]=0x20;g_ram[0x1fff1]=0x11;g_ram[0x1fff2]=0x34;g_ram[0x1fff3]=0x12;g_ram[0x1fff9]=19;g_ram[0x1ffff]=(f&1)?55:21;
    uint8 *s=g_zenv.sram;
    if(f) {
      for(unsigned i=0;i<0x500;i++) {s[0x2000+i]=(uint8)(i*13+7);s[0x2500+i]=(uint8)(i*3+11);}
      s[0x23e3]=0xaa;s[0x23e4]=0x55;s[0x240e]=(week-1)*2;s[0x240f]=0;
      memcpy(s+0x2410,g_ram+0x1fff0,4);s[0x2414]=g_ram[0x1fff9];s[0x24ff]=6;
      if(f==2)s[0x240e]^=2;
      if(f==3)s[0x2410]^=1;
      if(f==4)s[0x2411]-=2;
      if(f==5)s[0x2414]^=1;
      if(f==6)s[0x23e3]=0;
      if(f==7){s[0x240e]^=2;s[0x28c8]=1;s[0x28c9]=0;}
    }
    s[0x2416]=id;s[0x2417]=0;s[0x1c]=f&1;
    memcpy(ref_ram,g_ram,0x20000);memcpy(sn->cart->ram,s,0x4000);
    Cpu *c=sn->cpu;c->k=0x8c;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;while(c->k!=0x8c || c->pc!=end){assert(++steps<300000);cpu_runOpcode(c);while(sn->dma->dmaBusy) dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
    Module00_Intro();
    assert(g_ram[0x10]==1 && !g_ram[0x11] && !g_zenv.ast_intro_save_pending && !g_zenv.ast_intro_presentation_pending);
    // Independently choose valid equipment values for the world-load fixture.
    // No memory is copied from reference to native after either starts.
    g_ram[0xf359]=ref_ram[0xf359]=2;
    g_ram[0xf35a]=ref_ram[0xf35a]=f%4;
    g_ram[0xf35b]=ref_ram[0xf35b]=0; // original shield loader uses a word index
    g_ram[0xf354]=ref_ram[0xf354]=f%3; // valid glove palette index
    // Explicit valid original inventory/HUD/route state on both sides;
    // the warm-save fuzz fixtures are not valid inventories as a whole.
    for(unsigned i=0;i<20;i++)g_ram[0xf340+i]=ref_ram[0xf340+i]=0;
    g_ram[0xf340]=ref_ram[0xf340]=f%5;g_ram[0xf349]=ref_ram[0xf349]=1;
    g_ram[0xf36e]=ref_ram[0xf36e]=80;g_ram[0xf36f]=ref_ram[0xf36f]=f*8;
    g_ram[0xf370]=ref_ram[0xf370]=f*16;g_ram[0xf379]=ref_ram[0xf379]=f*4;
    g_ram[0xf371]=ref_ram[0xf371]=f&1?255:f;
    g_ram[0xf37b]=ref_ram[0xf37b]=0x40;
    // Valid original refill/upgrade inputs, not arbitrary warm-save fuzz bytes.
    for(unsigned j=0xf372;j<=0xf378;j++)g_ram[j]=ref_ram[j]=0;
    g_ram[0xf360]=ref_ram[0xf360]=0x35;g_ram[0xf361]=ref_ram[0xf361]=0x42;g_ram[0xf362]=ref_ram[0xf362]=0;
    g_ram[0xf363]=ref_ram[0xf363]=0x35;g_ram[0xf364]=ref_ram[0xf364]=0x42;g_ram[0xf365]=ref_ram[0xf365]=0;
    g_ram[0x202]=ref_ram[0x202]=f;g_ram[0x203]=ref_ram[0x203]=0;
    if (bow_route) { // Warm-save bow selection; no injection after initialization.
      g_ram[0x202]=ref_ram[0x202]=1;
    }
    if(bomb_route || recovery){ // Warm-save bomb ownership; controller-only after initialization.
      g_ram[0xf342]=ref_ram[0xf342]=4;g_ram[0x202]=ref_ram[0x202]=3;
      if(stalfos_route) g_ram[0xf36f]=ref_ram[0xf36f]=80;
    }
    if(power_expiry) WORD(g_ram[0x2b6])=WORD(ref_ram[0x2b6])=512;
    if(potion){
      // Warm-save bottle ownership only; all subsequent use is controller driven.
      g_ram[0xf34e]=ref_ram[0xf34e]=1;
      for(unsigned k=0;k<4;k++)g_ram[0xf35c+k]=ref_ram[0xf35c+k]=k?0:potion_kind;
      g_ram[0x202]=ref_ram[0x202]=15;
    }
    for(unsigned i=0;i<8;i++)g_ram[0x4cb+i]=ref_ram[0x4cb+i]=i&1?0:2*(i/2);
    g_ram[0xf3cc]=ref_ram[0xf3cc]=1;
    g_ram[0x1b]=ref_ram[0x1b]=1;
    g_ram[0x10a]=ref_ram[0x10a]=0;g_ram[0x4aa]=ref_ram[0x4aa]=0;
    g_ram[0x95]=ref_ram[0x95]=0;g_ram[0xf3ca]=ref_ram[0xf3ca]=f;
    g_ram[0xf3c8]=ref_ram[0xf3c8]=1;
    // Set legal entrance inputs on both sides; select normal and both starting branches.
    WORD(which_entrance)=2;WORD(ref_ram[0x10e])=2;
    WORD(g_ram[0xf3ce])=WORD(ref_ram[0xf3ce])=f%3==1?4:0;
    WORD(death_var4)=WORD(ref_ram[0x4aa])=0;
    for(unsigned i=0;i<32;i++)g_ram[0xf37e + i]=ref_ram[0xf37e + i]=i%10;
    // Select a documented no-bank-upload input state before dispatch. Start
    // entrances set the queued track to zero, which is safe when the indoor
    // bank is already selected. This is not a cold audio boot test.
    g_ram[0x132]=ref_ram[0x132]=0xff;
    g_ram[0x136]=ref_ram[0x136]=1;
    if (week==4) g_ram[0xf3c8]=ref_ram[0xf3c8]=1;
    bool is_overworld = g_ram[0xf3cc] && !g_ram[0x1b];
    bool is_temp = !g_ram[0xf3cc] && !mosaic_level && (!death_var5 || death_var4);
    AstWorldLoadRoute route = is_overworld ? kAstWorldLoad_Overworld : is_temp ? kAstWorldLoad_DungeonTemporaryEntrance : kAstWorldLoad_Dungeon;
    unsigned boundary = is_overworld ? 0x820c : is_temp ? 0x8235 : 0x8397;
    c->k=0x82;c->pc=0x8186;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    steps=0;
    while(c->k!=0x82 || c->pc!=boundary || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
    Module_MainRouting();
    assert(!is_overworld && !g_ram[0xf3ce] && dungeon_room_index == 0x54);
    unsigned initial_popos=0;
    for (int k=0;k<16;k++) if (sprite_state[k] && sprite_type[k]==0x4f) initial_popos++;
    assert(initial_popos==6);
    // Bounded logical console frame. Synthetic reset/pre-frame state is
    // assigned independently; no copying reference output into the native engine.
    animated_tile_data_src=WORD(ref_ram[0xadc])=0xa680;
    dma_source_addr_9=WORD(ref_ram[0xae0])=0xb280;
    dma_source_addr_14=WORD(ref_ram[0xae2])=0xb2e0;
    bg_tile_animation_countdown=WORD(ref_ram[0xc00d])=1;
    word_7EC013=WORD(ref_ram[0xc013])=1;
    WORD(g_ram[0x1fffa])=WORD(ref_ram[0x1fffa])=3600;
    // Start before the real minute-28 event; ordinary NMI advances the clock.
    if (broadcast) {
      g_ram[0x1ffff]=ref_ram[0x1ffff]=27;
      WORD(g_ram[0x1fffa])=WORD(ref_ram[0x1fffa])=ether?481:480;
    }
    unsigned m=g_ram[0x1ffff];
    WORD(g_ram[0x4d5])=WORD(ref_ram[0x4d5])=(m/10)*16+m%10;
    g_ram[0x12]=ref_ram[0x12]=1;
    // Earlier broadcast presentation pointer builder is outside the startup fixture.
    c->k=0x9c;c->pc=0xc097;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    unsigned ps=0;while(!(c->k==0x9c && c->pc==0xc0f9 && c->sp==0x1ff)) {assert(++ps<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    ZeldaAstBuildMessagePointers();
    c->k=0x8e;c->pc=0xa7b0;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    ps=0;while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x6b)) {assert(++ps<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    ZeldaAstBuildGlyphIndex();
    sn->astReference=true;
    // Real room construction and original placements; no teleport or actor
    // injections after the warm-save/equipment fixture above.
    unsigned last_frame=basement_route ? 10950 : stalfos_route ? 7300 : bow_route ? 1200 : recovery ? 3150 : broadcast ? (ether?810:1010) : bomb_route ? 3070 : potion || power_expiry ? 850 : progression ? 2900 : moving_attack ? 800 : patrol ? 1200 : contact ? 533 : no_source ? 519 : 655;
    if (patrol || (!contact && !no_source)) Sprite_SetAstCounterSource(SampleCounter, NULL);
    unsigned drop_mask=0, collected_mask=0, initial_score=ScoreGoal();
    bool landed=false, walked_after_landing=false;
    bool lifted=false, thrown=false, broken=false, scroll=false, shutter=false;
    unsigned hit_mask=0, dead_mask=0;
    unsigned patrol_starts[2]={0}, patrol_ends[2]={0}, patrol_moved[2]={0};
    unsigned moving_hit_mask=0;
    unsigned switch_frame=0, shutter_open_frame=0, return_frame=0, east_frame=0, key_frame=0, unlock_frame=0;
    unsigned active_east_mask=0, east_moved_mask=0;
    unsigned arrived_frame=0, return_started=0, returned_frame=0;
    unsigned chest_frame=0, message_frame=0, dismiss_frame=0, finish_frame=0, sword_frame=0, walk_frame=0;
    unsigned chest_score=0, potion_frame=0, potion_return=0, potion_walk=0;
    unsigned expired=0, spark_first=0, spark_last=0;
    unsigned bomb_placed=0, wall_opened=0, debris_started=0, debris_retired=0, passage_crossed=0;
    unsigned stalfos_hit=0, stalfos_death=0, stalfos_prize=0, stalfos_retired=0, stalfos_exit=0, stalfos_control=0;
    if(power_expiry) assert(WORD(g_ram[0x2b6])>0);
    unsigned bow_shots=0, bow_fired=0, bow_hit=0, bow_drop=0, bow_collect=0;
    unsigned bow_wall_ticks=0, bow_flight_ticks=0;
    uint8 initial_arrows=g_ram[0xf379];
    unsigned spell_start=0, spell_end=0, spell_walk=0, spell_affected=0;
    unsigned died=0, saved=0, recovered=0, recovery_walk=0;
    uint16 initial_deaths=WORD(g_ram[0xf3e5]);
    uint8 initial_keys=g_ram[0xf371];
    uint8 initial_health=g_ram[0xf36f];
    uint16 initial_damage=WORD(g_ram[0xf3ed]);
    for(unsigned frame=1;frame<=last_frame+boundary_test;frame++) {
    assert(g_ram[0x10]==3 || ((acquisition || potion || stalfos_route) && g_ram[0x10]==0xa) ||
        (recovery && (g_ram[0x10]==0xe || g_ram[0x10]==1)));
    uint16 input=frame<19 ? 0 : frame<60 ? 0x10 : frame<145 ? 0x40 :
        frame<195 ? 0x10 : frame==195 ? 0x100 : frame<230 ? 0 :
        frame==230 ? 0x100 : frame<260 ? 0 : frame<265 ? 0x40 :
        (contact ? frame<499 : frame<470) ? 0x10 :
        contact ? (frame>=502 && (!patrol || frame<534) ? 0x20 : moving_attack && frame>=541 && frame<581 ? 0x10 : moving_attack && frame>=581 && frame<584 ? 1 : moving_attack && frame>=680 && frame<710 ? 0x10 : moving_attack && frame>=710 && frame<722 ? 0x40 : moving_attack && frame>=740 && frame<755 ? 0x10 : 0) :
        frame<473 ? 1 : frame<560 ? 0 : frame<578 ? 0x10 :
        frame<586 ? 0x40 : frame<606 ? 0x80 : frame<620 ? 0x10 :
        frame<644 ? 0x40 : 0;
    if (progression && frame > 655) {
      // Walk to the hidden switch, lift its pot, throw it, then step on the switch.
      // Return through the south corridor, cross the hall and approach the
      // eastern chamber. Lift the blocking pot, then approach the north key door.
      input=frame<711 ? 0x20 : frame<771 ? 0x80 : frame<801 ? 0x20 :
        frame==801 || frame==837 ? 0x100 : frame<867 ? 0 : frame<901 ? 0x20 :
        frame<949 ? 0x40 : frame<1101 ? 0x20 : frame<1111 ? 0x40 : frame<1160 ? 0x20 :
        frame<1320 ? 0x80 : frame<1451 ? 0x10 : frame<1473 ? 0x20 : frame<1489 ? 0x80 :
        frame<1651 ? 0x10 : frame==1651 || frame==1686 ? 0x100 : frame<1720 ? 0 :
        frame<1737 ? 0x80 : frame<1951 ? 0x10 : frame==1951 || frame==1986 ? 0x100 :
        frame<2020 ? 0 : frame<2038 ? 0x10 : frame<2049 ? 0x40 : frame<2600 ? 0x10 : 0x20;
    }
    if (bow_route && frame>=460) {
      // Aim at the original room's western Popo, fire and collect its drop.
      // Later two shots deliberately hit walls and expire during normal play.
      input=frame<468?0x40:frame==469?0x10:frame==470?2:
        frame>=530&&frame<577?0x10:frame>=577&&frame<581?0x80:
        frame==660||frame==900?2:frame>=870&&frame<880?0x80:0;
    }
    if (power_expiry && frame>655) input=0;
    if (potion && frame>655)
      input=frame==660 ? 2 : frame>=820 && frame<835 ? 0x20 : 0;
    if(bomb_route && frame>=2486) {
      // Approach the actual left cracked wall in room $44, place the bomb,
      // retreat, then cross the passage after the debris retires.
      input=frame<2500?0x10:frame<2558?0x40:frame<2607?0x10:frame==2609?2:
        frame>=2618&&frame<2650?0x80:frame>=2860&&frame<2970?0x40:0;
    }
    if(stalfos_route && frame>=3070) {
      // Frozen controller replay through room $43: chest, Stalfos fight,
      // prize retirement, eastern shutter and transition to room $44.
      // The attack sequence was recorded from controller decisions, not
      // native/reference state injection. Apply identical inputs to both.
      static const struct {uint16 until, input;} replay[] = {
        {3410, 0x40},
        {3450, 0x0},
        {3490, 0x20},
        {3500, 0x0},
        {3520, 0x40},
        {3530, 0x0},
        {3550, 0x10},
        {3552, 0x0},
        {3553, 0x100},
        {3750, 0x0},
        {3751, 0x100},
        {3850, 0x0},
        {3884, 0x20},
        {3890, 0x0},
        {3900, 0x80},
        {3910, 0x0},
        {3930, 0x10},
        {3932, 0x0},
        {3933, 0x100},
        {4150, 0x0},
        {4151, 0x100},
        {4260, 0x0},
        {4276, 0x20},
        {4280, 0x0},
        {4310, 0x40},
        {4320, 0x0},
        {4385, 0x10},
        {4390, 0x0},
        {4420, 0x80},
        {4430, 0x0},
        {4720, 0x10},
        {4760, 0x0},
        {4803, 0x40},
        {4810, 0x0},
        {4827, 0x20},
        {4835, 0x0},
        {4836, 0x10},
        {4837, 0x0},
        {4838, 0x100},
        {5050, 0x0},
        {5051, 0x100},
        {5101, 0x0},
        {5115, 0x80},
        {5116, 0x0},
        {5117, 0x1},
        {5150, 0x0},
        {5164, 0x80},
        {5165, 0x0},
        {5166, 0x1},
        {5210, 0x0},
        {5211, 0x1},
        {5250, 0x0},
        {5251, 0x1},
        {5290, 0x0},
        {5291, 0x1},
        {5601, 0x0},
        {5613, 0x40},
        {5618, 0x20},
        {5620, 0x40},
        {5622, 0x20},
        {5623, 0x0},
        {5625, 0x40},
        {5627, 0x20},
        {5628, 0x0},
        {5630, 0x40},
        {5632, 0x20},
        {5633, 0x0},
        {5635, 0x40},
        {5637, 0x20},
        {5638, 0x0},
        {5640, 0x40},
        {5653, 0x20},
        {5654, 0x0},
        {5655, 0x20},
        {5660, 0x0},
        {5661, 0x1},
        {5662, 0x20},
        {5665, 0x0},
        {5672, 0x40},
        {6301, 0x0},
        {6315, 0x20},
        {6440, 0x40},
        {6601, 0x0},
        {6603, 0x20},
        {6605, 0x0},
        {6800, 0x40},
        {6901, 0x0},
        {7140, 0x80},
        {7301, 0x0},
      };
      input=0;
      for(unsigned j=0;j<sizeof(replay)/sizeof(replay[0]);j++)
        if(frame<replay[j].until){input=replay[j].input;break;}
    }
    if(recovery && frame>=2486) {
      // The same real dungeon route; intentionally remain close to the bomb.
      input=frame<2500?0x10:frame<2548?0x40:frame<2560?0x10:frame==2562?2:
          frame>=3020&&frame<3040?0x10:0;
    }
    if (acquisition && frame>=2486) {
      // Same naturally navigated dungeon route, then approach the real
      // eastern chest in room $44. A opens it and later dismisses the
      // actual dialogue. Walk away and swing the newly acquired sword.
      input=frame<2500 ? 0x10 : frame<2541 ? 0x40 : frame<2610 ? 0x10 :
          frame==2611 || frame==2800 ? 0x100 : frame>=2810 && frame<2840 ? 0x20 :
          frame==2842 ? 1 : 0;
      if (frame==2611) chest_score=WORD(g_ram[0xf3f5]) | ((unsigned)g_ram[0xf3f7]<<16);
    }
    if (broadcast && frame>=470) input = (ether ? frame>=650 && frame<675 : frame>=845 && frame<860) ? 0x20 : 0;
    if(basement_route) {
      // Frozen controller input only, captured from the natural basement route.
      static const struct {uint16 until, input;} replay[] = {
        {19, 0x0}, {60, 0x10}, {145, 0x40}, {195, 0x10}, {196, 0x100},
        {230, 0x0}, {231, 0x100}, {260, 0x0}, {265, 0x40}, {470, 0x10},
        {473, 0x1}, {560, 0x0}, {578, 0x10}, {586, 0x40}, {606, 0x80},
        {620, 0x10}, {644, 0x40}, {656, 0x0}, {711, 0x20}, {771, 0x80},
        {801, 0x20}, {802, 0x100}, {837, 0x0}, {838, 0x100}, {867, 0x0},
        {901, 0x20}, {949, 0x40}, {1101, 0x20}, {1111, 0x40}, {1160, 0x20},
        {1320, 0x80}, {1451, 0x10}, {1473, 0x20}, {1489, 0x80}, {1651, 0x10},
        {1652, 0x100}, {1686, 0x0}, {1687, 0x100}, {1720, 0x0}, {1737, 0x80},
        {1951, 0x10}, {1952, 0x100}, {1986, 0x0}, {1987, 0x100}, {2020, 0x0},
        {2038, 0x10}, {2049, 0x40}, {2500, 0x10}, {2558, 0x40}, {2607, 0x10},
        {2609, 0x0}, {2610, 0x2}, {2618, 0x0}, {2650, 0x80}, {2860, 0x0},
        {2970, 0x40}, {3070, 0x0}, {3410, 0x40}, {3450, 0x0}, {3490, 0x20},
        {3500, 0x0}, {3520, 0x40}, {3530, 0x0}, {3550, 0x10}, {3552, 0x0},
        {3553, 0x100}, {3750, 0x0}, {3751, 0x100}, {3850, 0x0}, {3884, 0x20},
        {3890, 0x0}, {3900, 0x80}, {3910, 0x0}, {3930, 0x10}, {3932, 0x0},
        {3933, 0x100}, {4150, 0x0}, {4151, 0x100}, {4260, 0x0}, {4276, 0x20},
        {4280, 0x0}, {4310, 0x40}, {4320, 0x0}, {4385, 0x10}, {4390, 0x0},
        {4420, 0x80}, {4430, 0x0}, {4720, 0x10}, {4760, 0x0}, {4803, 0x40},
        {4810, 0x0}, {4827, 0x20}, {4835, 0x0}, {4836, 0x10}, {4837, 0x0},
        {4838, 0x100}, {5050, 0x0}, {5051, 0x100}, {5101, 0x0}, {5115, 0x80},
        {5116, 0x0}, {5117, 0x1}, {5150, 0x0}, {5164, 0x80}, {5165, 0x0},
        {5166, 0x1}, {5210, 0x0}, {5211, 0x1}, {5250, 0x0}, {5251, 0x1},
        {5290, 0x0}, {5291, 0x1}, {5601, 0x0}, {5613, 0x40}, {5618, 0x20},
        {5620, 0x40}, {5622, 0x20}, {5623, 0x0}, {5625, 0x40}, {5627, 0x20},
        {5628, 0x0}, {5630, 0x40}, {5632, 0x20}, {5633, 0x0}, {5635, 0x40},
        {5637, 0x20}, {5638, 0x0}, {5640, 0x40}, {5653, 0x20}, {5654, 0x0},
        {5655, 0x20}, {5660, 0x0}, {5661, 0x1}, {5662, 0x20}, {5665, 0x0},
        {5672, 0x40}, {6301, 0x0}, {6315, 0x20}, {6440, 0x40}, {6601, 0x0},
        {6603, 0x20}, {6605, 0x0}, {6800, 0x40}, {6901, 0x0}, {7140, 0x80},
        {7301, 0x0}, {7426, 0x80}, {7430, 0x0}, {7600, 0x10}, {7701, 0x0},
        {7727, 0x80}, {7730, 0x0}, {7800, 0x10}, {8001, 0x0}, {8124, 0x80},
        {8180, 0x20}, {8280, 0x80}, {8501, 0x0}, {8513, 0x20}, {8650, 0x80},
        {8801, 0x0}, {8830, 0x80}, {8837, 0x0}, {8839, 0x20}, {8840, 0x0},
        {8841, 0x1}, {8847, 0x0}, {8848, 0x20}, {8859, 0x80}, {8860, 0x0},
        {8861, 0x1}, {8868, 0x0}, {8885, 0x80}, {8900, 0x0}, {8901, 0x1},
        {8907, 0x0}, {8908, 0x80}, {8930, 0x20}, {8940, 0x0}, {8941, 0x1},
        {8952, 0x0}, {8953, 0x20}, {8976, 0x80}, {8980, 0x0}, {8981, 0x1},
        {8986, 0x0}, {8990, 0x80}, {9018, 0x20}, {9020, 0x0}, {9021, 0x1},
        {9026, 0x0}, {9031, 0x20}, {9073, 0x80}, {9089, 0x0}, {10201, 0x80},
        {10233, 0x10}, {10400, 0x80}, {10601, 0x0}, {10639, 0x20}, {10640, 0x0},
        {10641, 0x100}, {10675, 0x0}, {10676, 0x100}, {10720, 0x0}, {10750, 0x20},
        {10951, 0x0},
      };
      for(unsigned j=0;j<sizeof(replay)/sizeof(replay[0]);j++)
        if(frame<replay[j].until){input=replay[j].input;break;}
    }
    uint16 reversed=0,bits=input;
    for(unsigned i=0;i<16;i++,bits>>=1)reversed=(reversed<<1)|(bits&1);
    sn->portAutoRead[0]=reversed;
    // Actual main-loop body, from JSR $8A55 after CLI, to wait loop.
    c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    steps=0;
    while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
      assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
    }
    // NMI interrupt with a synthetic stack frame at the main-loop wait PC.
    c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
    while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
      assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
    }
    // Only bypass the reference-attachment gate for this independently
    // constructed fixture, not in the production path.
    g_zenv.ast_reference_seeded=true;
    uint16 prev_x=link_x_coord,prev_y=link_y_coord;
    uint8 prev_ai[2], prev_state[2];
    uint16 prev_sx[2], prev_sy[2];
    for (int k=0;k<2;k++) {
      prev_ai[k]=sprite_ai_state[k]; prev_state[k]=sprite_state[k];
      prev_sx[k]=sprite_x_lo[k]|sprite_x_hi[k]<<8;
      prev_sy[k]=sprite_y_lo[k]|sprite_y_hi[k]<<8;
    }
    if (boundary_test && frame==last_frame+1) {
      fprintf(stderr,"EXPECTED_GUARD,%s,%u\n",argv[5],frame);
      fflush(stderr);
    }
    ZeldaRunFrameInternal(input,1);
    if (boundary_test && frame==last_frame+1) return 2;
    if (bow_route) {
      if (g_ram[0xf379]!=initial_arrows-bow_shots) {
        assert(g_ram[0xf379]==initial_arrows-bow_shots-1);
        if(!bow_fired)bow_fired=frame;
        bow_shots++;
      }
      for(int k=0;k<5;k++) {
        if(ancilla_type[k]==9)bow_flight_ticks++;
        if(ancilla_type[k]==10 && ancilla_S[k]==0 && !bow_hit)bow_hit=frame;
        if(ancilla_type[k]==10 && ancilla_S[k]==255)bow_wall_ticks++;
      }
      if(bow_hit && !bow_drop && sprite_type[0]>=0xd9 && sprite_type[0]<=0xdb && sprite_state[0]==9)bow_drop=frame;
      if(bow_drop && !bow_collect && !sprite_state[0])bow_collect=frame;
    }
    if(stalfos_route && frame>=5100){
      if(!stalfos_hit && dungeon_room_index==0x43 && sprite_type[0]==0xa7 && sprite_hit_timer[0])stalfos_hit=frame;
      if(!stalfos_death && dungeon_room_index==0x43 && sprite_type[0]==0xa7 && sprite_state[0]==6)stalfos_death=frame;
      if(stalfos_death && !stalfos_prize && dungeon_room_index==0x43 && sprite_state[0]==9 && sprite_type[0]!=0xa7)stalfos_prize=frame;
      if(stalfos_prize && !stalfos_retired && dungeon_room_index==0x43 && !sprite_state[0])stalfos_retired=frame;
      if(stalfos_retired && !stalfos_exit && dungeon_room_index==0x44)stalfos_exit=frame;
      if(stalfos_exit && !stalfos_control && main_module_index==3 && !submodule_index)stalfos_control=frame;
    }
    if(bomb_route && frame>=2486){
      if(!bomb_placed && ancilla_type[1]==7){bomb_placed=frame;assert(g_ram[0xf342]==3);}
      if(!wall_opened && (dung_door_opened&0x2000)){wall_opened=frame;assert(bomb_placed);}
      if(!debris_started && ancilla_type[1]==8){debris_started=frame;assert(wall_opened);}
      if(debris_started && !debris_retired && !ancilla_type[1])debris_retired=frame;
      if(!passage_crossed && debris_retired && link_x_coord<0x900)passage_crossed=frame;
    }
    if(recovery){
      if(!died && main_module_index==0xe){died=frame;assert(!g_ram[0xf36f]);}
      if(died && !saved && main_module_index==1){
        saved=frame;assert(g_ram[0xf36f]==48 && WORD(g_ram[0xf3e5])==(uint16)(initial_deaths+1));
        assert(WORD(s[0x23e5])==WORD(g_ram[0xf3e5]) && (WORD(s[2])^WORD(s[4]))==0xffff);
      }
      if(saved && !recovered && main_module_index==3 && !submodule_index){
        recovered=frame;assert(dungeon_room_index==0x54 && g_ram[0xf36f]==48);
      }
      if(recovered && !recovery_walk && frame>=3020 && (link_y_coord!=prev_y||link_x_coord!=prev_x)) recovery_walk=frame;
    }
    if (progression && frame > 655) {
      // Original pot at tilemap byte offset $0C30 conceals a toggle plate.
      if (!switch_frame && dung_bg2_attr_table[0x0c30 / 2] == 0x23) switch_frame=frame;
      if (switch_frame && !shutter_open_frame && !dung_flag_trapdoors_down && (dung_door_opened_incl_adjacent & 0x40)) shutter_open_frame=frame;
      if (shutter_open_frame && !return_frame && submodule_index==1 && link_direction_facing==2) return_frame=frame;
      if (return_frame && !east_frame && submodule_index==1 && link_direction_facing==0 && link_x_coord>=0x900) east_frame=frame;
      for (int k=2;k<6;k++) if (sprite_type[k]==0x4f && sprite_state[k]==9) {
        if (sprite_ai_state[k]) active_east_mask |= 1u<<k;
        if (sprite_ai_state[k]==2) east_moved_mask |= 1u<<k;
      }
      if (!arrived_frame && dungeon_room_index==0x44 && submodule_index==0) arrived_frame=frame;
      if (arrived_frame && !return_started && dungeon_room_index==0x54 && submodule_index==2) return_started=frame;
      if (return_started && !returned_frame && dungeon_room_index==0x54 && submodule_index==0) returned_frame=frame;
      if (!key_frame && g_ram[0xf371] < initial_keys) key_frame=frame;
      if (key_frame && !unlock_frame && (dung_door_opened & 0x8000) && submodule_index==0) unlock_frame=frame;
    }
    if (contact && frame>=499 && link_player_handler_state==kPlayerState_Ground) {
      if (landed && (link_x_coord!=prev_x || link_y_coord!=prev_y)) walked_after_landing=true;
      landed=true;
    }
    for (int k=0;k<2;k++) {
      if (sprite_state[k]==9 && sprite_type[k]>=0xd9 && sprite_type[k]<=0xdb) drop_mask |= 1u<<k;
      if ((drop_mask & (1u<<k)) && !sprite_state[k]) collected_mask |= 1u<<k;
    }
    if (patrol) for (int k=0;k<2;k++) {
      if (prev_state[k]==9 && sprite_state[k]==9 && sprite_type[k]==0x4f) {
        patrol_starts[k] += prev_ai[k]==1 && sprite_ai_state[k]==2;
        patrol_ends[k] += prev_ai[k]==2 && sprite_ai_state[k]==0;
        patrol_moved[k] += prev_ai[k]==2 && (prev_sx[k]!=(sprite_x_lo[k]|sprite_x_hi[k]<<8) || prev_sy[k]!=(sprite_y_lo[k]|sprite_y_hi[k]<<8));
        if (sprite_hit_timer[k] && prev_ai[k]==2) moving_hit_mask |= 1u<<k;
      }
    }
    if (acquisition && frame>=2611) {
      if (!chest_frame && item_receipt_method==1) {
        chest_frame=frame;
        assert(dungeon_room_index==0x44 && link_sword_type==1 && link_receiveitem_index==0);
        assert(dung_savegame_state_bits&0x200);
        const uint8 *award=orig+9*0x8000+0x67d;
        unsigned addr=award[0]|award[1]<<8;
        unsigned item_award=WORD(orig[10*0x8000+addr-0x8000]);
        assert((WORD(g_ram[0xf3f5]) | ((unsigned)g_ram[0xf3f7]<<16))==chest_score+50+item_award);
      }
      if (chest_frame && !message_frame && main_module_index==0xa) {
        message_frame=frame;assert(dialogue_message_index==0x42);
      }
      if (message_frame && !dismiss_frame && main_module_index==3) dismiss_frame=frame;
      if (dismiss_frame && !finish_frame && !flag_is_link_immobilized) {
        finish_frame=frame;assert(!item_receipt_method && s[0x2359]==1);
        assert((WORD(s[0x23f5]) | ((unsigned)s[0x23f7]<<16))== (WORD(g_ram[0xf3f5]) | ((unsigned)g_ram[0xf3f7]<<16)));
        assert((WORD(s[2])^WORD(s[4]))==0xffff);
        for(int k=0;k<5;k++)assert(ancilla_type[k]!=0x22);
      }
      if (finish_frame && !walk_frame && link_y_coord!=prev_y) walk_frame=frame;
      if (finish_frame && !sword_frame && button_b_frames>0 && button_b_frames<9) {
        sword_frame=frame;assert(link_sword_type==1);
      }
    }
    if (potion && frame>=660){
      if(!potion_frame && main_module_index==0xa){potion_frame=frame;assert(link_bottle_info[0]==2);}
      if(potion_frame && !potion_return && main_module_index==3)potion_return=frame;
      if(potion_return && !potion_walk && link_y_coord!=prev_y)potion_walk=frame;
    }
    if(power_expiry){
      if(!expired && !WORD(g_ram[0x2b6]))expired=frame;
      for(int k=0;k<5;k++)if(ancilla_type[k]==0x44){if(!spark_first)spark_first=frame;spark_last=frame;}
      if(expired && frame>expired+20)assert(spark_last<frame);
    }
    if (broadcast) {
      unsigned spell_state=ether?kPlayerState_Ether:kPlayerState_Bombos;
      if (!spell_start && link_player_handler_state==spell_state) spell_start=frame;
      if (spell_start && !spell_end && link_player_handler_state==kPlayerState_Ground) spell_end=frame;
      if (spell_end && !spell_walk && (link_x_coord!=prev_x || link_y_coord!=prev_y)) spell_walk=frame;
      for(int k=0;k<16;k++) if(sprite_type[k]==0x4f && sprite_state[k]==(ether?11:7)) spell_affected|=1u<<k;
    }
    assert(native_samples==reference_samples);
    scroll |= submodule_index==1;
    shutter |= submodule_index==5;
    for (int k=0;k<16;k++) {
      if (sprite_type[k]==0xec) {
        lifted |= sprite_state[k]==10;
        thrown |= sprite_state[k]==9 && lifted;
        broken |= sprite_state[k]==6 && thrown;
      }
      if (sprite_type[k]==0x4f) {
        if (sprite_hit_timer[k]) hit_mask |= 1u<<k;
        if (sprite_state[k]==6) dead_mask |= 1u<<k;
      }
    }
    unsigned raw=0,out=0,extra=0,sram=0;
    for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=ref_ram[i]){raw++; if(i>=16 && !(i>=0xbd && i<=0xcd) && !(route!=kAstWorldLoad_Overworld && ((i>=0x7c && i<=0x7f)||(i>=0xb7 && i<=0xb9))) && !(i>minsp && i<=0x1ff)){if(i==0x74 || i==0x75) extra++; else {out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}}
    for(unsigned i=0;i<0x4000;i++)if(s[i]!=sn->cart->ram[i]){sram++;fprintf(stderr,"SRAM %04x %02x %02x\n",i,s[i],sn->cart->ram[i]);}
    unsigned vram=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
    if(vram){unsigned n=0;for(unsigned i=0;i<0x8000;i++)if(g_zenv.ppu->vram[i]!=sn->ppu->vram[i]){if(n++<30)fprintf(stderr,"VRAM %04x %04x %04x\n",i,g_zenv.ppu->vram[i],sn->ppu->vram[i]);}fprintf(stderr,"VRAM diff words %u\n",n);}
    unsigned cgram=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
    unsigned oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%02x%04x,%u,%u,%u,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,f,frame,steps,raw,out,extra,sram,vram,cgram,oam,c->k,c->pc,g_ram[0x10],g_ram[0x11],route,input,prev_x,prev_y,link_x_coord,link_y_coord,WORD(ref_ram[0x22]),WORD(ref_ram[0x20]),link_player_handler_state,player_sleep_in_bed_state,link_countdown_for_dash,link_pose_during_opening,text_render_state,messaging_module,dialogue_message_index,flag_is_link_immobilized,link_pose_for_item,0);fflush(stdout);if(out || sram || vram || cgram || oam || ((acquisition || bomb_route || recovery || bow_route) && extra)) return 1;
    }
    assert(lifted && thrown && broken && scroll && shutter);
    if (bow_route) {
      fprintf(stderr,"BOW_FINAL,%u,%u,%u,%u,%u,%u,%u,%u\n",bow_shots,bow_fired,bow_hit,bow_drop,bow_collect,bow_flight_ticks,bow_wall_ticks,g_ram[0xf379]);
      assert(bow_shots==3 && bow_fired==487 && bow_hit==498 && bow_drop==526 && bow_collect==568);
      assert(bow_flight_ticks && bow_wall_ticks && g_ram[0xf379]==initial_arrows-3);
      for (int k=0;k<5;k++)assert(ancilla_type[k]!=9 && ancilla_type[k]!=10);
      assert(hit_mask==1 && dead_mask==1 && drop_mask==1 && collected_mask==1 && ScoreGoal()==initial_score+5 && DisplayedScore()==ScoreGoal());
      assert(main_module_index==3 && !submodule_index);
    } else if (recovery) {
      fprintf(stderr,"RECOVERY_FINAL,%u,%u,%u,%u,%04x,%u,%u\n",died,saved,recovered,recovery_walk,dungeon_room_index,g_ram[0xf36f],g_ram[0xf342]);
      assert(died && died<saved && saved<recovered && recovered<recovery_walk);
      assert(main_module_index==3 && !submodule_index && g_ram[0xf36f]==48 && g_ram[0xf342]==3);
      assert(g_ram[0xf371]==initial_keys-1 && WORD(g_ram[0xf3e5])==(uint16)(initial_deaths+1));
    } else if (broadcast) {
      assert(spell_start==(ether?482:481) && spell_end==(ether?640:840));
      assert(spell_walk>spell_end && spell_affected==3 && main_module_index==3 && !submodule_index);
      assert(link_player_handler_state==kPlayerState_Ground && !flag_custom_spell_anim_active);
      if (!ether) assert(sprite_type[0]!=0x4f && sprite_state[1]==0);
      fprintf(stderr,"BROADCAST_FINAL,%s,%u,%u,%u,%u,%u,%u\n",argv[5],last_frame,spell_start,spell_end,spell_walk,spell_affected,native_samples);
    } else if (basement_route) {
      assert(stalfos_hit && stalfos_hit<=stalfos_death && stalfos_death<stalfos_prize && stalfos_prize<stalfos_retired && stalfos_retired<stalfos_exit && stalfos_exit<stalfos_control);
      assert(dungeon_room_index==0x53 && main_module_index==3 && !submodule_index);
      assert(g_ram[0xf371]==1 && link_x_coord==0x0740 && link_y_coord==0x0ac0);
      fprintf(stderr,"BASEMENT_ROUTE_FINAL,%u,%04x,%04x,%04x,%u\n",last_frame,dungeon_room_index,link_x_coord,link_y_coord,g_ram[0xf371]);
    } else if (stalfos_route) {
      fprintf(stderr,"STALFOS_ROUTE_FINAL,%u,%u,%u,%u,%u,%u,%04x,%04x,%04x,%u,%u\n",stalfos_hit,stalfos_death,stalfos_prize,stalfos_retired,stalfos_exit,stalfos_control,dungeon_room_index,link_x_coord,link_y_coord,submodule_index,g_ram[0xf371]);
      assert(stalfos_hit && stalfos_hit<=stalfos_death && stalfos_death<stalfos_prize && stalfos_prize<stalfos_retired && stalfos_retired<stalfos_exit && stalfos_exit<stalfos_control);
      assert(dungeon_room_index==0x44 && main_module_index==3 && !submodule_index);
      assert(link_x_coord==0x083d && link_y_coord==0x0878 && g_ram[0xf342]==3 && g_ram[0xf371]==0);
      assert(hit_mask==3 && dead_mask==3 && collected_mask==3);
    } else if (bomb_route) {
      fprintf(stderr,"BOMB_ROUTE_FINAL,%u,%u,%u,%u,%u,%u,%04x,%04x,%04x,%02x\n",arrived_frame,bomb_placed,wall_opened,debris_started,debris_retired,passage_crossed,dungeon_room_index,link_x_coord,link_y_coord,g_ram[0xf342]);
      assert(arrived_frame && arrived_frame<bomb_placed && bomb_placed<wall_opened && wall_opened<debris_started && debris_started<debris_retired && debris_retired<passage_crossed);
      assert(dungeon_room_index==0x44 && main_module_index==3 && !submodule_index && !ancilla_type[1] && (dung_door_opened&0x2000));
      assert(link_x_coord==0x08c8 && link_y_coord==0x0978 && g_ram[0xf342]==3 && g_ram[0xf371]==initial_keys-1);
      assert(hit_mask==3 && dead_mask==3 && collected_mask==3 && ScoreGoal()==initial_score+6 && DisplayedScore()==ScoreGoal());
    } else if (potion) {
      fprintf(stderr,"POTION_FINAL,%u,%u,%u,%u,%u,%u,%u\n",potion_kind,potion_frame,potion_return,potion_walk,g_ram[0xf36f],g_ram[0xf370],WORD(g_ram[0x2b6]));
      assert(potion_frame && potion_return && potion_walk && potion_frame<potion_return && potion_return<potion_walk);
      assert(main_module_index==3 && !submodule_index && link_bottle_info[0]==2);
      assert(potion_kind==4 ? g_ram[0xf36f]==initial_health : g_ram[0xf36f]==g_ram[0xf36e]);
      assert(potion_kind==3 ? g_ram[0xf370]==32 : g_ram[0xf370]==128);
      assert(potion_kind==9 ? WORD(g_ram[0x2b6])==35811 : !WORD(g_ram[0x2b6]));
      assert(hit_mask==3 && dead_mask==3 && collected_mask==3);
      assert(ScoreGoal()==initial_score+6 && DisplayedScore()==ScoreGoal());
    } else if (power_expiry) {
      fprintf(stderr,"POWER_EXPIRY,%u,%u,%u\n",spark_first,expired,spark_last);
      assert(spark_first && expired && spark_first<expired && spark_last<=expired+20 && !WORD(g_ram[0x2b6]));
      assert(hit_mask==3 && dead_mask==3 && collected_mask==3);
      assert(ScoreGoal()==initial_score+6 && DisplayedScore()==ScoreGoal());
    } else if (acquisition) {
      fprintf(stderr,"ACQUISITION_FINAL,%u,%u,%u,%u,%u,%u,%u,%04x,%04x,%u,%u\n",chest_frame,message_frame,dismiss_frame,finish_frame,walk_frame,sword_frame,link_sword_type,link_x_coord,link_y_coord,chest_score,WORD(g_ram[0xf3f5])|((unsigned)g_ram[0xf3f7]<<16));
      assert(chest_frame && message_frame && dismiss_frame && finish_frame && walk_frame && sword_frame);
      assert(chest_frame < message_frame && message_frame < dismiss_frame && dismiss_frame < finish_frame && finish_frame < walk_frame && walk_frame < sword_frame);
      assert(dungeon_room_index==0x44 && main_module_index==3 && !submodule_index && link_sword_type==1 && !flag_is_link_immobilized);
      assert(initial_keys==g_ram[0xf371]+1 && hit_mask==3 && dead_mask==3 && collected_mask==3);
      assert(ScoreGoal()==initial_score+6 && DisplayedScore()==ScoreGoal());
    } else if (progression) {
      fprintf(stderr,"DESTINATION_FINAL,%04x,%u,%u,%u,%u,%u,%04x,%04x\n",dungeon_room_index2,submodule_index,subsubmodule_index,overworld_map_state,incremental_counter_for_vram,dung_cur_quadrant_upload,link_x_coord,link_y_coord);
      assert(dungeon_room_index2==0x54 && incremental_counter_for_vram==16 && dung_cur_quadrant_upload==16);
      fprintf(stderr,"RETURN_FINAL,%u,%u,%u,%04x,%04x,%04x,%02x\n",arrived_frame,return_started,returned_frame,dung_door_opened,save_dung_info[0x54],sprite_where_in_room[0x54],g_ram[0xf371]);
      assert(arrived_frame && return_started && returned_frame);
      assert((dung_door_opened & 0x8000) && (save_dung_info[0x54] & 0x8000) && (sprite_where_in_room[0x54] & 3)==3);
      assert(g_ram[0xf371]==initial_keys-1);
      fprintf(stderr,"PROGRESSION_FINAL,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%04x,%04x,%u,%u\n",
        switch_frame,shutter_open_frame,return_frame,east_frame,key_frame,unlock_frame,active_east_mask,east_moved_mask,
        initial_keys,g_ram[0xf371],initial_health-g_ram[0xf36f],dungeon_room_index_prev,dungeon_room_index,submodule_index,native_samples);
      assert(switch_frame && shutter_open_frame && return_frame && east_frame && key_frame && unlock_frame);
      assert(active_east_mask==0x3c && g_ram[0xf371]==initial_keys-1);
      assert(dungeon_room_index_prev==0x44 && dungeon_room_index==0x54 && submodule_index==0 && subsubmodule_index==0);
      assert(hit_mask==3 && dead_mask==3 && drop_mask==3 && collected_mask==3);
      assert(ScoreGoal()==initial_score+6 && DisplayedScore()==ScoreGoal());
    } else if (contact) {
      assert(g_ram[0xf36f]==initial_health-4 && WORD(g_ram[0xf3ed])==initial_damage);
      assert(landed && walked_after_landing && link_player_handler_state==kPlayerState_Ground && !link_incapacitated_timer);
      if (!moving_attack) assert(!hit_mask && !dead_mask);
      else {
        assert(hit_mask==3 && dead_mask==3 && moving_hit_mask==3);
        assert(!sprite_state[0] && !sprite_state[1]);
        assert(drop_mask==2 && collected_mask==2 && native_samples==6);
        assert(ScoreGoal()==initial_score+5 && DisplayedScore()==ScoreGoal());
      }
    } else {
      assert(hit_mask==3 && dead_mask==3 && g_ram[0xf36f]==initial_health);
      if (no_source) {
        assert(sprite_state[0]==6 && sprite_state[1]==6 && sprite_delay_main[0]==1 && sprite_delay_main[1]==1);
      } else {
        assert(!sprite_state[0] && !sprite_state[1]);
        assert(native_samples==2 && reference_samples==2);
        assert(drop_mask==expected_drop_mask && collected_mask==drop_mask);
        assert(ScoreGoal()==initial_score+expected_score && DisplayedScore()==ScoreGoal());
      }
    }
    if (patrol) {
      for (int k=0;k<2;k++) {
        assert(patrol_starts[k]>=(moving_attack?1:2) && patrol_moved[k]);
        if (!moving_attack) assert(patrol_ends[k]>=2);
      }
      fprintf(stderr,"PATROL_FINAL,%s,%u,%u,%u,%u,%u,%u,%u\n",argv[5],patrol_starts[0],patrol_starts[1],patrol_ends[0],patrol_ends[1],patrol_moved[0],patrol_moved[1],moving_hit_mask);
    }
    fprintf(stderr,"REWARD_FINAL,%s,%u,%u,%u,%u,%u,%u\n",argv[5],drop_mask,collected_mask,ScoreGoal()-initial_score,native_samples,landed,walked_after_landing);
    fprintf(stderr,"ROOM54_FINAL,%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u\n",argv[5],last_frame,initial_popos,lifted,thrown,broken,scroll,shutter,hit_mask,dead_mask,(int)initial_health-g_ram[0xf36f],WORD(g_ram[0xf3ed])-initial_damage);
  }
  snes_free(sn);return 0;
}
