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
  // Only direct-page call scratch and the actual touched CPU stack.
  if (memcmp(g_ram+16,ref_ram+16,minsp-15) || memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    if (i < 16 || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  if(diff || sr || v || cg || oa) fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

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
// Current headless PPU reads $213C as $FF. Independently supply the same
// counter sample to the native RNG; this does not claim raster timing parity.
static uint8 Counter(void *unused) { (void)unused; return 0xff; }
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  unsigned contact=0,move=0,rng=0,recoil=0,wall=0,zap=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<1024;f++) {
    Clear(sn);player_is_indoors=(f>>9)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0x0d;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480+(f&7));Sprite_SetY(k,0x670+((f>>3)&7));
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=Sprite_GetX(k)+(int[]){0,12,-12,32,-32,64,-64,128}[(f>>4)&7];link_y_coord=Sprite_GetY(k)+8;
    link_x_coord_prev=link_x_coord;link_y_coord_prev=link_y_coord;
    button_b_frames=(f&128)?3:0;link_direction_facing=(f>>5)&6;
    link_sword_type=1+(f>>7&3);link_armor=(f>>5)%3;
    Sprite_LoadAstDamageData();
    sprite_graphics[k]=(f>>4)%6;sprite_subtype2[k]=f;sprite_delay_aux1[k]=f&1?f:0;
    sprite_delay_main[k]=(f&2)?0:42;frame_counter=f>>2;byte_7E0FA1=f*17;
    sprite_x_vel[k]=(uint8)(int8)(f&4?-3:3);sprite_y_vel[k]=(uint8)(int8)(f&8?-2:2);
    sprite_x_subpixel[k]=f*13;sprite_y_subpixel[k]=f*19;
    sprite_F[k]=(f&16)?(uint8[]){0,1,4,8,12,20,128,144}[(f>>5)&7]:0;
    sprite_x_recoil[k]=f&32?0x10:0xf0;sprite_y_recoil[k]=f&64?0xf0:0x10;
    sprcoll_x_base=0x400;sprcoll_y_base=0x600;sprcoll_x_size=sprcoll_y_size=0x200;
    // Exercise floor and solid tile collision on both maps (map16 id 0
    // outdoors, genuine tile attributes indoors).
    if(player_is_indoors) memset(dung_bg2_attr_table,f&128?1:0,0x2000);
    if(f&256) { sprcoll_x_base=0x600; sprcoll_y_base=0x800; }
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    uint16 px=Sprite_GetX(k),py=Sprite_GetY(k);uint8 seed=byte_7E0FA1;
    SpriteActive_Main(k);
    zap+=link_electrocute_on_touch!=0;contact+=link_auxiliary_state!=0;move+=px!=Sprite_GetX(k)||py!=Sprite_GetY(k);rng+=seed!=byte_7E0FA1;recoil+=sprite_F[k]!=0;wall+=sprite_wallcoll[k]!=0;
    if(!Compare(sn,ref_ram,minsp,week,k,f,"buzzblob_active",steps))return 1;
  }
  assert(contact && move && rng && recoil && wall && zap);
  fprintf(stderr,"BUZZ_ACTIVE,%u,%u,%u,%u,%u,%u\n",contact,move,rng,recoil,wall,zap);
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    Clear(sn);player_is_indoors=(f>>7)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0x0d;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480);Sprite_SetY(k,0x670);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=Sprite_GetX(k)+(f&1?0:8);
    link_y_coord=Sprite_GetY(k)+(f&2?0:8);
    link_x_coord_prev=link_x_coord;link_y_coord_prev=link_y_coord;
    button_b_frames=0x80;link_direction_facing=0;
    sprite_hit_timer[k]=(f&4)?0x81:1;
    link_is_on_lower_level=(f>>3)&1;sprite_floor[k]=(f>>4)&1;
    countdown_for_blink=(f&32)?3:0;link_disable_sprite_damage=(f&64)?1:0;
    link_sword_type=4;link_armor=f%3;
    link_item_in_hand=0;
    frame_counter=k; sprite_delay_main[k]=42;
    sprite_graphics[k]=1; sprite_D[k]=0;
    sprcoll_x_base=0x400;sprcoll_y_base=0x600;sprcoll_x_size=sprcoll_y_size=0x200;
    Sprite_LoadAstDamageData();
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"buzzblob_hit_timer",steps))return 1;
  }
  unsigned sword_damage=0,sword_zap=0,hammer_zap=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<4096;f++) {
    Clear(sn);player_is_indoors=(f>>11)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0x0d;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480);Sprite_SetY(k,0x670);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=Sprite_GetX(k)+(int[]){0,8,-8,16}[(f>>2)&3];
    link_y_coord=Sprite_GetY(k)+(int[]){0,8,-8,16}[(f>>4)&3];
    link_x_coord_prev=link_x_coord;link_y_coord_prev=link_y_coord;
    button_b_frames=(uint8[]){3,6,9,0x80}[(f>>6)&3];link_direction_facing=(f>>8&3)*2;
    link_sword_type=1+(f&3);link_armor=f%3;
    link_item_in_hand=(f&1024)?2:0;
    frame_counter=k; sprite_delay_main[k]=42;
    sprite_graphics[k]=1; sprite_D[k]=0;
    sprcoll_x_base=0x400;sprcoll_y_base=0x600;sprcoll_x_size=sprcoll_y_size=0x200;
    Sprite_LoadAstDamageData();
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"buzzblob_combat",steps))return 1;
    sword_damage+=!(f&1024) && sprite_give_damage[k]!=0;
    sword_zap+=!(f&1024) && link_electrocute_on_touch!=0;
    hammer_zap+=(f&1024) && link_electrocute_on_touch!=0;
  }
  assert(sword_damage && sword_zap && hammer_zap);
  fprintf(stderr,"BUZZ_COMBAT,%u,%u,%u\n",sword_damage,sword_zap,hammer_zap);
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<2048;f++) {
    Clear(sn);player_is_indoors=(f>>10)&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=0x0d;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    BG2HOFS_copy2=0x400;BG2VOFS_copy2=0x600;
    Sprite_SetX(k,0x480);Sprite_SetY(k,0x670);
    cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
    link_x_coord=0x110;link_y_coord=0x120;
    sprite_F[k]=f&255;frame_counter=(f>>8)*37;
    sprite_x_recoil[k]=(f&256)?0x20:0xe0;sprite_y_recoil[k]=(f&512)?0xe0:0x20;
    sprite_x_vel[k]=3;sprite_y_vel[k]=2;
    sprite_x_subpixel[k]=f*13;sprite_y_subpixel[k]=f*19;
    sprite_delay_main[k]=42; sprite_graphics[k]=1;
    sprcoll_x_base=0x400;sprcoll_y_base=0x600;sprcoll_x_size=sprcoll_y_size=0x200;
    if (player_is_indoors) memset(dung_bg2_attr_table,f&512?1:0,0x2000);
    oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;WORD(g_ram[4])=0x82a2;
    cur_object_index=k;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
    SpriteActive_Main(k);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"buzzblob_recoil",steps))return 1;
  }
  snes_free(sn);return 0;
}
