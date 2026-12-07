#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/nmi.h"
#include "src/dungeon.h"
#include "snes/snes_regs.h"
#include "snes/dma.h"

static unsigned run_to(Snes *sn, unsigned bank, unsigned start, unsigned end, unsigned flags, unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=bank;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,flags);c->a=c->x=c->y=0;
  unsigned steps=0;*minsp=c->sp;
  while(c->k!=bank||c->pc!=end){assert(++steps<10000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*minsp)*minsp=c->sp;}
  return steps;
}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  if(week)ZeldaInitializeAst();else ZeldaInitialize();
  ZeldaSetLanguage(NULL);if(week)assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,stage,fixture,flag,dst,steps,wram_raw,wram_nonstack,vram_differences,cgram_differences,oam_differences");
  const unsigned dest[]={0,0x100,0x6000,0x7c00,0x7f38,0x7fff,0xffff,0x8000};
  for(unsigned f=0;f<8;f++)for(unsigned flag=0;flag<4;flag++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);
    // Distinct patterns in overlapping original/ALTTP HUD source regions, sentinel VRAM elsewhere.
    for(unsigned i=0;i<0x220;i++)g_ram[0xc700+i]=(uint8)(i*13+f*29+(i>>8));
    for(unsigned i=0;i<0x8000;i++)g_zenv.ppu->vram[i]=sn->ppu->vram[i]=(uint16)(i*29+0x1234);
    flag_update_hud_in_nmi=flag;word_7E0219=dest[f];
    memcpy(ref_ram,g_ram,0x20000);
    // Enter at actual HUD DMA block: channel 0 already set for word writes, VMAIN increments on high byte.
    snes_write(sn,0x2115,0x80);snes_write(sn,0x4300,1);snes_write(sn,0x4301,0x18);
    unsigned minsp,steps=run_to(sn,0x80,week?0x8d29:0x8b67,week?0x8d49:0x8b87,0x20,&minsp);
    NMI_UploadHud();unsigned v=0,raw=0;for(unsigned i=0;i<0x8000;i++)v+=g_zenv.ppu->vram[i]!=sn->ppu->vram[i];
    for(unsigned i=0;i<0x20000;i++)raw+=g_ram[i]!=ref_ram[i];
    unsigned cg=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0,oa=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,hud-dma,%u,%u,%04x,%u,%u,%u,%u,%u,%u\n",week,f,flag,dest[f],steps,raw,raw,v,cg,oa);fflush(stdout);if(v||raw||cg||oa)return 1;
    // Exercise production NMI dispatcher with unrelated DMA paths disabled.
    // Reference here is the isolated HUD DMA block, NOT a full reference NMI.
    for(unsigned i=0;i<0x8000;i++)g_zenv.ppu->vram[i]=(uint16)(i*29+0x1234);
    nmi_disable_core_updates=1;
    // The isolated reference HUD block explicitly uses a preconfigured VRAM DMA channel.
    dma_write(g_zenv.dma,0x4300,1);dma_write(g_zenv.dma,0x4301,0x18);
    NMI_DoUpdates();
    v=0;for(unsigned i=0;i<0x8000;i++)v+=g_zenv.ppu->vram[i]!=sn->ppu->vram[i];
    assert(!flag_update_hud_in_nmi && !flag_update_cgram_in_nmi && !memcmp(g_zenv.ppu->oam,g_ram+0x800,0x220));
    if(v)return 1;
  }
  for(unsigned f=0;f<32;f++)for(unsigned resume=0;resume<2;resume++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    for(unsigned i=0;i<0x20000;i++)g_ram[i]=(uint8)(i*7+(i>>8)*13+f*11);
    death_var5=resume?(f+1):0;memcpy(ref_ram,g_ram,0x20000);
    unsigned minsp,steps=run_to(sn,0x82,week?0xcf15:0xd8b3,week?0xcfe9:0xd987,0x34,&minsp);
    Dungeon_SaveOverworldEntranceState();unsigned raw=0,out=0;
    for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]){raw++;if(!(i>minsp&&i<=0x1ff)){if(out<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);out++;}}
    printf("%u,entrance-backup,%u,%u,0000,%u,%u,%u,0,0,0\n",week,f,resume,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  if(week)for(unsigned ep=0;ep<4;ep++)for(unsigned i=0;i<93;i++)for(unsigned route=0;route<3;route++){
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    for(unsigned j=0;j<0x20000;j++)g_ram[j]=(uint8)(j*7+(j>>8)*13+i*11+ep*23);
    WORD(g_ram[0x2b2])=ep*2;WORD(g_ram[0xf3ce])=route==1?4:0;WORD(death_var4)=route==2?1:0;
    death_var5=i&1;WORD(which_entrance)=i;WORD(g_ram[0xf406])=i%3;
    memcpy(ref_ram,g_ram,0x20000);
    unsigned minsp,steps=run_to(sn,0x82,0xcf15,0xd1df,0x34,&minsp);
    Dungeon_LoadEntrance();unsigned raw=0,out=0;
    for(unsigned j=0;j<0x20000;j++)if(g_ram[j]!=ref_ram[j]){raw++;if(!(j>minsp&&j<=0x1ff)){if(out<25)fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]);out++;}}
    printf("%u,entrance-full,%u,%u,%04x,%u,%u,%u,0,0,0\n",week,i,route,ep,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
