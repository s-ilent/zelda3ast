#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/hud.h"
#include "src/misc.h"
#include "snes/tracing.h"
static unsigned run_routine(Snes *sn, unsigned entry, unsigned *minsp) {
  Cpu *c=sn->cpu; c->k=0x8a;c->pc=entry;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
  unsigned steps=0;*minsp=c->sp;
  while(!(c->sp==0x1ff && c->k==0x8a && snes_read(sn,0x8a0000|c->pc)==0x6b)) {
    if(getenv("AST67_TRACE")){char line[256];getProcessorStateCpu(sn,line);fprintf(stderr,"%s\n",line);}
    assert(++steps<10000);cpu_runOpcode(c);if(c->sp<*minsp)*minsp=c->sp;
  }
  assert(c->pc==entry+3);return steps;
}
static unsigned compare(Snes *sn,unsigned minsp,bool scratch,unsigned *raw) {
  unsigned out=0;*raw=0;
  for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=sn->ram[i]){++*raw;if(!(i>minsp&&i<=0x1ff)&&!(scratch&&i<=12)){if(out<25)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);out++;}}
  return out;
}
int main(int argc,char **argv){
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);unsigned delta=week>=3?2:0;
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,stage,item,fixture,steps,wram_raw,wram_outside_scratch");
  // Empty and single-owned item fixtures, every starting selection.
  for(unsigned owned=0;owned<=15;owned++)for(unsigned start=0;start<=15;start++) {
    snes_reset(sn,true);memset(g_ram,0x5a,0x20000);memset(g_ram+0xf340,0,20);if(owned)g_ram[0xf33f+owned]=1;hud_cur_item=start;
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp,raw;unsigned steps=run_routine(sn,0xcc78-delta,&minsp);Hud_SearchForEquippedItem();unsigned out=compare(sn,minsp,false,&raw);
    printf("%u,search,%u,%u,%u,%u,%u\n",week,owned,start,steps,raw,out);if(out)return 1;
    unsigned prior=minsp;steps=run_routine(sn,0xbc18-delta,&minsp);Hud_UpdateEquippedItem();out=compare(sn,prior<minsp?prior:minsp,false,&raw);
    printf("%u,equip,%u,%u,%u,%u,%u\n",week,owned,start,steps,raw,out);if(out)return 1;
  }
  for(unsigned item=0;item<=15;item++)for(unsigned f=0;f<16;f++){
    snes_reset(sn,true);memset(g_ram,0x5a,0x20000);memset(g_ram+0xf340,0,0x50);
    // Vary all HUD components without copying any output from the reference.
    hud_cur_item=item;g_ram[0x203]=0;g_ram[0x16]=f;g_ram[0xf340]=f%5;g_ram[0xf342]=f*3;g_ram[0xf379]=f*4;g_ram[0xf371]=f==15?255:f;
    if(item&&item!=1&&item!=3)g_ram[0xf33f+item]=1;
    if(item==15)g_ram[0xf35c]=f%10;
    unsigned score=f==15?999999:f*6173;g_ram[0xf363]=score;g_ram[0xf364]=score>>8;g_ram[0xf365]=score>>16;
    g_ram[0xf36e]=f==15?160:f*8;g_ram[0xf36f]=f==15?160:f*4;g_ram[0xf370]=f==15?128:f*8;g_ram[0xf37d]=f&1;g_ram[0x1e08]=f&2;g_ram[0x1e09]=(f&8)?1:0;g_ram[0x1e1e]=f&4;g_ram[0x1e1f]=(f&8)?1:0;
    for(unsigned j=0;j<4;j++){g_ram[0x4cb+j*2]=((f+j)%10)*2;g_ram[0x4cc+j*2]=0;}
    g_ram[0x19ec]=f&1;g_ram[0x19ed]=0;
    memcpy(ref_ram,g_ram,0x20000);unsigned minsp,raw;unsigned steps=run_routine(sn,0xe628-delta,&minsp);Hud_Rebuild();unsigned out=compare(sn,minsp,true,&raw);
    printf("%u,rebuild,%u,%u,%u,%u,%u\n",week,item,f,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  for(unsigned route=0;route<2;route++)for(unsigned f=0;f<32;f++) {
    snes_reset(sn,true); memset(g_ram,0x5a,0x20000);memset(g_ram+0xf340,0,0x50);
    main_module_index=1;hud_cur_item=f%16;g_ram[0x203]=0;g_ram[0xf340]=f%5;g_ram[0xf349]=1;g_ram[0xf3c8]=f&1;
    g_ram[0xf36e]=80;g_ram[0xf36f]=f;g_ram[0xf370]=f*4;g_ram[0xf379]=f;g_ram[0xf371]=f&1?255:f;
    for(unsigned j=0;j<4;j++){g_ram[0x4cb+j*2]=((f+j)%10)*2;g_ram[0x4cc+j*2]=0;}
    memcpy(ref_ram,g_ram,0x20000);Cpu *c=sn->cpu;c->k=0x82;c->pc=route?0x8240:0x81ec;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;while(c->k!=0x82||c->pc!=(route?0x8285:0x820c)){
      if(getenv("AST67_TRACE")){char line[256];getProcessorStateCpu(sn,line);fprintf(stderr,"%s\n",line);}
      assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    ZeldaAstWorldLoadHudAndRoute(route?kAstWorldLoad_Dungeon:kAstWorldLoad_Overworld);unsigned raw,out=compare(sn,minsp,true,&raw);
    printf("%u,route,%u,%u,%u,%u,%u\n",week,route,f,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
