// Compare original dash initiation and release before movement/dust begins.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "snes/dma.h"

int main(int argc, char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]); assert(week>=1 && week<=4);
  size_t rs,as; uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false)); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000]; Snes *sn=snes_init(ref); cart_load(sn->cart,1,rom,rs,0x4000);
  sn->astReference=true;
  unsigned counts[2]={0}; unsigned long long steps[2]={0};
  for(unsigned mode=0;mode<2;mode++) for(unsigned side=0;side<2;side++)
    for(unsigned k=0;k<15;k++) for(unsigned f=0;f<256;f++) {
      memset(g_ram,0,sizeof ref); ZeldaSetMainModule(side?7:9); player_is_indoors=side;
      g_ram[0xf3ce]=k; g_ram[0x2cf]=f%27;g_ram[0x2d0]=f;
      for(unsigned i=0;i<108;i++)g_ram[0x1a00+i]=i*13+f;
      link_is_on_lower_level=f&1;link_direction_facing=(f>>1)&6;
      link_x_coord=0x1280;link_y_coord=0x1240;BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
      button_mask_b_y=f;button_b_frames=f%16;link_speed_setting=f&15;
      if(!mode) {
        player_on_somaria_platform=(f>>4)&1;flag_is_sprite_to_pick_up=(f>>5)&1;
        flag_is_ancilla_to_pick_up=(f>>6)&1;link_state_bits=(f&128)|1;
        bitfield_for_a_button=f;link_item_in_hand=f;bitmask_of_dragstate=f;
        link_moving_against_diag_tile=f;
      } else {
        link_is_running=f&1;link_countdown_for_dash=1+f%29;link_player_handler_state=kPlayerState_StartDash;
        link_disable_sprite_damage=f&1;link_cant_change_direction=f&3;
        link_animation_steps=f&7;fallhole_var2=f;index_of_dashing_sfx=f;
      }
      memcpy(ref,g_ram,sizeof ref); Cpu *c=sn->cpu;c->k=c->db=0x87;
      c->pc=mode?0x8fa0:(week>=3?0xb276:0xb27b);c->dp=0;c->e=false;c->sp=0x1fd;
      cpu_setFlags(c,0x30); c->a=c->x=c->y=0;WORD(ref[0x1fe])=0x7fff;
      unsigned n=0,low=c->sp;
      while(c->k!=0x87||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<50000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;while(sn->dma->dmaBusy)dma_doDma(sn->dma);}
      if(mode) LinkState_Dashing(); else Link_PerformDash();
      unsigned diff=0;
      for(unsigned i=0;i<sizeof ref;i++)if(!(i>low&&i<=0x1ff)&&g_ram[i]!=ref[i]){if(diff++<12)fprintf(stderr,"%05x native=%02x original=%02x\n",i,g_ram[i],ref[i]);}
      if(diff){fprintf(stderr,"week=%u mode=%u side=%u follower=%u fixture=%u\n",week,mode,side,k,f);return 1;}
      assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof sn->ppu->vram));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof sn->ppu->cgram));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof sn->ppu->oam));
      counts[mode]++;steps[mode]+=n;
    }
  printf("week=%u start=%u release=%u start_steps=%llu release_steps=%llu\n",week,counts[0],counts[1],steps[0],steps[1]);return 0;
}
