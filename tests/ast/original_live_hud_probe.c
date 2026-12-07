#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/hud.h"
#include "src/misc.h"
static unsigned run(Snes *sn,unsigned addr,unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=0x8a;c->pc=addr;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned n=0;*minsp=c->sp;
  while(!(c->k==0x8a && c->sp==0x1ff && snes_read(sn,0x8a0000|c->pc)==0x6b)) {assert(++n<20000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<*minsp)*minsp=c->sp;}
  return n;
}
static unsigned compare(Snes *sn,unsigned minsp,unsigned *raw) {
  unsigned n=0;*raw=0;
  for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=sn->ram[i]) {++*raw;if(i>=16 && !(i>minsp&&i<=0x1ff)) {if(n<30)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);n++;}}
  return n;
}
static void score(unsigned a,unsigned b) {WORD(g_ram[0xf360])=a;g_ram[0xf362]=a>>16;WORD(g_ram[0xf363])=b;g_ram[0xf365]=b>>16;}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);unsigned d=week>=3?2:0;
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,stage,fixture,steps,wram_raw,wram_outside_scratch");
  static const unsigned goals[]={0,1,65535,65536,99999,100000,1000,2000};
  static const unsigned actual[]={0,0,65536,65535,99998,99999,2000,1000};
  for(unsigned f=0;f<1024;f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);memset(g_ram+0xc780,0x5a,398);
    main_module_index=3;hud_cur_item=0;g_ram[0xf36e]=(1+f%20)*8;g_ram[0xf36f]=(f&1)?g_ram[0xf36e]:8;g_ram[0xf370]=f%129;
    g_ram[0xf375]=(f&2)?4:0;g_ram[0xf374]=(f&4)?16:0;g_ram[0xf377]=(f&8)?4:0;g_ram[0xf378]=(f&16)?4:0;
    if ((f & 16) && (f & 64)) {g_ram[0xf340]=(f&128)?3:1;hud_cur_item=1;}
    g_ram[0xf372]=f%8;g_ram[0xf373]=(f>>3)%8;g_ram[0xf342]=f%10;g_ram[0xf379]=f%30;g_ram[0xf371]=(f&16)?255:f%10;
    g_ram[0xf37d]=f&1;g_ram[0x1e08]=f&2;g_ram[0x1e1e]=f&4;g_ram[0x19ec]=f&8;
    g_ram[0x1a]=f;g_ram[0x12e]=(f&32)?9:0;g_ram[0x12f]=(f&64)?8:0;g_ram[0xcfd]=f%16;
    g_ram[0x4ca]=(f&128)?3:0;g_ram[0x2e4]=(f&256)?1:0;
    if(f&512){g_ram[0x20a]=1;g_ram[0x208]=1+(f%3);g_ram[0x209]=f%4;}
    if(f%31==0)g_ram[0x200]=1;
    score(goals[f%8],actual[f%8]);
    for(unsigned j=0;j<4;j++)g_ram[0x4cb+j*2]=2*((f+j)%10);
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp,raw;unsigned steps=run(sn,0xb9f4-d,&minsp);Hud_RefillLogic();unsigned n=compare(sn,minsp,&raw);
    printf("%u,refill,%u,%u,%u,%u\n",week,f,steps,raw,n);fflush(stdout);if(n){fprintf(stderr,"fixture %u\n",f);return 1;}
  }
  for(unsigned f=0;f<512;f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);memset(g_ram+0xc780,0x5a,398);main_module_index=3;
    static const unsigned timers[]={0,1,0xbe,0xbf};hud_floor_changed_timer=timers[f%4];g_ram[0x4a1]=0x5a;
    dungeon_room_index=f&4?2:0x61;dungeon_room_index_prev=f&8?0x8000:0;
    dung_cur_floor=(f&8)?~((f>>4)%10):(f>>4)%10;g_ram[0xa5]=f&32?1:0;g_ram[0xf3c7]=f&64?2:0;sound_effect_ambient=9;
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp,raw;unsigned steps=run(sn,0xb728-d,&minsp);Hud_FloorIndicator();unsigned n=compare(sn,minsp,&raw);
    printf("%u,floor,%u,%u,%u,%u\n",week,f,steps,raw,n);fflush(stdout);if(n){fprintf(stderr,"fixture %u\n",f);return 1;}
  }
  snes_free(sn);return 0;
}
