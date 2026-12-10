#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "snes/dma.h"
void SpriteActive_Main(int k);
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t b,uint16_t a) {
  if(b>=0x10 && b<=0x12 && a>=0x5000 && a<0x6000) return c->ram[(b-0x10)*0x1000+a-0x5000];
  return __real_cart_read(c,b,a);
}
void __wrap_cart_write(Cart *c,uint8_t b,uint16_t a,uint8_t v) {
  if(b>=0x10 && b<=0x12 && a>=0x5000 && a<0x6000) {c->ram[(b-0x10)*0x1000+a-0x5000]=v;return;}
  __real_cart_write(c,b,a,v);
}
int main(int argc, char **argv) {
  assert(argc == 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  unsigned week = atoi(argv[3]);
  assert(week >= 1 && week <= 4 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom, rs, week, false));
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  uint8 ref[0x20000]; Snes *sn = snes_init(ref);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned count=0, kept=0, removed=0, steps=0;
  unsigned open=0, cap=0, quotes=0, paid=0, refused=0, declined=0;
  for (unsigned indoor=0; indoor<2; indoor++)
    for (unsigned ep=0; ep<4; ep++)
      for (unsigned loc=0; loc<256; loc++)
        for (unsigned k=0; k<16; k++) {
          unsigned f=(loc+k)%4;
          snes_reset(sn,true); ppu_reset(g_zenv.ppu);
          memset(g_ram,0,0x20000); memset(g_zenv.sram,0,0x4000);
          memset(sn->cart->ram,0,0x4000);
          sprite_state[k]=9; sprite_type[k]=0xd3; cur_object_index=k;
          player_is_indoors=indoor; g_ram[0x2b2]=ep*2;
          main_module_index=3; SpritePrep_LoadProperties(k);
          sprite_graphics[k]=loc&1; sprite_subtype2[k]=(loc>>1)&1;
          sprite_oam_flags[k]=7; sprite_head_dir[k]=f;
          frame_counter=loc; submodule_index=indoor?0:2;
          sprite_ai_state[k]=loc>>6;
          sprite_A[k]=2; sprite_B[k]=(loc>>2)&3; sprite_C[k]=40; sprite_E[k]=20;
          choice_in_multiselect_box=(loc>>3)&1;
          g_ram[0xf372]=g_ram[0xf373]=(uint8[]){0,2,4,6,7,0,2,4}[(k>>1)&7];
          if (g_ram[0xf372]==7 && ep!=3) g_ram[0xf372]=g_ram[0xf373]=6;
          WORD(g_ram[0xf360])=(uint16[]){0,50,100,500}[(k>>2)&3];
          WORD(g_ram[0xf362])=(loc&1)?1:0;
          g_ram[0x40c]=(loc&1)?0xff:4; g_ram[0xf371]=3;
          if (loc&0x20) filtered_joypad_L=0x80;
          Sprite_SetX(k,0x1280); Sprite_SetY(k,0x1280);
          link_x_coord=0x1280+(int[]){-64,64,0,0}[(loc>>2)&3];
          link_y_coord=0x1280+(int[]){0,0,-64,64}[(loc>>2)&3];
          if ((loc&0x20) && loc<64) {
            link_x_coord=0x1280; link_y_coord=0x1270; link_direction_facing=2;
          }
          link_x_coord_prev=link_x_coord; link_y_coord_prev=link_y_coord;
          BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
          sprite_floor[k]=0; link_is_on_lower_level=(loc>>4)&1;
          Sprite_Get16BitCoords(k); Oam_ResetRegionBases();
          oam_cur_ptr=0x800; oam_ext_cur_ptr=0xa20;
          memset(g_ram+0x800,0xf0,0x200);
          memcpy(ref,g_ram,0x20000);
          Cpu *c=sn->cpu; c->k=c->db=0x86; c->pc=0x91b3; c->dp=0;
          c->e=false; c->sp=0x1fd; cpu_setFlags(c,0x30); c->a=c->y=0; c->x=k;
          WORD(ref[0x1fe])=0x7fff;
          unsigned n=0,minsp=c->sp;
          while(c->k!=0x86 || c->pc!=0x8000 || c->sp!=0x1ff) {
            assert(++n<300000); cpu_runOpcode(c);
            while(sn->dma->dmaBusy) dma_doDma(sn->dma);
            if(c->sp<minsp) minsp=c->sp;
          }
          SpriteActive_Main(k);
          for(unsigned i=16;i<0x20000;i++) if(!(i>minsp && i<=0x1ff) && g_ram[i]!=ref[i]) {
            fprintf(stderr,"week=%u indoor=%u ep=%u loc=%02x slot=%u f=%u WRAM %05x %02x %02x\n",week,indoor,ep,loc,k,f,i,g_ram[i],ref[i]); return 1;
          }
          assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
          assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
          assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
          assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
          if (indoor) {
            if (loc<64) {open+=sprite_ai_state[k]==1; cap+=sprite_ai_state[k]==3;}
            else if (loc<128) quotes+=sprite_ai_state[k]==2;
            else if (loc<192) {
              if (!choice_in_multiselect_box) declined++;
              else if (dialogue_message_index==0x122) refused++;
              else if (WORD(g_ram[0x2b4])) paid++;
            }
          }
          count++; steps+=n; kept+=sprite_state[k]==9; removed+=sprite_state[k]==0;
        }
  printf("week=%u cases=%u kept=%u removed=%u steps=%u\n",week,count,kept,removed,steps);
  printf("open=%u capped=%u quotes=%u paid=%u refused=%u declined=%u\n",open,cap,quotes,paid,refused,declined);
  assert(open && cap && quotes && paid && refused && declined);
  snes_free(sn); return 0;
}
