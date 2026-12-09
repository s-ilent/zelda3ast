#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/load_gfx.h"
// $9B:E769: write a rectangular palette from bank 9B, advance row stride.
int main(int argc,char **argv) {
  assert(argc==4); unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(rs==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0,steps_total=0;
  for(unsigned bank=0;bank<2;bank++)for(unsigned row=0;row<8;row++)for(unsigned col=0;col<8;col++)for(unsigned width=1;width<=8;width++)for(unsigned height=1;height<=8;height++) {
    if(col+width>16||row+height>16)continue;
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof(ref_ram));
    memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    for(unsigned i=0;i<0x400;i++)g_ram[0xc300+i]=(uint8)(i*19+row*7+height);
    uint16 addr=0xde3a+2*(row*8+col),dst=row*32+col*2;
    uint16 colors[64];const uint8 *raw=rom+0x1b*0x8000+(addr&0x7fff);
    for(unsigned i=0;i<width*height;i++)colors[i]=raw[i*2]|raw[i*2+1]<<8;
    overworld_palette_aux_or_main=bank*0x200;
    WORD(g_ram[0])=addr;WORD(g_ram[4])=0xa5a5;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x9b;c->pc=0xe769;c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0);c->a=dst;c->x=width-1;c->y=height-1;WORD(ref_ram[0x1fe])=0x7fff;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x9b||c->pc!=0x8000||c->sp!=0x1ff){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    Palette_LoadMultiple(colors,dst,width-1,height-1);
    unsigned diff=0;
    for(unsigned i=0;i<sizeof(ref_ram);i++)if((i>=16||i==4||i==5)&&!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
    if(diff||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))){fprintf(stderr,"week=%u bank=%u row=%u col=%u width=%u height=%u diff=%u\n",week,bank,row,col,width,height,diff);return 1;}
    assert(WORD(g_ram[4])==dst+32*height);
    cases++;steps_total+=steps;
  }
  printf("week=%u cases=%u steps=%u\n",week,cases,steps_total);snes_free(sn);return 0;
}
