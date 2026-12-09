#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/dungeon.h"

int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  const uint8 *op=rom+0x6165;
  const uint8 *limit=rom+(op[1]|op[2]<<8)-0x8000;
  const uint8 *from=rom+(op[9]|op[10]<<8)-0x8000;
  const uint8 *to=rom+(op[15]|op[16]<<8)-0x8000;
  unsigned cases=0,special=0,instructions=0,rooms=0,guards=0;
  for(unsigned room=0;room<144;room++) {
    int match=limit[week-1];while(match&&from[match-1]!=room)--match;
    if(!match)continue;
    rooms++;
    for(unsigned p=0;p<15;p++)for(unsigned q=0;q<16;q++)for(unsigned f=0;f<8;f++) {
      for(unsigned a=0;a<sizeof ref;a++)g_ram[a]=a*17+(a>>8)*29+f*13;
      dungeon_room_index=room;BYTE(cur_palace_index_x2)=p==14?0xff:p*2;
      WORD(g_ram[0x2b2])=(week-1)*2;
      quadrant_fullsize_y=(q&8)?2:0;quadrant_fullsize_x=(q&4)?2:0;
      link_quadrant_y=q&2;link_quadrant_x=q&1;
      main_module_index=3;player_is_indoors=1;
      vram_upload_offset=(f&1)?48:0;
      g_ram[0xf36e]=0x98;g_ram[0xf36f]=(f&2)?0x99:0x90;
      g_ram[0xf370]=(f&4)?0x80:0x7f;is_doing_heart_animation=f&1;
      g_ram[0xf371]=f*17;g_ram[0x1fd]=0xff;g_ram[0x1fe]=0x7f;g_ram[0x1ff]=0x80;
      memcpy(ref,g_ram,sizeof ref);
      Cpu *c=sn->cpu;c->k=c->db=0x80;c->pc=0xe150;c->dp=0;c->e=false;c->sp=0x1fc;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
      unsigned n=0,low=c->sp;
      while(c->k!=0x80||c->pc!=0x8000){assert(++n<20000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
      assert(c->sp==0x1ff);assert(ZeldaAstPrepareBossExit());
      assert(BYTE(dungeon_room_index)==to[match-1]);
      unsigned diffs=0;
      for(unsigned a=0;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){
        if(diffs++<20)fprintf(stderr,"WRAM %05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);
      }
      if(diffs){fprintf(stderr,"week=%u room=%02x palace=%02x q=%u f=%u diffs=%u\n",week,room,p,q,f,diffs);return 1;}
      cases++;special+=p==4;instructions+=n;
    }
  }
  // Unsupported original contexts must fail before changing any state.
  for(unsigned f=0;f<4;f++) {
    memset(g_ram,0,sizeof ref);dungeon_room_index=from[0];cur_palace_index_x2=2;
    WORD(g_ram[0x2b2])=(week-1)*2;
    if(f==0)dungeon_room_index=0x8f;
    if(f==1)WORD(g_ram[0x2b2])=8;
    if(f==2)cur_palace_index_x2=3;
    if(f==3)quadrant_fullsize_y=4;
    memcpy(ref,g_ram,sizeof ref);assert(!ZeldaAstPrepareBossExit()&&!memcmp(ref,g_ram,sizeof ref));guards++;
  }
  printf("week=%u rooms=%u cases=%u special=%u guards=%u instructions=%u\n",week,rooms,cases,special,guards,instructions);
  snes_free(sn);return 0;
}
