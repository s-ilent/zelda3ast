#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
static uint8 AstCounter(void *unused) { (void)unused; return 0xff; }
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
#include "src/audio.h"
#include "src/spc_player.h"
#include "snes/apu.h"
#include "snes/dma.h"

static unsigned RunWithApu(Snes *sn, unsigned bank, unsigned entry, unsigned stop, unsigned *minsp) {
  Cpu *c=sn->cpu; c->k=bank;c->pc=entry;c->db=bank;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned steps=0; while (!(c->k==bank && c->pc==stop && c->sp==0x1ff)) {
    assert(++steps<5000000);cpu_runOpcode(c);
    for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);
    while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
static bool CheckOpening(Snes *sn,unsigned minsp,unsigned week,unsigned id,const char *stage,unsigned steps) {
  unsigned raw=0,out=0,extra=0;
  for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=sn->ram[i]) {raw++;if(i>=16 && !(i>=0xbd && i<=0xcd) && !((i>=0x7c && i<=0x7f)||(i>=0xb7 && i<=0xb9)) && !(i>minsp && i<=0x1ff)){if(i==0x74 || i==0x75)extra++;else{out++;if(out<40)fprintf(stderr,"%s WRAM %05x %02x %02x\n",stage,i,g_ram[i],sn->ram[i]);}}}
  unsigned sr=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0,v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0,cg=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0,oa=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  fprintf(stderr,"OW_CHAIN,%u,%u,%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,stage,steps,raw,out,extra,sr,v,cg,oa,ZeldaGetMainModule(),submodule_index);
  return !(out||sr||v||cg||oa);
}
int main(int argc, char **argv) {
#ifdef AST95_REENTRY
  assert(argc==5 || (argc==6 && !strcmp(argv[5],"roundtrip")));
  bool roundtrip=argc==6;
#else
  assert(argc==5 || (argc==6 && (!strcmp(argv[5],"extended") || !strcmp(argv[5],"direct-opening") || !strcmp(argv[5],"crossing") || !strcmp(argv[5],"ledge-crossing") || !strcmp(argv[5],"exploration") || !strcmp(argv[5],"extended-exploration") || !strcmp(argv[5],"waterfall-crossing") || !strcmp(argv[5],"shore-entry") || !strcmp(argv[5],"cave-roundtrip") || !strcmp(argv[5],"water-drop") || !strcmp(argv[5],"river-crossing") || !strcmp(argv[5],"land-entry") || !strcmp(argv[5],"potion-roundtrip") || !strcmp(argv[5],"eastern-grounds") || !strcmp(argv[5],"broadcast-ether") || !strcmp(argv[5],"broadcast-bombos"))));
  bool potion_roundtrip=argc==6 && !strcmp(argv[5],"potion-roundtrip");
  bool land_entry=argc==6 && (!strcmp(argv[5],"land-entry") || potion_roundtrip);
  bool broadcast_ether=argc==6 && !strcmp(argv[5],"broadcast-ether");
  bool broadcast_spell=broadcast_ether || (argc==6 && !strcmp(argv[5],"broadcast-bombos"));
  bool eastern_grounds=broadcast_spell || (argc==6 && !strcmp(argv[5],"eastern-grounds"));
  bool river_crossing=argc==6 && !strcmp(argv[5],"river-crossing");
  bool water_drop=argc==6 && (!strcmp(argv[5],"water-drop") || river_crossing);
  bool cave_roundtrip=argc==6 && (!strcmp(argv[5],"cave-roundtrip") || water_drop);
  bool shore_entry=argc==6 && (!strcmp(argv[5],"shore-entry") || cave_roundtrip);
  bool waterfall_crossing=argc==6 && (!strcmp(argv[5],"waterfall-crossing") || shore_entry);
  bool extended_exploration=argc==6 && (!strcmp(argv[5],"extended-exploration") || waterfall_crossing);
  bool exploration=argc==6 && (!strcmp(argv[5],"exploration") || extended_exploration || land_entry);
  bool ledge_crossing=argc==6 && (!strcmp(argv[5],"ledge-crossing") || exploration);
  bool crossing=argc==6 && (!strcmp(argv[5],"crossing") || ledge_crossing);
  bool extended=argc==6 && (!strcmp(argv[5],"extended") || crossing);
  bool direct_opening=argc==6 && !strcmp(argv[5],"direct-opening");
#endif
  size_t os,as; uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week>=1 && week<=4);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false));
  assert(ZeldaConfigureAstCampaign(orig,os,week));
  Sprite_SetAstCounterSource(AstCounter, NULL); assert(ZeldaAstOriginalCampaign());
  size_t fs; supplement=ReadWholeFile(argv[4],&fs); assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  static const unsigned starts[]={0xcee6,0xdd8a,0xe0a0,0xe721}, ends[]={0xd1ba,0xe05e,0xe374,0xe9f5};
  unsigned start=starts[week-1], end=ends[week-1];
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); original_map=true; cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,identity,fixture,frame,steps,wram_raw,wram_outside_scratch,player_oam_scratch,sram,vram,cgram,oam,ref_pc,module,submodule,route,input,previous_x,previous_y,native_x,native_y,reference_x,reference_y,player_state,sleep_state,sleep_timer,pose,text_state,message_module,message_index,immobilized,item_pose,free_frames");
  for(unsigned id=1;id<=7;id++) for(unsigned f=0;f<8;f++) {
    if (f != 2) continue;
#ifndef AST95_REENTRY
    if (broadcast_spell && id != 1) continue;
#endif
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); memset(g_ram,0,0x20000); memset(g_zenv.sram,0,0x4000);
    // Initialize the original APU independently before constructing the CPU fixture.
    unsigned boot_sp=0x1ff;
    RunWithApu(sn,0x80,0x894d,0x895e,&boot_sp);
    for(unsigned i=0;i<300000;i++)apu_cycle(sn->apu);
    assert(!sn->apu->romReadable && !sn->apu->outPorts[0]);
