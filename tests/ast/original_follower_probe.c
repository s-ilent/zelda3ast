// Isolated, original dispatch comparisons. No emulated production path.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/sprite_main.h"
#include "src/misc.h"
#include "src/ancilla.h"
#include "src/tagalong.h"

static unsigned RunLocal(Snes *sn, unsigned bank, unsigned entry, unsigned x, unsigned a, bool long_return, unsigned *minsp) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = entry; c->dp = 0; c->e = false; c->sp = 0x1ff;
  cpu_setFlags(c, 0x34); c->a = a; c->y = 0; c->x = x;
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
static void Reset(Snes *sn) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);
}
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;uint8 *orig=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  unsigned w=atoi(argv[3]);assert(os==0x100000&&w>=1&&w<=4);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,w,false));assert(ZeldaConfigureAstCampaign(orig,os,w));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  unsigned long long steps=0;unsigned cases=0;
  for(unsigned k=0;k<20;k++)for(unsigned f=0;f<2048;f++){
    Reset(sn);g_ram[0xf3ce]=1;WORD(g_ram[0x2b2])=(w-1)*2;
    player_is_indoors=(f>>1)&1;main_module_index=player_is_indoors?3:5;
    static const unsigned subs[]={0,2,8,10,14,16,0x23,0};submodule_index=subs[(f>>2)&7];
    dungeon_room_index=(f&0x100)?0x25:0x0e;overworld_screen_index=(f&0x100)?0x13:0x00;
    flag_is_link_immobilized=(f>>5)&1;link_x_vel=(f&1)?16:0;link_y_vel=(f&0x40)?16:0;
    tagalong_var1=(k+(f>>7)%20)%20;tagalong_var2=k;tagalong_var5=(f>>9)&1;
    tagalong_var3=(f>>10)&1;tagalong_var7=(f&0x80)?k:(k+1)%20;
    g_ram[0x2b8]=(f>>6)%3;
    link_x_coord=0x1d00;link_y_coord=0x100;link_z_coord=(f&0x100)?12:0;link_direction_facing=(f&3)*2;
    link_is_on_lower_level=(f>>4)&3;link_is_running=(f>>5)&1;frame_counter=f&255;sort_sprites_setting=(f>>7)&1;
    static const unsigned states[]={0,4,8,9,19,0,0,0};link_player_handler_state=states[(f>>8)&7];related_to_hookshot=f&1;g_ram[0x1e85]=(f&0x80)?4:0;
    draw_water_ripples_or_grass=(f>>3)%3;swimcoll_var7[0]=(f>>4)&1;
    BG2HOFS_copy2=0x1c80;BG2VOFS_copy2=0x80;byte_7E02D7=f%3;
    for(unsigned j=0;j<27;j++){
      uint16 x=0x1c80+((j*13+f)%400)-80,y=0x80+((j*19+f)%300)-20;
      g_ram[0x1a36+j]=x;g_ram[0x1a51+j]=x>>8;g_ram[0x1a00+j]=y;g_ram[0x1a1b+j]=y>>8;
      g_ram[0x1a6c+j]=(f&0x100)?12:0;g_ram[0x1a87+j]=(j+f)&255;
    }
    scratch_1=(f&1)?0x100:0;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp;
    steps+=RunLocal(sn,0x89,0xa28c,0,0,false,&minsp);
    Follower_Main();CheckMemory(sn,minsp,true);cases++;
  }
  printf("follower,%u,%u,%llu\n",w,cases,steps);fflush(stdout);
  // Continuous follow, no reseed of history, index or animation fields.
  unsigned chain=0, wraps=0; unsigned long long chain_steps=0;
  for(unsigned start=0;start<20;start++){
    Reset(sn);g_ram[0xf3ce]=1;WORD(g_ram[0x2b2])=6;
    main_module_index=3;player_is_indoors=1;dungeon_room_index=0xe;
    tagalong_var1=tagalong_var2=start;link_x_coord=0x1d08;link_y_coord=0xe8;
    BG2HOFS_copy2=0x1c80;BG2VOFS_copy2=0x79;
    for(unsigned j=0;j<27;j++){
      g_ram[0x1a36+j]=link_x_coord;g_ram[0x1a51+j]=link_x_coord>>8;
      g_ram[0x1a00+j]=link_y_coord;g_ram[0x1a1b+j]=link_y_coord>>8;g_ram[0x1a87+j]=8;
    }
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp=0x1ff;
    for(unsigned f=0;f<240;f++){
      // Identical externally supplied player samples, not follower state.
      unsigned d=f/60;int dx=d==0?1:d==2?-1:0,dy=d==1?1:d==3?-1:0;
      link_x_coord=WORD(ref_ram[0x22])=link_x_coord+dx;link_y_coord=WORD(ref_ram[0x20])=link_y_coord+dy;
      link_x_vel=ref_ram[0x31]=dx;link_y_vel=ref_ram[0x30]=dy;
      link_direction_facing=ref_ram[0x2f]=dx?(dx>0?6:4):dy>0?2:0;
      frame_counter=ref_ram[0x1a]=f;flag_is_link_immobilized=ref_ram[0x2e4]=(f%40>=30);
      unsigned prev=tagalong_var1,sp;
      chain_steps+=RunLocal(sn,0x89,0xa28c,0,0,false,&sp);if(sp<minsp)minsp=sp;
      Follower_Main();CheckMemory(sn,minsp,true);wraps+=prev==19&&tagalong_var1==0;chain++;
    }
    assert(link_x_coord==0x1d08&&link_y_coord==0xe8);
  }
  printf("chain,%u,%u,%llu,%u\n",w,chain,chain_steps,wraps);fflush(stdout);
  // ROM-selected ordinary message triggers, including already-consumed and
  // wrong-episode cases. Actual follower-to-actor transformations excluded.
  unsigned triggers=0,shown=0;unsigned long long trigger_steps=0;
  static const unsigned rooms[]={0x1e,0x2e,0x25};
  for(unsigned j=0;j<3;j++)for(unsigned f=0;f<64;f++){
    Reset(sn);g_ram[0xf3ce]=1;WORD(g_ram[0x2b2])=(f&1)?0:6;
    player_is_indoors=(f>>1)&1;main_module_index=player_is_indoors?3:5;
    dungeon_room_index=overworld_screen_index=rooms[j];submodule_index=(f&4)?2:0;
    flag_is_link_immobilized=(f>>3)&1;tagalong_var5=(f>>4)&1;
    if(f&32)WORD(g_ram[player_is_indoors?0x2f2:0xf2c0+rooms[j]])=1;
    memcpy(ref_ram,g_ram,0x20000);unsigned sp;
    trigger_steps+=RunLocal(sn,0x89,0xa28c,0,0,false,&sp);Follower_Main();CheckMemory(sn,sp,true);
    shown+=dialogue_message_index==0x55+j;triggers++;
  }
  printf("trigger,%u,%u,%llu,%u\n",w,triggers,trigger_steps,shown);
  snes_free(sn);free(orig);return 0;
}
