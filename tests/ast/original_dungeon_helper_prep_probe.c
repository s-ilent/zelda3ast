#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "snes/dma.h"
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
  for (unsigned indoor=0; indoor<2; indoor++)
    for (unsigned ep=0; ep<4; ep++)
      for (unsigned loc=0; loc<256; loc++)
        for (unsigned k=0; k<16; k++) {
          unsigned f=(loc+k)%4;
          snes_reset(sn,true); ppu_reset(g_zenv.ppu);
          memset(g_ram,0,0x20000); memset(g_zenv.sram,0,0x4000);
          memset(sn->cart->ram,0,0x4000);
          sprite_state[k]=8; sprite_type[k]=0xd3; cur_object_index=k;
          player_is_indoors=indoor; g_ram[0x2b2]=ep*2;
          dungeon_room_index=overworld_screen_index=loc;
          Sprite_SetX(k, (uint16[]){0x1200,0x12fc,0xfffc,0}[f]);
          Sprite_SetY(k, (uint16[]){0x3400,0x34fc,0xfffc,0}[f]);
          sprite_graphics[k]=0xfe; sprite_subtype2[k]=0x81; sprite_ai_state[k]=3;
          sprite_ignore_projectile[k]=f==3?255:0;
          memcpy(ref,g_ram,0x20000);
          Cpu *c=sn->cpu; c->k=c->db=0x86; c->pc=0x8667; c->dp=0;
          c->e=false; c->sp=0x1fd; cpu_setFlags(c,0x30); c->a=c->y=0; c->x=k;
          WORD(ref[0x1fe])=0x7fff;
          unsigned n=0,minsp=c->sp;
          while(c->k!=0x86 || c->pc!=0x8000 || c->sp!=0x1ff) {
            assert(++n<10000); cpu_runOpcode(c);
            while(sn->dma->dmaBusy) dma_doDma(sn->dma);
            if(c->sp<minsp) minsp=c->sp;
          }
          assert(Sprite_TryInitializeAst(k));
          for(unsigned i=16;i<0x20000;i++) if(!(i>minsp && i<=0x1ff) && g_ram[i]!=ref[i]) {
            fprintf(stderr,"week=%u indoor=%u ep=%u loc=%02x slot=%u f=%u WRAM %05x %02x %02x\n",week,indoor,ep,loc,k,f,i,g_ram[i],ref[i]); return 1;
          }
          assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
          assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
          assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
          assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
          count++; steps+=n; kept+=sprite_state[k]==9; removed+=sprite_state[k]==0;
        }
  printf("week=%u cases=%u kept=%u removed=%u steps=%u\n",week,count,kept,removed,steps);
  snes_free(sn); return 0;
}
