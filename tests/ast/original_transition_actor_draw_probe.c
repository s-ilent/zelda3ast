#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
void SpriteActive_Main(int k);
// Compare the actual inactive/drawing paths of the original sprite dispatcher.
// Active interactions and projectile variants remain separate mechanics.
int main(int argc,char **argv) {
  assert(argc==4);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);
  unsigned cases=0;
  const uint8 types[]={0xa7,0x1e},subs[]={1,2,5,15};
  for(unsigned t=0;t<2;t++)for(unsigned k=0;k<16;k++)for(unsigned d=0;d<4;d++)for(unsigned f=0;f<16;f++) {
    snes_reset(sn,true);memset(g_ram,0,0x20000);
    sprite_type[k]=types[t];sprite_state[k]=9;player_is_indoors=1;main_module_index=3;
    submodule_index=subs[f&3];sprite_D[k]=d;sprite_head_dir[k]=d;
    sprite_subtype2[k]=(f>>2)&1;sprite_pause[k]=(f>>3)&1;
    sprite_z[k]=t?0:(f&4?16:0);sprite_delay_aux2[k]=!t&&f&8?3:0;
    orange_blue_barrier_state=(f>>2)&1;
    frame_counter=f*11; sprite_flags2[k]=3;sprite_flags3[k]=0x10;sprite_oam_flags[k]=5;sprite_obj_prio[k]=0x20;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
    Sprite_SetX(k,0x1280+(f&3)*16);Sprite_SetY(k,0x1240+(f&3)*16);
    link_x_coord=0x1200;link_y_coord=0x1200;link_direction_facing=d*2;
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref_ram,g_ram,sizeof(ref_ram));
    Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x91b3;c->dp=0;c->e=false;c->sp=0x1fd;
    cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;ref_ram[0x1fe]=0xff;ref_ram[0x1ff]=0x7f;
    unsigned steps=0,minsp=c->sp;
    while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff) {assert(++steps<10000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    SpriteActive_Main(k);
    unsigned out=0;
    for(unsigned i=16;i<sizeof(ref_ram);i++)if(!(i>minsp&&i<=0x1ff)&&g_ram[i]!=ref_ram[i]) {
      if(out++<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);
    }
    if(out){fprintf(stderr,"week=%u type=%02x slot=%u dir=%u fixture=%u diffs=%u\n",week,types[t],k,d,f,out);return 1;}
    cases++;
  }
  printf("week=%u drawing=%u\n",week,cases);snes_free(sn);return 0;
}
