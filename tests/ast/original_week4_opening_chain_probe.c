// Warm world-load integration fixture derived from AST83. NOT a cold reset.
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
int main(int argc, char **argv) {
  assert(argc==5); size_t os,as; uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week==4);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false));
  assert(ZeldaConfigureAstCampaign(orig,os,week)); assert(ZeldaAstOriginalCampaign());
  size_t fs; supplement=ReadWholeFile(argv[4],&fs); assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  const unsigned start=0xe721, end=0xe9f5;
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); original_map=true; cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,identity,avatar,frame,steps,wram_raw,wram_outside_scratch,player_oam_scratch,sram,vram,cgram,oam,ref_pc,module,submodule,route,input,previous_x,previous_y,native_x,native_y,reference_x,reference_y,player_state,sleep_state,sleep_timer,pose,text_state,message_module,message_index,immobilized,item_pose,free_frames");
  for(unsigned id=1;id<=7;id++) for(unsigned avatar=0;avatar<2;avatar++) {
    const unsigned f=2;
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); memset(g_ram,0,0x20000); memset(g_zenv.sram,0,0x4000);
    g_ram[0x11]=2;g_ram[0xb0]=6; g_ram[0x40c]=0xff;
    g_ram[0x1fff0]=0x20;g_ram[0x1fff1]=0x11;g_ram[0x1fff2]=0x34;g_ram[0x1fff3]=0x12;g_ram[0x1fff9]=19;g_ram[0x1ffff]=(f&1)?55:21;
    uint8 *s=g_zenv.sram;
    // Common AST83 fixture 2, with a previous-episode patterned save.
    for(unsigned i=0;i<0x500;i++) {s[0x2000+i]=(uint8)(i*13+7);s[0x2500+i]=(uint8)(i*3+11);}
    s[0x23e3]=0xaa;s[0x23e4]=0x55;s[0x240e]=((week-1)*2)^2;s[0x240f]=0;
    memcpy(s+0x2410,g_ram+0x1fff0,4);s[0x2414]=g_ram[0x1fff9];s[0x24ff]=6;
    s[0x23d5]=s[0x28d5]=0; // no dropped follower in common warm-save input
    s[0x2416]=id;s[0x2417]=0;s[0x1c]=avatar;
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
    g_ram[0xf3c8]=ref_ram[0xf3c8]=0;
    bool is_overworld = g_ram[0xf3cc] && !g_ram[0x1b];
    bool is_temp = !g_ram[0xf3cc] && !mosaic_level && (!death_var5 || death_var4);
    AstWorldLoadRoute route = is_overworld ? kAstWorldLoad_Overworld : is_temp ? kAstWorldLoad_DungeonTemporaryEntrance : kAstWorldLoad_Dungeon;
    unsigned boundary = is_overworld ? 0x820c : is_temp ? 0x8235 : 0x8397;
    c->k=0x82;c->pc=0x8186;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    steps=0;
    while(c->k!=0x82 || c->pc!=boundary || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
    Module_MainRouting();
    assert(!is_overworld && !g_ram[0xf3ce] && player_sleep_in_bed_state==0 && link_player_handler_state==0x16);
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
    // Once at the synthetic main-loop wait boundary, no CPU register or PC
    // resets between frames. All later interrupt entry and return is actual.
    c->k=0x80;c->pc=0x8088;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    // Existing fixture-only execution gate, never used for real cold boot.
    g_zenv.ast_reference_seeded=true;
    bool seen_dialogue=false; unsigned free_frames=0, messages=0, follower_updates=0; bool moved=false;
    const unsigned expected_messages[]={0x127,0x41,0x128,0x129,0x12a,0x12c};
    for(unsigned frame=1;frame<=2400 && free_frames<32 && ((g_ram[0x10]==3 && (g_ram[0x11]==15 || g_ram[0x11]==0)) || g_ram[0x10]==10 || g_ram[0x10]==11);frame++) {
    if (main_module_index==10) {
      seen_dialogue=true;
      for(unsigned j=0;j<6;j++) if(dialogue_message_index==expected_messages[j]) messages|=1u<<j;
    }
    // Ordinary single-button pulses separated by seven release frames.
    uint16 input = main_module_index==10 && frame%8==0 ? 0x0100 : 0;
    // Only walk after actual final advice dismissal and save/control release.
    if (free_frames || (main_module_index==3 && !submodule_index && !flag_is_link_immobilized && !link_pose_for_item && !link_player_handler_state && !player_sleep_in_bed_state && (g_ram[0xf404]&0x80))) {
      assert(main_module_index==3 && !submodule_index && !flag_is_link_immobilized && !link_pose_for_item && !link_player_handler_state);
      free_frames++;
      const uint16 target=0x1cf8;
      input=link_x_coord>target+1 ? 0x0040 : link_x_coord+1<target ? 0x0080 : 0x0020;
    }
    uint16 reversed=0,bits=input;
    for(unsigned i=0;i<16;i++,bits>>=1)reversed=(reversed<<1)|(bits&1);
    sn->portAutoRead[0]=reversed;
    // Run from the wait through the actual original main iteration.
    steps=0;
    do {
      assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
    } while(c->k!=0x80 || c->pc!=0x8088 || c->sp!=0x1ff);
    // External NMI scheduling; the CPU takes its own vector and RTI.
    sn->cpu->nmiWanted=true;
    do {
      assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
    } while(c->k!=0x80 || c->pc!=0x8088 || c->sp!=0x1ff);
    uint16 prev_x=link_x_coord,prev_y=link_y_coord;
    unsigned previous_follower_index=tagalong_var2;
    ZeldaRunFrameInternal(input,1);
    follower_updates+=free_frames && previous_follower_index!=tagalong_var2;
    if(free_frames && (prev_x!=link_x_coord || prev_y!=link_y_coord)) moved=true;
    unsigned raw=0,out=0,extra=0,sram=0;
    for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=ref_ram[i]){raw++; if(i>=16 && !(i>=0xbd && i<=0xcd) && !(route!=kAstWorldLoad_Overworld && ((i>=0x7c && i<=0x7f)||(i>=0xb7 && i<=0xb9))) && !(i>minsp && i<=0x1ff)){if(i==0x74 || i==0x75) extra++; else {out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}}
    for(unsigned i=0;i<0x4000;i++)if(s[i]!=sn->cart->ram[i]){sram++;fprintf(stderr,"SRAM %04x %02x %02x\n",i,s[i],sn->cart->ram[i]);}
    unsigned vram=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
    if(vram){unsigned n=0;for(unsigned i=0;i<0x8000;i++)if(g_zenv.ppu->vram[i]!=sn->ppu->vram[i]){if(n++<30)fprintf(stderr,"VRAM %04x %04x %04x\n",i,g_zenv.ppu->vram[i],sn->ppu->vram[i]);}fprintf(stderr,"VRAM diff words %u\n",n);}
    unsigned cgram=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
    unsigned oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%02x%04x,%u,%u,%u,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,avatar,frame,steps,raw,out,extra,sram,vram,cgram,oam,c->k,c->pc,g_ram[0x10],g_ram[0x11],route,input,prev_x,prev_y,link_x_coord,link_y_coord,WORD(ref_ram[0x22]),WORD(ref_ram[0x20]),link_player_handler_state,player_sleep_in_bed_state,link_countdown_for_dash,link_pose_during_opening,text_render_state,messaging_module,dialogue_message_index,flag_is_link_immobilized,link_pose_for_item,free_frames);fflush(stdout);if(out || sram || vram || cgram || oam) return 1;
    }
    assert(seen_dialogue && messages==63 && moved && free_frames==32 && follower_updates>0);
    assert(g_ram[0xf3ce]==1 && g_ram[0xf404]&0x80 && g_ram[0xf3c8] && !player_sleep_in_bed_state && !link_player_handler_state);
    fprintf(stderr,"WEEK4_OPENING_PASS %u %u %u\n",id,avatar,free_frames);
  }
  snes_free(sn);return 0;
}
