#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite.h"
#include "src/sprite_main.h"
// Original sprite initialization only, not active actor AI or drawing.
static uint8 counter(void *x) { (void)x; return 0xff; }
int main(int argc,char **argv) {
  assert(argc==4); size_t os,as;
  uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week>=1 && week<=4);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false)); assert(ZeldaConfigureAstCampaign(orig,os,week));
  Sprite_SetAstCounterSource(counter,NULL);
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,type,slot,selector,flag,fixture,steps,created,alive,wram_raw,wram_non_scratch,sram,vram,cgram,oam,spawn_scratch");
  for(unsigned k=0;k<16;k++) for(unsigned ep=0;ep<4;ep++) for(unsigned flag=0;flag<2;flag++) for(unsigned f=0;f<32;f++) {
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); memset(g_ram,0,0x20000);
    memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
    if(f&1)for(unsigned i=0;i<0x20000;i++)g_ram[i]=(uint8)(i*17+f*31);
    for(unsigned j=0;j<16;j++)sprite_state[j]=(j%3==0 && flag)?9:0;
    sprite_state[k]=8; sprite_type[k]=0xe9; player_is_indoors=1;
    dungeon_room_index=dungeon_room_index2=0x62;
    // Crossing both low-byte boundaries exercises the original 16-bit offsets.
    Sprite_SetX(k, (f&2 ? 0x12fd : 0x1202)+(f&4?0x100:0)); Sprite_SetY(k,f&2?0x13fd:0x1302);
    g_ram[0x2b2]=ep*2; g_ram[0x1e10]=f&8?1:0; g_ram[0xf2ef]=f&16?(0x80>>ep):0;
    g_ram[0x10]=f&4?0x0a:7; g_ram[0x4db]=f*7;
    unsigned occupied=0; for(unsigned j=0;j<16;j++) occupied+=sprite_state[j]!=0;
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
    unsigned now=0; for(unsigned j=0;j<16;j++) now+=sprite_state[j]!=0;
    unsigned created=now+!sprite_state[k]-occupied;
    unsigned sr=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0;
    unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
    unsigned cg=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
    unsigned oa=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    unsigned scratch=memcmp(g_ram,ref_ram,9)!=0;
    printf("%u,%02X,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,0xe9,k,ep,flag,f,steps,created,sprite_state[k]!=0,raw,out,sr,v,cg,oa,scratch);
    if(out||sr||v||cg||oa||scratch) return 1;
  }
  snes_free(sn);return 0;
}
