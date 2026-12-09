#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite.h"

// Original $86:D560: normal RTS or discard the caller's return address on clip.
int main(int argc, char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]); assert(week>=1 && week<=4);
  size_t rs,as; uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(rs==0x100000 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,clipped=0,killed=0,steps_total=0;
  for(unsigned k=0;k<16;k++)for(unsigned xi=0;xi<8;xi++)for(unsigned yi=0;yi<8;yi++)
  for(unsigned f=0;f<16;f++) {
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); memset(g_ram,0,sizeof(ref_ram));
    memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
    BG2HOFS_copy2=0x400; BG2VOFS_copy2=0x600;
    static const int16 offsets[]={-65,-64,-1,0,127,303,304,305};
    cur_sprite_x=BG2HOFS_copy2+offsets[xi]; cur_sprite_y=BG2VOFS_copy2+offsets[yi];
    Sprite_SetX(k,cur_sprite_x); Sprite_SetY(k,cur_sprite_y);
    player_is_indoors=(f>>2)&1; sprite_N_word[k]=f&8?0xffff:0x31+k;
    if(sprite_N_word[k]!=0xffff)g_ram[0x1ef80+(sprite_N_word[k]>>3)]=0xff;
    sprite_state[k]=9; sprite_pause[k]=0x55; sprite_z[k]=(f*19)&255;
    sprite_flags4[k]=f&1?0x20:0; sprite_defl_bits[k]=(f&2?0x80:0)|(f&8?0x40:0);
    sprite_oam_flags[k]=(uint8)(f*37+k*11); sprite_obj_prio[k]=(uint8)(f*53+k*7);
    WORD(g_ram[4])=(uint16)(0x1234+f*0x1111+k);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu; c->k=c->db=0x86; c->pc=0xd560; c->dp=0; c->e=false; c->sp=0x1fb;
    cpu_setFlags(c,0x30); c->a=c->y=0; c->x=k;
    WORD(ref_ram[0x1fc])=0x7fff; WORD(ref_ram[0x1fe])=0x8000;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x86 || !((c->pc==0x8000 && c->sp==0x1fd)||(c->pc==0x8001 && c->sp==0x1ff))) {
      assert(++steps<1000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    PrepOamCoordsRet info; bool off=Sprite_PrepOamCoordOrDoubleRet(k,&info);
    unsigned diff=0;
    // Explicitly compare all DP outputs $00-$05, no broad DP exemption here.
    for(unsigned i=0;i<sizeof(ref_ram);i++) if(!(i>=6 && i<16) && !(i>minsp && i<=0x1ff) && g_ram[i]!=ref_ram[i]) {
      if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);
    }
    if(diff || off!=(c->pc==0x8001) || info.x!=WORD(ref_ram[0]) || info.y!=WORD(ref_ram[2]) || info.flags!=ref_ram[5] || info.r4!=ref_ram[4] ||
       memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))) {
      fprintf(stderr,"week=%u slot=%u x=%u y=%u fixture=%u off=%u pc=%04x diff=%u\n",week,k,xi,yi,f,off,c->pc,diff);return 1;
    }
    cases++;clipped+=off;killed+=sprite_state[k]==0;steps_total+=steps;
  }
  printf("week=%u cases=%u clipped=%u killed=%u steps=%u\n",week,cases,clipped,killed,steps_total); snes_free(sn);return 0;
}
