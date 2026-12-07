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
  static const unsigned states[]={12,13};
  puts("week,slot,state,fixture,steps,wram_raw,wram_non_scratch");
  for(unsigned k=0;k<16;k++) for(unsigned frame=0;frame<2;frame++) for(unsigned f=0;f<64;f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);
    sprite_state[k]=9;sprite_type[k]=0x16;player_is_indoors=1; main_module_index=3;
    sprite_graphics[k]=0; sprite_C[k]=0; sprite_subtype2[k]=states[frame]; frame_counter=32; submodule_index=(f&1)?15:0; player_sleep_in_bed_state=(f&2)?4:0; g_ram[0x1ffff]=(f&4)?6:0; flag_is_link_immobilized=(f&8)?1:0;
    sprite_flags2[k]=0x82;
    // Nested progression conditions, including complete inventory and alternate sword field.
    static const unsigned flags[]={0xf340,0xf341,0xf355,0xf356,0xf359,0xf35a,0xf35d,0xf346,0xf35b,0xf348,0xf347,0xf35e};
    for(unsigned q=0;q<sizeof(flags)/sizeof(flags[0]);q++)g_ram[flags[q]]=(f&4)?3:((f>>3)&1);
    g_ram[0xf347]=2;
    g_ram[0xf37c]=(f&4)?(f&32?0xff:0x1f):((f>>1)&3);g_ram[0xf36e]=(f&4)?0x80:0x20;
    g_ram[0xf422]=(f&8)?3:0;g_ram[0xf0b5]=(f&16)?8:0;sprite_flags3[k]=0x10;sprite_oam_flags[k]=5;sprite_obj_prio[k]=0x20;
    Sprite_SetX(k, 0x1280);Sprite_SetY(k, 0x1240); link_x_coord=(f&16)?0x1280:0x1210; link_y_coord=(f&16)?0x1250:0x1210; filtered_joypad_L=(f&8)?0x80:0; link_direction_facing=0;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200; cur_object_index=k; Sprite_Get16BitCoords(k);
    Oam_ResetRegionBases(); oam_cur_ptr=0x800; oam_ext_cur_ptr=0xa20; memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,0x20000);
    Cpu *c=sn->cpu;c->k=0x85;c->pc=0xe42d;c->db=c->k;c->dp=0;c->e=false;c->sp=0x1ff;
    cpu_setFlags(c,0x34);c->a=c->y=0;c->x=k;
    unsigned steps=0,minsp=c->sp;
    while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x6b)) {
      assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;
    }
    assert(ZeldaAstRunOpeningElder(k));
    unsigned raw=0,out=0;
    for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]){raw++;if(i>=16 && !(i>minsp && i<=0x1ff)){out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
    printf("%u,%u,%u,%u,%u,%u,%u\n",week,k,states[frame],f,steps,raw,out);fflush(stdout);if(out)return 1;
  }
  snes_free(sn);return 0;
}
