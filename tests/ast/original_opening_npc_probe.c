#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
int main(int argc,char **argv) {
  assert(argc==4); size_t os,as;
  uint8 *orig=ReadWholeFile(argv[1],&os), *assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week>=1 && week<=4);
  assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(orig,os,week,false)); assert(ZeldaConfigureAstCampaign(orig,os,week));
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
  static const unsigned ce_entry[]={0x9fda55,0x9fe003,0x9fe747,0x9fe1fb};
  puts("week,type,slot,episode,fixture,steps,wram_raw,wram_non_scratch");
  for(unsigned typei=0;typei<2;typei++) for(unsigned k=0;k<16;k++) for(unsigned ep=0;ep<4;ep++) for(unsigned f=0;f<16;f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);
    sprite_state[k]=9;sprite_type[k]=typei?0x73:0xce;player_is_indoors=1; main_module_index=3;
    sprite_ai_state[k]=typei?9:0;sprite_D[k]=typei?8+ep:0; sprite_graphics[k]=1;
    frame_counter=(f&1)?16:0; submodule_index=(f&2)?15:0;g_ram[0x2b2]=ep*2;g_ram[0x1e06]=(f&4)!=0;g_ram[0xf0b5]=(f&4)?8:0;
    sprite_flags2[k]=2;sprite_flags3[k]=0x10;sprite_oam_flags[k]=5;sprite_obj_prio[k]=0x20; sprite_flags4[k]=10;
    Sprite_SetX(k, 0x1280);Sprite_SetY(k, 0x1240);link_x_coord=(f&8)?0x1280:0x1210;link_y_coord=(f&8)?0x1250:0x1210;
    link_player_handler_state=22; link_direction_facing=0;filtered_joypad_L=(f&1)?0x80:0;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;cur_object_index=k;Sprite_Get16BitCoords(k);
    Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,0x20000);
    unsigned entry=typei?0x85fca3:ce_entry[week-1];
    Cpu *c=sn->cpu;c->k=entry>>16;c->pc=entry;c->db=c->k;c->dp=0;c->e=false;c->sp=0x1ff;
    cpu_setFlags(c,0x34);c->a=c->y=0;c->x=k;
    unsigned steps=0,minsp=c->sp;
    while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x6b)) {
      assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    SpriteActive_Main(k);
    unsigned raw=0,out=0;
    for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]){raw++;if(i>=16 && !(i>minsp && i<=0x1ff)){out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
    printf("%u,%02x,%u,%u,%u,%u,%u,%u\n",week,sprite_type[k],k,ep,f,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
