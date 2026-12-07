#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
int main(int argc,char **argv) {
  assert(argc==4); size_t os,as;
  uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week>=1 && week<=4);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false)); assert(ZeldaConfigureAstCampaign(orig,os,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,type,slot,episode,flag,fixture,steps,wram_raw,wram_non_scratch");
  for(unsigned k=0;k<16;k++) for(unsigned ep=0;ep<4;ep++) for(unsigned flag=0;flag<2;flag++) for(unsigned f=0;f<4;f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);
    if(f&1)for(unsigned i=0;i<0x20000;i++)g_ram[i]=(uint8)(i*17+f*31);
    sprite_state[k]=8;sprite_type[k]=0x73;player_is_indoors=(f&2)!=0;g_ram[0xf2ee]=(f&1)?0x80:0;g_ram[0xf3ce]=flag?9:0;g_ram[0x1ffff]=f&1?0x20:0x10;
    static const uint8 rooms[]={0x61,0x4e,0x60,0x0e};
    dungeon_room_index=dungeon_room_index2=rooms[ep];
    Sprite_SetX(k, f&2 ? 0x12fd : 0x1202);g_ram[0x2b2]=ep*2;g_ram[0x1e06]=flag;g_ram[0xf3c8]=flag;
    memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=0x86;c->pc=0x8667;c->db=0x86;c->dp=0;c->e=false;c->sp=0x1ff;
    cpu_setFlags(c,0x34);c->a=c->y=0;c->x=k;
    unsigned steps=0,minsp=c->sp;
    while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x60)) {
      assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    assert(Sprite_TryInitializeAst(k));
    unsigned raw=0,out=0;
    for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]){raw++;if(i>=16 && !(i>minsp && i<=0x1ff)){out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
    printf("%u,%02X,%u,%u,%u,%u,%u,%u,%u\n",week,sprite_type[k],k,ep,flag,f,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
