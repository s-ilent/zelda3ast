// Isolated, original dispatch comparisons. No emulated production path.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/sprite_main.h"
#include "src/misc.h"
#include "src/ancilla.h"

static unsigned RunLocal(Snes *sn, unsigned bank, unsigned entry, unsigned x, bool long_return, unsigned *minsp) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = entry; c->dp = 0; c->e = false; c->sp = 0x1ff;
  cpu_setFlags(c, 0x34); c->a = c->y = 0; c->x = x;
  unsigned n = 0; *minsp = c->sp;
  while (!(c->sp == 0x1ff && snes_read(sn, (c->k << 16) | c->pc) == (long_return ? 0x6b : 0x60))) {
    assert(++n < 1000000); cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
    if (c->sp < *minsp) *minsp = c->sp;
  }
  assert(c->k == bank); return n;
}
static void CheckMemory(Snes *sn, unsigned minsp, bool dp) {
  unsigned diffs = 0;
  for (unsigned i=0;i<0x20000;i++) if (g_ram[i] != sn->ram[i]) {
    if ((dp && i<16) || (i>minsp && i<=0x1ff)) continue;
    if (diffs++ < 20) fprintf(stderr,"WRAM %05x native %02x reference %02x\n",i,g_ram[i],sn->ram[i]);
  }
  assert(!diffs);
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
int main(int argc,char **argv) {
  assert(argc==5); size_t os,rs,as;
  uint8 *orig=ReadWholeFile(argv[1],&os), *rest=ReadWholeFile(argv[2],&rs), *assets=ReadWholeFile(argv[3],&as);
  unsigned w=atoi(argv[4]);assert(os==0x100000&&rs==0x400000&&w>=1&&w<=4);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,w,false));assert(ZeldaConfigureAstCampaign(orig,os,w));
  uint8 ref_ram[0x20000], rest_ram[0x20000]; Snes *sn=snes_init(ref_ram),*sr=snes_init(rest_ram);
  cart_load(sn->cart,1,orig,os,0x4000);cart_load(sr->cart,1,rest,rs,0x4000);
  unsigned entry=w<3?0x9af0:0x9aeb;
  // Check actual original and restoration dispatcher entries, not just the
  // two tiny bodies. Episode four's index is 6 in all four original ROMs.
  unsigned calls=0, steps=0, rest_steps=0;
  for(unsigned f=0;f<64;f++)for(unsigned start=0;start<=4;start++){
    snes_reset(sn,true);snes_reset(sr,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    // Independent common synthetic input; nonzero surrounding fields guard
    // against accidentally changing timers/coordinates/inventory.
    for(unsigned i=0;i<0x20000;i++)g_ram[i]=ref_ram[i]=rest_ram[i]=(uint8)(i*17+f*29);
    WORD(g_ram[0x2b2])=WORD(ref_ram[0x2b2])=WORD(rest_ram[0x2b2])=6;
    player_sleep_in_bed_state=ref_ram[0x37c]=rest_ram[0x37c]=start;
    link_player_handler_state=ref_ram[0x5d]=rest_ram[0x5d]=0x16;
    for(unsigned j=0;j<8;j++){
      unsigned minsp,rsmin;steps+=RunLocal(sn,0x87,entry,0,false,&minsp);
      rest_steps+=RunLocal(sr,0x87,entry,0,false,&rsmin);
      LinkState_Sleeping();CheckMemory(sn,minsp,false);
      assert(!memcmp(ref_ram,rest_ram,sizeof(ref_ram)));
      assert(player_sleep_in_bed_state==(start+j+1>4?4:start+j+1));calls++;
    }
  }
  // Exercise all final-episode states, exact camera boundaries, and highest
  // live $76 search, including a lower slot with a different position.
  static const uint16 offsets[]={0,0x78,0x79,0x7a,0xff,0x100,0x101,0xffff};
  unsigned scroll_calls=0,scroll_steps=0,scroll_rest_steps=0;
  for(unsigned state=5;state<=7;state++)for(unsigned v=0;v<8;v++)
  for(unsigned imm=0;imm<4;imm++)for(unsigned sub=0;sub<2;sub++)
  for(unsigned actor=0;actor<5;actor++)for(unsigned slot=0;slot<16;slot++){
    snes_reset(sn,true);snes_reset(sr,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    WORD(g_ram[0x2b2])=6;player_sleep_in_bed_state=state;link_player_handler_state=0x16;
    flag_is_link_immobilized=imm;submodule_index=sub?2:0;BG2VOFS_copy2=offsets[v];
    WORD(g_ram[0])=0xabcd;
    sprite_state[slot]=actor?9:0;sprite_type[slot]=actor==1?0x16:0x76;
    Sprite_SetY(slot,actor==2?0x17f:actor==3?0x180:0x181);
    if(slot&&actor==4){sprite_state[0]=9;sprite_type[0]=0x76;Sprite_SetY(0,0x170);}
    memcpy(ref_ram,g_ram,0x20000);memcpy(rest_ram,g_ram,0x20000);
    unsigned minsp,rsmin;
    scroll_steps+=RunLocal(sn,0x87,entry,0,false,&minsp);
    scroll_rest_steps+=RunLocal(sr,0x87,entry,0,false,&rsmin);
    LinkState_Sleeping();CheckMemory(sn,minsp,false);
    assert(!memcmp(ref_ram,rest_ram,sizeof(ref_ram)));scroll_calls++;
  }
  // Consecutive camera-only sequence: state 5 to 6 to 7 with a fixed
  // active actor. This is not the original actor's movement/AI sequence.
  unsigned chain_calls=0,chain_steps=0,chain_rest_steps=0;
  for(unsigned slot=0;slot<16;slot++){
    snes_reset(sn,true);snes_reset(sr,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    WORD(g_ram[0x2b2])=6;player_sleep_in_bed_state=5;link_player_handler_state=0x16;
    BG2VOFS_copy2=0x79;sprite_state[slot]=9;sprite_type[slot]=0x76;Sprite_SetY(slot,0x17f);
    memcpy(ref_ram,g_ram,0x20000);memcpy(rest_ram,g_ram,0x20000);
    for(unsigned j=0;j<270;j++){
      unsigned minsp,rsmin;
      chain_steps+=RunLocal(sn,0x87,entry,0,false,&minsp);
      chain_rest_steps+=RunLocal(sr,0x87,entry,0,false,&rsmin);
      LinkState_Sleeping();CheckMemory(sn,minsp,false);
      assert(!memcmp(ref_ram,rest_ram,sizeof(ref_ram)));chain_calls++;
      if(j<135)assert(BG2VOFS_copy2==0x7a+j);
      else assert(BG2VOFS_copy2==0x100-(j-134));
    }
    assert(player_sleep_in_bed_state==6&&BG2VOFS_copy2==0x79);
    unsigned minsp,rsmin;
    chain_steps+=RunLocal(sn,0x87,entry,0,false,&minsp);
    chain_rest_steps+=RunLocal(sr,0x87,entry,0,false,&rsmin);
    LinkState_Sleeping();CheckMemory(sn,minsp,false);
    assert(!memcmp(ref_ram,rest_ram,sizeof(ref_ram)));chain_calls++;
    assert(player_sleep_in_bed_state==7&&BG2VOFS_copy2==0x79);
  }
  printf("chain,%u,%u,%u,%u\n",w,chain_calls,chain_steps,chain_rest_steps);
  printf("sleep,%u,%u,%u,%u\n",w,calls,steps,rest_steps);
  printf("scroll,%u,%u,%u,%u\n",w,scroll_calls,scroll_steps,scroll_rest_steps);
  unsigned elder_calls=0, elder_steps=0, advanced=0;
  // Full original elder wrapper, including draw/barrier and state dispatch.
  // In final episode the common post-dialogue body does not commit or release
  // player control. The later actor-driven handoff owns those operations.
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<96;f++){
    snes_reset(sn,true);snes_reset(sr,true);ppu_reset(g_zenv.ppu);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
    WORD(g_ram[0x2b2])=6;g_ram[0x1ffff]=6;
    sprite_state[k]=9;sprite_type[k]=0x16;player_is_indoors=1;main_module_index=3;
    sprite_subtype2[k]=15;frame_counter=(f&1)?32:0;submodule_index=(f&2)?2:0;
    player_sleep_in_bed_state=4;link_player_handler_state=0x16;
    sprite_flags2[k]=2;sprite_flags3[k]=0x10;sprite_oam_flags[k]=5;sprite_obj_prio[k]=0x20;
    Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);link_x_coord=0x1210;link_y_coord=0x1210;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;link_x_coord=0x1210+(f/32)*0x60;cur_object_index=k;Sprite_Get16BitCoords(k);
    g_ram[0xf36e]=0x60;g_ram[0xf36f]=(f&4)?0x30:0x60;
    g_ram[0xf340]=(f&8)?1:0;g_ram[0xf35a]=(f&16)?1:0;
    Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,0x20000);memcpy(rest_ram,g_ram,0x20000);
    unsigned minsp;
    elder_steps+=RunLocal(sn,0x85,0xe42d,k,true,&minsp);
    // Restored renderer has relocated menu/HUD wrappers. Only the original
    // body is authoritative for native gameplay, so compare the original.
    assert(ZeldaAstRunOpeningElder(k));CheckMemory(sn,minsp,true);
    assert(link_player_handler_state==0x16&&!g_ram[0xf3c8]);
    if(sprite_subtype2[k]==16){assert(player_sleep_in_bed_state==5);advanced++;}
    else assert(sprite_subtype2[k]==15&&player_sleep_in_bed_state==4);
    elder_calls++;
  }
  printf("elder,%u,%u,%u,%u\n",w,elder_calls,elder_steps,advanced);
  snes_free(sn);snes_free(sr);free(orig);free(rest);return 0;
}