#ifdef AST95_REENTRY
    if (roundtrip) ZeldaAstInitializeSpc();
    else
#endif
    {
      SpcPlayer_Initialize(g_zenv.player);
      SpcPlayer_Upload(g_zenv.player,orig+0xc8000);
    }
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
    g_ram[0xf359]=ref_ram[0xf359]=f%5;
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
    // Valid original refill/upgrade inputs, not arbitrary warm-save fuzz bytes.
    for(unsigned j=0xf372;j<=0xf378;j++)g_ram[j]=ref_ram[j]=0;
    g_ram[0xf360]=ref_ram[0xf360]=0x35;g_ram[0xf361]=ref_ram[0xf361]=0x42;g_ram[0xf362]=ref_ram[0xf362]=0;
    g_ram[0xf363]=ref_ram[0xf363]=0x35;g_ram[0xf364]=ref_ram[0xf364]=0x42;g_ram[0xf365]=ref_ram[0xf365]=0;
    g_ram[0x202]=ref_ram[0x202]=f;g_ram[0x203]=ref_ram[0x203]=0;
    for(unsigned i=0;i<8;i++)g_ram[0x4cb+i]=ref_ram[0x4cb+i]=i&1?0:2*(i/2);
    g_ram[0xf3cc]=ref_ram[0xf3cc]=f%3!=2;
    g_ram[0x1b]=ref_ram[0x1b]=f%3==1;
    g_ram[0x10a]=ref_ram[0x10a]=0;g_ram[0x4aa]=ref_ram[0x4aa]=0;
    g_ram[0x95]=ref_ram[0x95]=0;g_ram[0xf3ca]=ref_ram[0xf3ca]=f;
    g_ram[0xf3c8]=ref_ram[0xf3c8]=f&1;
    // Set legal entrance inputs on both sides; select normal and both starting branches.
    WORD(which_entrance)=f*11;WORD(ref_ram[0x10e])=f*11;
    WORD(g_ram[0xf3ce])=WORD(ref_ram[0xf3ce])=f%3==1?4:0;
    WORD(death_var4)=WORD(ref_ram[0x4aa])=f%3==2?1:0;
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
    if (is_overworld || g_ram[0xf3ce]) continue;
    // Exclude the observed Week 1 spawn branch, which requires a separate RNG source.
    if (week == 1 && f == 5) continue;
    fprintf(stderr,"entry room=%02x module=%02x sub=%02x subsub=%02x player=%02x pos=%04x,%04x\n",g_ram[0xa0],g_ram[0x10],g_ram[0x11],g_ram[0xb0],g_ram[0x5d],link_x_coord,link_y_coord);
    // Bounded logical console frame. Synthetic reset/pre-frame state is
    // assigned independently; no copying reference output into the native engine.
    animated_tile_data_src=WORD(ref_ram[0xadc])=0xa680;
    dma_source_addr_9=WORD(ref_ram[0xae0])=0xb280;
    dma_source_addr_14=WORD(ref_ram[0xae2])=0xb2e0;
    bg_tile_animation_countdown=WORD(ref_ram[0xc00d])=1;
    word_7EC013=WORD(ref_ram[0xc013])=1;
    WORD(g_ram[0x1fffa])=WORD(ref_ram[0x1fffa])=3600;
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
    bool seen_dialogue=false; unsigned free_frames=0; bool moved=false;
    for(unsigned frame=1;frame<=1500 && free_frames<220 && ((g_ram[0x10]==3 && (g_ram[0x11]==15 || g_ram[0x11]==0)) || g_ram[0x10]==10 || g_ram[0x10]==11);frame++) {
    fprintf(stderr,"frame %u before: module=%02x sub=%02x subsub=%02x sprites",frame,g_ram[0x10],g_ram[0x11],g_ram[0xb0]);
    for(int k=15;k>=0;k--) if(sprite_state[k]) fprintf(stderr," %d:%02x/%02x/%02x",k,sprite_type[k],sprite_state[k],sprite_ai_state[k]);
    fputc('\n',stderr);
    if (g_ram[0x10]==10) seen_dialogue=true; 
    uint16 input = (id-1)*0x11 + (f&1)*0x100; if (frame > 1) input = id & 1 ? 0 : (frame % 8 < 4 ? 0x0080 : 0x0020);
    if (seen_dialogue) input = g_ram[0x10]==10 && frame%4==0 ? 0x0001 : 0;
    // Only start walking after the final observed elder message dismisses.
    static const unsigned final_messages[]={0xa9,0x84,0xf4};
    if (free_frames || (week==4 && g_ram[0x10]==3 && !g_ram[0x11]) || (week<4 && g_ram[0x10]==3 && dialogue_message_index==final_messages[week-1] && !messaging_module && !flag_is_link_immobilized && !link_pose_for_item && link_player_handler_state==0)) {
      assert(g_ram[0x10]==11 || (g_ram[0x10]==3 && g_ram[0x11]==0 && !flag_is_link_immobilized && !link_pose_for_item && link_player_handler_state==0));
      free_frames++;
      static const uint16 exit_x[]={0x278,0x1d78,0x178,0x1cf8};
      uint16 target=exit_x[week-1];
      input=link_x_coord>target+1 ? 0x0040 : link_x_coord+1<target ? 0x0080 : 0x0020;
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
    ZeldaRunFrameInternal(input,1);
    if(free_frames && (prev_x!=link_x_coord || prev_y!=link_y_coord)) moved=true;
    fprintf(stderr,"pos %04x,%04x -> %04x,%04x handler %02x\n",prev_x,prev_y,link_x_coord,link_y_coord,link_player_handler_state);
    unsigned raw=0,out=0,extra=0,sram=0;
    for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=ref_ram[i]){raw++; if(i>=16 && !(i>=0xbd && i<=0xcd) && !(route!=kAstWorldLoad_Overworld && ((i>=0x7c && i<=0x7f)||(i>=0xb7 && i<=0xb9))) && !(i>minsp && i<=0x1ff)){if(i==0x74 || i==0x75) extra++; else out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
    for(unsigned i=0;i<0x4000;i++)if(s[i]!=sn->cart->ram[i]){sram++;fprintf(stderr,"SRAM %04x %02x %02x\n",i,s[i],sn->cart->ram[i]);}
    unsigned vram=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
    if(vram){unsigned n=0;for(unsigned i=0;i<0x8000;i++)if(g_zenv.ppu->vram[i]!=sn->ppu->vram[i]){if(n++<30)fprintf(stderr,"VRAM %04x %04x %04x\n",i,g_zenv.ppu->vram[i],sn->ppu->vram[i]);}fprintf(stderr,"VRAM diff words %u\n",n);}
    unsigned cgram=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
    unsigned oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%02x%04x,%u,%u,%u,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,f,frame,steps,raw,out,extra,sram,vram,cgram,oam,c->k,c->pc,g_ram[0x10],g_ram[0x11],route,input,prev_x,prev_y,link_x_coord,link_y_coord,WORD(ref_ram[0x22]),WORD(ref_ram[0x20]),link_player_handler_state,player_sleep_in_bed_state,link_countdown_for_dash,link_pose_during_opening,text_render_state,messaging_module,dialogue_message_index,flag_is_link_immobilized,link_pose_for_item,free_frames);fflush(stdout);if(out || sram || vram || cgram || oam) return 1;
    }
    assert((week==4 || seen_dialogue) && moved && g_ram[0x10]==4 && !g_ram[0x11]);
    fprintf(stderr,"room %x pos %x,%x exit addresses:",dungeon_room_index,link_x_coord,link_y_coord);
    for(int i=0;i<4;i++) fprintf(stderr," %04x",dung_exit_door_addresses[i]);fputc('\n',stderr);


#ifndef AST95_REENTRY
    if (direct_opening) {
      // Original AST89 isolated stage boundaries, following the same natural
      // room exit fixture as the ordinary full-frame gate. No reseeding.
      c->k=0x82;c->pc=0x83aa;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      steps=0;while(c->k!=0x82 || c->pc!=0x83c3 || c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
      ZeldaAstOverworldExitPrefix();
      while(c->k!=0x82 || c->pc!=0x846a || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      ZeldaAstOverworldGraphicsPrefix();
      while(c->k!=0x82 || c->pc!=0x848f || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      ZeldaAstOverworldPalettePrefix();
      while(c->k!=0x82 || c->pc!=0x84b2 || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      ZeldaAstOverworldActorPrefix();
      while(c->k!=0x82 || c->pc!=0x852b || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      ZeldaAstOverworldFinalizeProperties();
      assert(flag_which_music_type && ref_ram[0x136]);
      unsigned ss=RunWithApu(sn,0x82,0x852b,0x8548,&minsp);
      ZeldaAstFinishOverworldSpc();
      assert(!flag_which_music_type && !ref_ram[0x136]);
      assert(!memcmp(g_zenv.player->ram+0x36d0,sn->apu->ram+0x36d0,45) && !memcmp(sn->apu->ram+0x36d0,orig+0xd1efd+4,45));
      if(!CheckOpening(sn,minsp,week,id,"spc",ss))return 1;
      ss=RunWithApu(sn,0x82,0xad7e,0xaf37,&minsp); PreOverworld_LoadOverlays();
      if(!CheckOpening(sn,minsp,week,id,"overlay",ss))return 1;
      ss=RunWithApu(sn,0x80,0x8f8a,0x9030,&minsp); NMI_UpdateSubscreenOverlay();
      if(!CheckOpening(sn,minsp,week,id,"overlay_upload",ss))return 1;
      ss=RunWithApu(sn,0x82,0xe219,0xe224,&minsp); Module08_02_LoadAndAdvance();
      if(!CheckOpening(sn,minsp,week,id,"screen",ss))return 1;
      ss=RunWithApu(sn,0x80,0x8f8a,0x9030,&minsp); NMI_UpdateSubscreenOverlay();
      if(!CheckOpening(sn,minsp,week,id,"screen_upload",ss))return 1;
      assert(ZeldaGetMainModule()==16);
      continue;
    }
#endif
    for(unsigned lf=0;lf<3;lf++) {
      assert(ZeldaGetMainModule()==8 && submodule_index==lf);
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      sn->portAutoRead[0]=0; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(0,1);
      if(!CheckOpening(sn,minsp,week,id,lf==0?"frame0":lf==1?"frame1":"frame2",fs))return 1;
      if(!lf)assert(!flag_which_music_type && !ref_ram[0x136] && !memcmp(g_zenv.player->ram+0x36d0,sn->apu->ram+0x36d0,45) && !memcmp(sn->apu->ram+0x36d0,orig+0xd1efd+4,45));
    }
    assert(ZeldaGetMainModule()==16);
#ifndef AST95_REENTRY
    if (extended && week==4) {
      for(unsigned f=0;f<154;f++) {
        assert(f<18?ZeldaGetMainModule()==16:ZeldaGetMainModule()==9 && submodule_index==(f<36?9:f<72?10:0));
        unsigned lf=f+3;
        uint16 input=lf<76?0:lf<96?0x0020:lf<116?0x0080:lf<136?0x0010:lf<156?0x0040:0;
        uint16 prevx=link_x_coord,prevy=link_y_coord,prevsx=BG2HOFS_copy2,prevsy=BG2VOFS_copy2;
        uint8 applied=joypad1H_last&15;
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      uint16 reversed=0;for(int b=0;b<12;b++)if(input&(1<<b))reversed|=1<<(15-b);
      sn->portAutoRead[0]=reversed; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      uint8 stripe=ref_ram[0x17]==3;
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(input,1);
        if(!CheckOpening(sn,minsp,week,id,f<18?"iris4":f<36?"door4":f<72?"walk4":"movement4",fs))return 1;
        if(f>=72) fprintf(stderr,"OW_MOVE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
          week,id,f-72,input,applied,prevx,prevy,link_x_coord,link_y_coord,prevsx,prevsy,BG2HOFS_copy2,BG2VOFS_copy2,stripe);
      }
      assert(ZeldaGetMainModule()==9 && !submodule_index);
    }
    if (extended && week==3) {
      for(unsigned f=0;f<116;f++) {
        assert(f<18?ZeldaGetMainModule()==16:ZeldaGetMainModule()==9 && submodule_index==(f<34?10:0));
        unsigned lf=f+3;
        uint16 input=f<34?0:f<54?0x0020:f<74?0x0080:f<94?0x0010:f<114?0x0040:0;
        uint16 prevx=link_x_coord,prevy=link_y_coord,prevsx=BG2HOFS_copy2,prevsy=BG2VOFS_copy2;
        uint8 applied=joypad1H_last&15;
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      uint16 reversed=0;for(int b=0;b<12;b++)if(input&(1<<b))reversed|=1<<(15-b);
      sn->portAutoRead[0]=reversed; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      uint8 stripe=ref_ram[0x17]==3;
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(input,1);
        if(!CheckOpening(sn,minsp,week,id,f<18?"iris3":f<34?"walk3":"movement3",fs))return 1;
        if(f>=34) fprintf(stderr,"OW_MOVE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
          week,id,f-34,input,applied,prevx,prevy,link_x_coord,link_y_coord,prevsx,prevsy,BG2HOFS_copy2,BG2VOFS_copy2,stripe);
      }
      assert(ZeldaGetMainModule()==9 && !submodule_index);
    }
#endif
    if (week <= 2) {
      for (unsigned f=0;f<34;f++) {
        if (f<18) assert(ZeldaGetMainModule()==16);
        else assert(ZeldaGetMainModule()==9 && submodule_index==10);
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      sn->portAutoRead[0]=0; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(0,1);
      if(!CheckOpening(sn,minsp,week,id,f<18?"iris":"walkout",fs))return 1;
      }
      assert(ZeldaGetMainModule()==9 && !submodule_index);
#ifdef AST95_REENTRY
    assert(week<=2);
    for(unsigned n=0;n<80;n++){
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      sn->portAutoRead[0]=0x0800;unsigned fs=0;
      while(!(c->k==0x80&&c->pc==0x8088&&c->sp==0x1ff)){assert(++fs<5000000);cpu_runOpcode(c);for(unsigned k=0;k<3;k++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80&&c->pc==0x8088&&c->sp==0x1ff)){assert(++fs<5000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      ZeldaRunFrameInternal(0x0010,1);
      char stage[16];snprintf(stage,sizeof(stage),"reentry%u",n);
      if(!CheckOpening(sn,minsp,week,id,stage,fs))return 1;
      if(ZeldaGetMainModule()==15)break;
      assert(ZeldaGetMainModule()==9 && submodule_index==0);
    }
    assert(ZeldaGetMainModule()==15 && which_entrance==(week==1?31:7));
    for(unsigned n=0;n<18;n++){
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      sn->portAutoRead[0]=0;unsigned fs=0;
      while(!(c->k==0x80&&c->pc==0x8088&&c->sp==0x1ff)){assert(++fs<5000000);cpu_runOpcode(c);for(unsigned k=0;k<3;k++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80&&c->pc==0x8088&&c->sp==0x1ff)){assert(++fs<5000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
      ZeldaRunFrameInternal(0,1);
      char stage[16];snprintf(stage,sizeof(stage),"close%u",n);
      if(!CheckOpening(sn,minsp,week,id,stage,fs))return 1;
    }
    assert(ZeldaGetMainModule()==6);
    if (roundtrip) {
      // Continue at the actual dispatcher entry; caller DB is $00.
      uint16 previous_x=link_x_coord, previous_y=link_y_coord;
      bool entered=false;
      for(unsigned n=0;n<51;n++){
        c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
        uint16 input=n<19?0:n<35?0x0010:0x0020;
        sn->portAutoRead[0]=n<19?0:n<35?0x0800:0x0400;unsigned fs=0;
        while(!(c->k==0x80&&c->pc==0x8088&&c->sp==0x1ff)){
          if(c->k==0x82&&c->pc==0x8259){assert(!n && c->db==0);entered=true;}
          assert(++fs<15000000);cpu_runOpcode(c);for(unsigned k=0;k<3;k++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
        c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
        ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
        while(!(c->k==0x80&&c->pc==0x8088&&c->sp==0x1ff)){assert(++fs<15000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
        ZeldaRunFrameInternal(input,1);
        char stage[16];snprintf(stage,sizeof(stage),"reload%u",n);
        if(!CheckOpening(sn,minsp,week,id,stage,fs))return 1;
        assert(ZeldaGetMainModule()==7 && submodule_index==(n<18?15:0));
        if(n>=19) {
          fprintf(stderr,"INSIDE96,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n-19,input,previous_x,previous_y,link_x_coord,link_y_coord);
          previous_x=link_x_coord;previous_y=link_y_coord;
        } else if(n==18) {previous_x=link_x_coord;previous_y=link_y_coord;}
        if(!n) {
          assert(entered && flag_which_music_type==1 && ref_ram[0x136]==1);
          const uint8 *payload=orig+0xd8000;
          assert(!memcmp(g_zenv.player->ram+0xd000,sn->apu->ram+0xd000,0x2cbf));
          assert(!memcmp(sn->apu->ram+0xd000,payload+4,0x2cbf));
          assert(!memcmp(g_zenv.player->ram+0x2b00,sn->apu->ram+0x2b00,0x50c));
          assert(!memcmp(sn->apu->ram+0x2b00,payload+8+0x2cbf,0x50c));
        }
      }
      assert(player_is_indoors && dungeon_room_index==dungeon_room_index2 && !submodule_index);
    } else {
      unsigned ds=RunWithApu(sn,0x82,0x8259,0x829f,&minsp);
      ZeldaAstDungeonEntryPrefix();
      if(!CheckOpening(sn,minsp,week,id,"dungeon_entrance",ds))return 1;
      assert(player_is_indoors && dungeon_room_index==dungeon_room_index2);
    }

#endif
#ifndef AST95_REENTRY
      for(unsigned f=0;f<(week==1||extended?162:124);f++) {
        assert(ZeldaGetMainModule()==9 && !submodule_index);
        unsigned lf=f+37;
        uint16 input=lf<38?0:lf<58?0x0020:lf<78?0x0080:lf<98?0x0010:lf<118?0x0040:
                     lf<138?0x0090:lf<158?0x00a0:lf<178?0x0060:lf<198?0x0050:0;
        uint16 prevx=link_x_coord,prevy=link_y_coord,prevsx=BG2HOFS_copy2,prevsy=BG2VOFS_copy2;
        uint8 applied=joypad1H_last&15;
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      uint16 reversed=0;for(int b=0;b<12;b++)if(input&(1<<b))reversed|=1<<(15-b);
      sn->portAutoRead[0]=reversed; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      uint8 stripe=ref_ram[0x17]==3;
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(input,1);
        if(!CheckOpening(sn,minsp,week,id,"movement",fs))return 1;
        fprintf(stderr,"OW_MOVE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
          week,id,f,input,applied,prevx,prevy,link_x_coord,link_y_coord,prevsx,prevsy,BG2HOFS_copy2,BG2VOFS_copy2,stripe);
      }
      assert(ZeldaGetMainModule()==9 && !submodule_index);
      if (week==1 && eastern_grounds) {
        // Recorded controller route from the verified normal starting-room exit.
        static const uint16 spans[][2]={{27,128},{104,16},{125,64},{236,16},{333,128},{504,32},{519,160},{606,128},{627,32},{643,160},{656,128},{854,32},{918,128},{1187,16}};
        unsigned waypoint=0, spell_start=0, spell_end=0, spell_walk=0;
        // Explicit pre-event clock fixture at the beginning of the controller route.
        // The actual minute-28 activation follows the ordinary NMI countdown.
        if (broadcast_spell) {
          g_ram[0x1ffff]=ref_ram[0x1ffff]=27;
          WORD(g_ram[0x1fffa])=WORD(ref_ram[0x1fffa])=broadcast_ether?1033:1034;
          WORD(g_ram[0x4d5])=WORD(ref_ram[0x4d5])=0x27;
        }
        for(unsigned n=0;n<(broadcast_spell?1500:1187);n++) {
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      while ((!broadcast_spell || n<1032) && n>=spans[waypoint][0]) waypoint++;
      uint16 input=(!broadcast_spell || n<1032)?spans[waypoint][1]:n>=1060&&n<1070?0x101:n>=1410&&n<1425?0x20:0;
      uint16 reversed=0;for(int bit=0;bit<12;bit++)if(input&(1<<bit))reversed|=1<<(15-bit);
      uint16 prevx=link_x_coord,prevy=link_y_coord;
      sn->portAutoRead[0]=reversed; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(input,1);
          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;
          fprintf(stderr,"EASTERN_PATH,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n,input,prevx,prevy,link_x_coord,link_y_coord,overworld_screen_index,ZeldaGetMainModule(),submodule_index,link_player_handler_state,which_entrance);
          assert(ZeldaGetMainModule()==9 && overworld_screen_index==0x1e);
          if (broadcast_spell) {
            unsigned spell_state=broadcast_ether?kPlayerState_Ether:kPlayerState_Bombos;
            if (!spell_start && link_player_handler_state==spell_state) spell_start=n;
            if (spell_start && !spell_end && link_player_handler_state==kPlayerState_Ground) spell_end=n;
            if (spell_end && !spell_walk && (link_x_coord!=prevx || link_y_coord!=prevy)) spell_walk=n;
          }
        }
        if (broadcast_spell) {
          assert(spell_start==(broadcast_ether?1033:1034) && spell_end==(broadcast_ether?1190:1393));
          assert(spell_walk>spell_end && !flag_custom_spell_anim_active && !load_chr_halfslot_even_odd);
          fprintf(stderr,"OUTDOOR_BROADCAST_FINAL,%s,%u,%u,%u,%u\n",argv[5],1500,spell_start,spell_end,spell_walk);
        }
      } else if (week==1) {
        // New explicit edge fixture, not a controller-reached boundary.
        assert(overworld_screen_index==0x1e);
        link_y_coord=WORD(ref_ram[0x20])=0x602;
        link_x_coord=WORD(ref_ram[0x22])=0xcf0;
        BG2VOFS_copy2=BG1VOFS_copy2=WORD(ref_ram[0xe8])=WORD(ref_ram[0xe6])=0x600;
        link_y_vel=ref_ram[0x30]=0xff;link_x_vel=ref_ram[0x31]=0;
        link_direction=ref_ram[0x67]=8;
        current_area_of_player=WORD(ref_ram[0x700])=0x3c;
        WORD(overworld_screen_trans_dir_bits2)=WORD(ref_ram[0x416])=0;
        c->k=c->db=0x82;c->pc=0xa7f2;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
        WORD(ref_ram[0x1fe])=0x7fff;
        unsigned ss=0;
        while(c->pc!=0x8000||c->k!=0x82||c->sp!=0x1ff){assert(++ss<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
        OverworldHandleTransitions();
        if(!CheckOpening(sn,minsp,week,id,"edge",ss))return 1;
        assert(submodule_index==1&&overworld_screen_index==0x16);
        for(unsigned n=0;n<(potion_roundtrip?800:land_entry?508:river_crossing?4300:water_drop?3650:cave_roundtrip?2985:shore_entry?2784:waterfall_crossing?2500:extended_exploration?2200:exploration?1100:ledge_crossing?175:crossing?122:extended?23:18);n++) {
      c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      uint16 input=crossing && n>=50 ? (n<82?0x0080:n<102?0x0010:(!exploration || n<175)?0x0040:n<275?0x0020:n<375?0x0080:land_entry?(n<444?0x0040:!potion_roundtrip||n<600?0x0010:0x0020):n<450?0x0010:n<500?0x0040:n<750?0x0020:(!extended_exploration || n<1100)?0x0040:n<1400?0x0020:n<1700?0x0040:n<2000?0x0080:(!waterfall_crossing||n<2315)?0x0010:(!shore_entry||n<2500)?0x0040:n<2600?0x0080:(!cave_roundtrip||n<2860)?0x0010:(!water_drop||n<3120)?0x0020:n<3300?0x0040:!river_crossing?0x0010:n<3500?0x0020:n<3620?0x0080:n<3750?0x0020:n<3805?0x0040:n<3880?0x0020:n<3906?0x0040:0x0020):0;
      uint16 reversed=0;for(int bit=0;bit<12;bit++)if(input&(1<<bit))reversed|=1<<(15-bit);
      uint16 prevx=link_x_coord,prevy=link_y_coord;
      sn->portAutoRead[0]=reversed; unsigned fs=0;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
      ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
      while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
        assert(++fs<5000000);cpu_runOpcode(c);for(unsigned n=0;n<3;n++)apu_cycle(sn->apu);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
      }
      ZeldaRunFrameInternal(input,1);
          if(!CheckOpening(sn,minsp,week,id,"transition",fs))return 1;
          if (crossing && n>=50) fprintf(stderr,"OW_CROSS_MOVE,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n-50,input,prevx,prevy,link_x_coord,link_y_coord);
          if (!exploration || n<175) assert(ZeldaGetMainModule()==9 && submodule_index==(n<5?n+2:n<32?6:n<41?7:n<49?8:0));
          if (crossing && (!exploration || n<175)) assert(overworld_screen_index==0x16);
          if (land_entry && n>=506) {
            unsigned cauldrons=0, helper=0, offer=0;
            for (unsigned k=0;k<16;k++) if(sprite_state[k] && sprite_type[k]==0xe9) {
              cauldrons+=sprite_subtype2[k]>=2 && sprite_subtype2[k]<=4;
              helper+=sprite_subtype2[k]==6; offer+=sprite_subtype2[k]==5;
            }
            fprintf(stderr,"LAND_ENTRY,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n,player_is_indoors,dungeon_room_index,dungeon_room_index2,which_entrance,ZeldaGetMainModule(),submodule_index,cauldrons,helper,offer);
          }
          if (exploration && n>=175) fprintf(stderr,"OW_EXPLORE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n,input,overworld_screen_index,ZeldaGetMainModule(),submodule_index,link_player_handler_state,link_x_coord,link_y_coord);
          if (waterfall_crossing && n>=2200) fprintf(stderr,"OW_WATER,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n,link_player_handler_state,link_auxiliary_state,link_is_in_deep_water,g_ram[0x2b8],link_item_flippers);
          if (shore_entry && n>=2500) fprintf(stderr,"OW_SHORE,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
            week,id,n,link_player_handler_state,link_is_in_deep_water,player_is_indoors,dungeon_room_index,dungeon_room_index2,which_entrance,overworld_screen_index);
          if (ledge_crossing && n>=122 && n<175) fprintf(stderr,"OW_LEDGE,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,n,link_player_handler_state,link_auxiliary_state,link_x_coord,link_y_coord,link_z_coord);
          if (ledge_crossing && n==174) assert(link_player_handler_state==0 && !link_auxiliary_state);
        }
      }
#endif
    }
    fprintf(stderr,"ROOM_EXIT_PASS %u %u\n",week,id);
  }
  snes_free(sn);return 0;
}
