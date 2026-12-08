// Isolated, original dispatch comparisons. No emulated production path.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/sprite_main.h"
#include "src/misc.h"
#include "src/ancilla.h"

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
  assert(argc==4);size_t os,as;
  uint8 *orig=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  unsigned w=atoi(argv[3]);assert(os==0x100000&&w>=1&&w<=4);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,w,false));assert(ZeldaConfigureAstCampaign(orig,os,w));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  static const unsigned entries[]={0xb962,0xbf10,0xc654,0xc108};
  // Each relocated entry is taken from the original actor's actual calls.
  for (unsigned pc=0;pc<3;pc++) {
    static const unsigned calls[]={0xf7de,0xf822,0xf870};
    const uint8 *op=orig+5*0x8000+(calls[pc]&0x7fff);
    assert(op[0]==0x22 && (op[1]|op[2]<<8)==entries[w-1] && op[3]==0x9f);
  }
  static const uint16 d[]={0,1,2,0xffff,0xfffe,0x7f,0x80,0x81,0xff7f,0x100,0xff00,0x7fff,0x8000};
  static const uint8 speeds[]={0,1,12,15,16,17,24,31,32,63,127,128,240,241,255};
  unsigned long long steps=0;unsigned cases=0,arrivals=0;
  for(unsigned k=0;k<16;k++)for(unsigned i=0;i<sizeof(d)/sizeof(*d);i++)for(unsigned j=0;j<sizeof(d)/sizeof(*d);j++)for(unsigned v=0;v<sizeof(speeds);v++){
    Reset(sn);cur_object_index=k;
    uint16 x=0x1cf8,y=0x0180;Sprite_SetX(k,x+d[i]);Sprite_SetY(k,y+d[j]);
    sprite_x_subpixel[k]=(i*23+j*11+k*17+v)&255;sprite_y_subpixel[k]=(i*7+j*31+k*13+v)&255;
    WORD(g_ram[0x1e62])=x;WORD(g_ram[0x1e64])=y;memcpy(ref_ram,g_ram,0x20000);
    unsigned minsp;steps+=RunLocal(sn,0x9f,entries[w-1],k,speeds[v],true,&minsp);
    bool reached=Sprite_AstMoveToTarget(k,x,y,speeds[v]);
    if (reached==sn->cpu->c){fprintf(stderr,"carry mismatch k%u i%u j%u speed%u\n",k,i,j,speeds[v]);abort();}
    CheckMemory(sn,minsp,true);cases++;arrivals+=reached;
  }
  printf("move,%u,%u,%llu,%u\n",w,cases,steps,arrivals);fflush(stdout);
  // Independently continue the two scripted movement legs and the final
  // approach without reseeding positions, fractions, velocities or goals.
  unsigned chain_calls=0,chain_steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned leg=0;leg<3;leg++){
    Reset(sn);cur_object_index=k;
    static const uint16 tx[]={0x1cf8,0x1ce8,0x1d08},ty[]={0x0180,0x00ee,0x00e8};
    static const uint16 sx[]={0x1cf8,0x1cf8,0x1ce8},sy[]={0x01e0,0x0180,0x00ee};
    unsigned speed=leg==2?12:16;
    Sprite_SetX(k,sx[leg]);Sprite_SetY(k,sy[leg]);
    WORD(g_ram[0x1e62])=tx[leg];WORD(g_ram[0x1e64])=ty[leg];
    memcpy(ref_ram,g_ram,0x20000);
    unsigned minsp=0x1ff;bool reached=false;
    for(unsigned f=0;!reached;f++){
      assert(f<512);unsigned sp;
      chain_steps+=RunLocal(sn,0x9f,entries[w-1],k,speed,true,&sp);
      if(sp<minsp)minsp=sp;
      reached=Sprite_AstMoveToTarget(k,tx[leg],ty[leg],speed);
      assert(reached!=sn->cpu->c);CheckMemory(sn,minsp,true);chain_calls++;
    }
    assert(Sprite_GetX(k)==tx[leg]&&Sprite_GetY(k)==ty[leg]);
  }
  printf("chain,%u,%u,%u,48\n",w,chain_calls,chain_steps);fflush(stdout);
  cases=0;steps=0;unsigned handed=0;
  for(unsigned k=0;k<16;k++)for(unsigned state=12;state<=18;state++)for(unsigned f=0;f<128;f++){
    Reset(sn);
    WORD(g_ram[0x2b2])=6;g_ram[0x1ffff]=6;
    sprite_state[k]=9;sprite_type[k]=0x76;player_is_indoors=1;main_module_index=(f&64)?0x17:3;
    sprite_ai_state[k]=state;frame_counter=(f&1)?8:0;submodule_index=(f&2)?2:0;
    sprite_pause[k]=(f&4)?1:0;sprite_delay_aux2[k]=(f&8)?1:0;
    sprite_B[k]=f%27;sprite_D[k]=(f>>4)&3;sprite_graphics[k]=f&1;
    sprite_flags2[k]=2;sprite_flags3[k]=0x10;sprite_oam_flags[k]=5;sprite_obj_prio[k]=0x20;
    uint16 x=state==15?0x1ce8:0x1cf8,y=state==15?0xee:0x180;
    Sprite_SetX(k,x+((f&16)?0:8));Sprite_SetY(k,y+((f&32)?0:9));
    link_x_coord=x;link_y_coord=y-8;
    BG2HOFS_copy2=0x1c00;BG2VOFS_copy2=(f&16)?0x100:0xff;cur_object_index=k;Sprite_Get16BitCoords(k);
    player_sleep_in_bed_state=7;link_player_handler_state=0x16;sprite_E[k]=0x16;flag_is_link_immobilized=1;
    if(f&32){unsigned j=k==15?14:15;sprite_state[j]=9;sprite_type[j]=0x16;}
    Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp;
    steps+=RunLocal(sn,0x86,0x91b3,k,0,false,&minsp);
    assert(Sprite_AstRunZeldaOpening(k));
    CheckMemory(sn,minsp,true);cases++;handed+=sprite_state[k]==0;
  }
  printf("actor,%u,%u,%llu,%u\n",w,cases,steps,handed);
  snes_free(sn);free(orig);return 0;
}
