#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
static uint8 Counter(void *ctx) { (void)ctx; return 0xff; }
int main(int argc,char **argv) {
  assert(argc==4);size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(os==0x100000 && week>=1 && week<=4 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  unsigned calls=0,steps_total=0,changed=0;
  puts("week,slot,type,world,calls,steps,rng_changes");
  for(unsigned k=0;k<16;k++)for(unsigned type=8;type<=10;type+=2)for(unsigned world=0;world<2;world++) {
    unsigned group_steps=0, group_changed=0;
    for(unsigned f=0;f<256;f++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    sprite_type[k]=type;sprite_state[k]=8;is_in_dark_world=world;frame_counter=f;byte_7E0FA1=f*29+k*17;
    player_is_indoors=(f>>7)&1;Sprite_SetX(k,0x400+f);Sprite_SetY(k,0x600+f);overworld_area_index=f&63;dungeon_room_index2=f&127;
    uint8 seed=byte_7E0FA1;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x8667;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->y=0;c->x=k;
    unsigned steps=0,minsp=c->sp;
    while(!(c->sp==0x1ff&&snes_read(sn,(c->k<<16)|c->pc)==0x60)){assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    assert(Sprite_TryInitializeAst(k));
    unsigned diff=0;for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]){if(diff++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}
    if(diff||memcmp(g_zenv.sram,sn->cart->ram,0x4000)||memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))||memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))||memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))) {fprintf(stderr,"slot=%u type=%u world=%u fixture=%u\n",k,type,world,f);return 1;}
    calls++;steps_total+=steps;changed+=seed!=byte_7E0FA1;
    group_steps+=steps;group_changed+=seed!=byte_7E0FA1;
    }
    printf("%u,%u,%u,%u,256,%u,%u\n",week,k,type,world,group_steps,group_changed);
  }
  assert(calls==16384 && steps_total && changed);snes_free(sn);return 0;
}
