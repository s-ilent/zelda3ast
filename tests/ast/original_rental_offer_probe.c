#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "src/ast_broadcast.h"
#include "src/messaging.h"
#include "snes/dma.h"
#include "snes/ppu.h"
static uint8 Counter(void *context) {(void)context;return 0xff;}

static int Test_prep(int argc, char **argv) {
  assert(argc == 4);
  size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(rs==0x100000 && week>=1 && week<=4 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  unsigned pc=0x9852+(unsigned[]){0,0x5ae,0xcf2,0x7a6}[week-1];
  const uint8 *p=rom+31*0x8000+pc-0x8000;
  assert(p[0]==0x8b && p[3]==0x20 && p[7]==0x6b);
  
  uint8 ref[0x20000]; Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,children=0,steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<240;f++) {
    memset(g_ram,0,sizeof ref);main_module_index=7;player_is_indoors=1;
    dungeon_room_index=dungeon_room_index2=(unsigned[]){0x64,0x74,0x7d,0x7f}[f%4];
    g_ram[0xf359]=(f/4)%5;g_ram[0xf349]=(f/20)%2;
    WORD(g_ram[0x1e74])=(unsigned[]){0,1,0x100}[f/40%3];
    for(unsigned j=0;j<16;j++)if(j>k || (f>=120 && j!=k))sprite_state[j]=9;
    sprite_type[k]=0xb5;sprite_state[k]=9;SpritePrep_LoadProperties(k);
    Sprite_SetX(k,0x1000+(f&15));Sprite_SetY(k,0x1200+(f&31));sprite_floor[k]=f&1;
    memset(g_ram,0x5a,16);g_ram[0xfb5]=0x77;
    memcpy(ref,g_ram,sizeof ref);Cpu *c=sn->cpu;c->k=c->db=0x9f;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fc;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
    ref[0x1fd]=0xff;ref[0x1fe]=0x7f;ref[0x1ff]=0x9f;
    unsigned n=0,low=c->sp;while(c->k!=0x9f||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<10000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    Sprite_AstPrepareRentalOffer(k);
    unsigned diff=0;for(unsigned a=0;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]) {if(diff++<20)fprintf(stderr,"%05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);}
    if(diff){fprintf(stderr,"week=%u slot=%u f=%u diff=%u\n",week,k,f,diff);return 1;}
    for(unsigned j=0;j<16;j++)if(j!=k && sprite_state[j] && sprite_type[j]==0xb5)children++;
    cases++;steps+=n;
  }
  printf("week=%u cases=%u child_offers=%u instructions=%u\n",week,cases,children,steps);snes_free(sn);return 0;
}

static int Test_init(int argc, char **argv) {
  assert(argc == 4);
  size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(rs==0x100000 && week>=1 && week<=4 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  unsigned pc=0x9852+(unsigned[]){0,0x5ae,0xcf2,0x7a6}[week-1];
  const uint8 *p=rom+31*0x8000+pc-0x8000;
  assert(p[0]==0x8b && p[3]==0x20 && p[7]==0x6b);
  
  uint8 ref[0x20000]; Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,children=0,steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<240;f++) {
    memset(g_ram,0,sizeof ref);main_module_index=7;player_is_indoors=1;
    dungeon_room_index=dungeon_room_index2=(unsigned[]){0x64,0x74,0x7d,0x7f}[f%4];
    g_ram[0xf359]=(f/4)%5;g_ram[0xf349]=(f/20)%2;
    WORD(g_ram[0x1e74])=(unsigned[]){0,1,0x100}[f/40%3];
    for(unsigned j=0;j<16;j++)if(j>k || (f>=120 && j!=k))sprite_state[j]=9;
    sprite_type[k]=0xb5;sprite_state[k]=8;
    Sprite_SetX(k,0x1000+(f&15));Sprite_SetY(k,0x1200+(f&31));sprite_floor[k]=f&1;
    memset(g_ram,0x5a,16);g_ram[0xfb5]=0x77;
    memcpy(ref,g_ram,sizeof ref);Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=0x8667;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->y=0;c->x=k;
    
    unsigned n=0,low=c->sp;while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x60)){assert(++n<10000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    assert(Sprite_TryInitializeAst(k));
    unsigned diff=0;for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]) {if(diff++<20)fprintf(stderr,"%05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);}
    if(diff){fprintf(stderr,"week=%u slot=%u f=%u diff=%u\n",week,k,f,diff);return 1;}
    for(unsigned j=0;j<16;j++)if(j!=k && sprite_state[j] && sprite_type[j]==0xb5)children++;
    cases++;steps+=n;
  }
  printf("week=%u init_cases=%u child_offers=%u instructions=%u\n",week,cases,children,steps);snes_free(sn);return 0;
}

static int Test_active(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,accepted=0,dialogues=0;unsigned long long instructions=0;
  unsigned pc=0x990b+(unsigned[]){0,0x5ae,0xcf2,0x7a6}[week-1];
  for(unsigned subtype=0;subtype<8;subtype++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<512;f++) {
    memset(g_ram,0,sizeof ref);
    sprite_type[k]=0xb5;sprite_state[k]=9;SpritePrep_LoadProperties(k);
    sprite_subtype2[k]=subtype; sprite_graphics[k]=f&1; sprite_ignore_projectile[k]=1;
    player_is_indoors=1; main_module_index=7; dungeon_room_index=dungeon_room_index2=(unsigned[]){0x64,0x74,0x7d,0x7f}[(f>>2)&3];
    WORD(g_ram[0x2b2])=(week-1)*2; cur_palace_index_x2=0;
    g_ram[0xf36e]=0x50;g_ram[0xf36f]=0x48;g_ram[0xf370]=64;
    g_ram[0xf359]=1+(f&1);g_ram[0xf349]=(f>>5)&1;g_ram[0xf2d5]=(f&0x100)?0xf0:0;
    WORD(g_ram[0xf360])=(f&0x20)?99:200; WORD(g_ram[0xf362])=(f&0x40)?1:0;
    WORD(g_ram[0x1e74])=(f&0x40)?100:0; WORD(g_ram[0x1e72])=(f&0x80)?200:0;
    hud_cur_item=0;link_item_bow=1;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200; BG2HOFS_copy=BG2VOFS_copy=0x1200;
    Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);
    link_x_coord=link_x_coord_prev=0x1280+(int[]){0,4,12,64}[(f>>2)&3];link_y_coord=link_y_coord_prev=0x1240+(int[]){0,-16,8,64}[(f>>4)&3];
    link_direction_facing=(f>>2)&6; sprite_floor[k]=(f>>6)&1;link_is_on_lower_level=0;
    sprite_ai_state[k]=subtype?((f>>7)&1):0;choice_in_multiselect_box=(f>>4)&1;
    filtered_joypad_L=(f&2)?0x80:0; frame_counter=f; sprite_obj_prio[k]=0x20;
    sprite_A[k]=(f>>8)&1;submodule_index=(f>>8)&1;
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();
    oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref,g_ram,sizeof ref);
    Cpu *c=sn->cpu;c->k=c->db=0x9f;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fc;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
    ref[0x1fd]=0xff;ref[0x1fe]=0x7f;ref[0x1ff]=0x9f;
    unsigned n=0,low=c->sp;
    while(c->k!=0x9f||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;while(sn->dma->dmaBusy)dma_doDma(sn->dma);}
    SpriteActive_Main(k);
    unsigned diff=0;bool receipt=!sprite_state[k];
    if (memcmp(g_ram+16,ref+16,(receipt?0xc8:low+1)-16) || (receipt && memcmp(g_ram+0xce,ref+0xce,low+1-0xce)) || memcmp(g_ram+0x200,ref+0x200,0x1fe00)) for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&!(receipt&&a>=0xc8&&a<=0xcd)&&g_ram[a]!=ref[a]) {if(diff++<20)fprintf(stderr,"%05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);}
    if(diff){fprintf(stderr,"week=%u subtype=%u slot=%u f=%u diff=%u\n",week,subtype,k,f,diff);return 1;}
    assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
    assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
    assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
    assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
    cases++;instructions+=n;accepted+=receipt;dialogues+=main_module_index==10;
  }
  printf("week=%u cases=%u accepted=%u dialogues=%u instructions=%llu\n",week,cases,accepted,dialogues,instructions);
  snes_free(sn);return 0;
}

static int Test_choice(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,changed=0,confirmed=0;unsigned long long instructions=0;
  for(unsigned choice=0;choice<3;choice++)for(unsigned wait=0;wait<4;wait++)for(unsigned h=0;h<256;h+=4)for(unsigned l=0;l<4;l++) {
    memset(g_ram,0,sizeof ref);ZeldaAstBuildMessagePointers();dialogue_message_index=0x30;ZeldaAstLoadDialogueBuffer();dialogue_msg_read_pos--;assert(g_ram[0x11200+dialogue_msg_read_pos]==0x68);
    dialogue_msg_src_offs=0x54;text_next_position=3;text_render_state=3;choice_in_multiselect_box=choice;text_wait_countdown2=wait;filtered_joypad_H=h;filtered_joypad_L=l*64;
    memcpy(ref,g_ram,sizeof ref);Cpu*c=sn->cpu;c->k=c->db=0x8e;c->pc=0x9c9b;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;ref[0x1fe]=0xff;ref[0x1ff]=0x7f;
    unsigned n=0,low=c->sp;while(c->k!=0x8e||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<100000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;while(sn->dma->dmaBusy)dma_doDma(sn->dma);}
    ZeldaAstDrawDialogueCharacter();
    unsigned diff=0;for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]) {if(diff++<20)fprintf(stderr,"%05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);}
    if(diff){fprintf(stderr,"week=%u choice=%u wait=%u h=%u l=%u diff=%u\n",week,choice,wait,h,l,diff);return 1;}
    assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
    assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
    assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
    assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
    cases++;changed+=choice_in_multiselect_box!=choice;confirmed+=text_render_state==4;instructions+=n;
  }
  printf("week=%u choice_cases=%u changed=%u confirmed=%u instructions=%llu\n",week,cases,changed,confirmed,instructions);snes_free(sn);return 0;
}

static unsigned Run(Snes *sn, unsigned pc, unsigned *low) {
  Cpu*c=sn->cpu;c->k=c->db=0x8e;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  sn->ram[0x1fe]=0xff;sn->ram[0x1ff]=0x7f;unsigned n=0;
  while(c->k!=0x8e||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<1000000);cpu_runOpcode(c);if(c->sp<*low)*low=c->sp;while(sn->dma->dmaBusy)dma_doDma(sn->dma);}return n;
}
static int Test_prompt(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,frames=0;unsigned long long instructions=0;
  for(unsigned msgidx=0;msgidx<4;msgidx++)for(unsigned choice=0;choice<2;choice++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref);
    ZeldaAstBuildMessagePointers();ZeldaAstBuildGlyphIndex();dialogue_message_index=(unsigned[]){0x2a,0x30,0xec,0xed}[msgidx];ZeldaAstLoadDialogueBuffer();dialogue_msg_read_pos=dialogue_msg_src_offs=0;text_next_position=0;text_render_state=3;dialogue_text_color=0x20;dialogue_scroll_speed=1;vwf_line_speed=vwf_line_speed_cur=1;
    memcpy(ref,g_ram,sizeof ref);unsigned low=0x1ff,inputs=0;
    for(unsigned f=0;text_render_state!=4;f++) {
      assert(f<2000);unsigned cmd=g_ram[0x11200+dialogue_msg_read_pos]&0x7f;unsigned rc=ref[0x11200+WORD(ref[0x1cd9])]&0x7f;assert(cmd==rc);
      uint8 h=0,l=0;
      if(cmd==0x7e && !text_wait_countdown2) l=0x80;
      if(cmd==0x68 && !text_wait_countdown2) {if(choice_in_multiselect_box!=choice)h=4;else l=0x80;inputs++;}
      filtered_joypad_H=ref[0xf4]=h;filtered_joypad_L=ref[0xf6]=l;
      instructions+=Run(sn,0x9c9b,&low);ZeldaAstDrawDialogueCharacter();
      unsigned diff=0;for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){if(diff++<20)fprintf(stderr,"%05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);}
      if(diff){fprintf(stderr,"week=%u message=%u choice=%u frame=%u cmd=%x diff=%u\n",week,msgidx,choice,f,cmd,diff);return 1;}assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
      assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
      assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
      assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
      frames++;
    }
    assert(choice_in_multiselect_box==choice && inputs==1+choice);cases++;
  }
  printf("week=%u prompts=%u frames=%u instructions=%llu\n",week,cases,frames,instructions);snes_free(sn);return 0;
}

int main(int argc, char **argv) {
  assert(argc == 5);
  if (!strcmp(argv[4], "prep")) return Test_prep(4,argv);
  if (!strcmp(argv[4], "init")) return Test_init(4,argv);
  if (!strcmp(argv[4], "active")) return Test_active(4,argv);
  if (!strcmp(argv[4], "choice")) return Test_choice(4,argv);
  if (!strcmp(argv[4], "prompt")) return Test_prompt(4,argv);
  return 2;
}
