// Original AST attendant prep and ordinary active states.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "snes/dma.h"
#include "src/sprite_main.h"
#include "src/messaging.h"
static int Prep(int argc,char **argv, bool init) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;uint8*rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  const uint8 *p=rom+6*0x8000+0xf8b;assert(p[5]==0x22 && p[8]==0x9f);unsigned pc=p[6]|p[7]<<8;unsigned cases=0,steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
    memset(g_ram,0,sizeof ref);sprite_type[k]=0xa1;sprite_state[k]=init?8:9;if(!init)SpritePrep_LoadProperties(k);player_is_indoors=f&1;g_ram[0x4db]=(f>>1)&7;sprite_ignore_projectile[k]=f;sprite_graphics[k]=f;sprite_ai_state[k]=f;sprite_subtype2[k]=f;sprite_D[k]=f;
    Sprite_SetX(k,(f<<8)|((f&1)?0xfc:0x01));Sprite_SetY(k,(f<<8)|((f&2)?0xfc:0x01));
    memcpy(ref,g_ram,sizeof ref);Cpu *c=sn->cpu;c->k=c->db=init?0x86:0x9f;c->pc=init?0x8667:pc;c->dp=0;c->e=false;c->sp=init?0x1ff:0x1fc;cpu_setFlags(c,init?0x34:0x30);c->a=c->y=0;c->x=k;
    if(!init){ref[0x1fd]=0xff;ref[0x1fe]=0x7f;ref[0x1ff]=0x9f;}
    unsigned n=0,low=c->sp;while(init?!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x60):(c->k!=0x9f||c->pc!=0x8000||c->sp!=0x1ff)){assert(++n<10000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;}
    if(init)assert(Sprite_TryInitializeAst(k));else Sprite_AstPrepareAttendant(k);for(unsigned a=init?16:0;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){fprintf(stderr,"%u,%u,%u,%05x,%02x,%02x\n",week,k,f,a,g_ram[a],ref[a]);return 1;}cases++;steps+=n;
  }
  printf("week=%u %s_pc=%04x cases=%u instructions=%u\n",week,init?"init":"prep",init?0x8667:pc,cases,steps);return 0;
}

static int Active(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;uint8*rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  const uint8 *p=rom+6*0x8000+0xf8b;unsigned pc=(p[6]|p[7]<<8)+0x6a;unsigned cases=0,hidden=0,messages=0,solicited=0;unsigned long long steps=0;
  for(unsigned side=0;side<2;side++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<1024;f++) {
    memset(g_ram,0,sizeof ref);sprite_type[k]=0xa1;sprite_state[k]=9;SpritePrep_LoadProperties(k);
    player_is_indoors=side;ZeldaSetMainModule(side?7:9);sprite_subtype2[k]=side;sprite_ai_state[k]=(f&1)?4:0;g_ram[0x4db]=sprite_ai_state[k]==4?2:1;
    sprite_graphics[k]=8+(f>>1&1)*3;sprite_D[k]=side?3:2;sprite_C[k]=(f>>2)&1;g_ram[0x1ce8]=(f>>3)&1;
    sprite_floor[k]=(f>>4)&1;link_is_on_lower_level=0; sprite_delay_aux4[k]=(f>>5)&1;
    sprite_pause[k]=(f>>6)&1; submodule_index=(f>>7)&1; filtered_joypad_L=(f&0x100)?0x80:0;
    frame_counter=(f>>2)&0x3f; link_direction_facing=(f>>2)&6;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200;BG2HOFS_copy=BG2VOFS_copy=0x1200;
    Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);link_x_coord=link_x_coord_prev=0x1280+(int[]){-16,0,8,64}[(f>>8)&3];link_y_coord=link_y_coord_prev=0x1240+(int[]){-16,0,8,64}[(f>>2)&3];
    cur_object_index=k;Sprite_Get16BitCoords(k);Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;memset(g_ram+0x800,0xf0,0x200);
    memcpy(ref,g_ram,sizeof ref);Cpu *c=sn->cpu;c->k=c->db=0x9f;c->pc=pc;c->dp=0;c->e=false;c->sp=0x1fc;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;ref[0x1fd]=0xff;ref[0x1fe]=0x7f;ref[0x1ff]=0x9f;
    unsigned n=0,low=c->sp;while(c->k!=0x9f||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<500000);cpu_runOpcode(c);if(c->sp<low)low=c->sp;while(sn->dma->dmaBusy)dma_doDma(sn->dma);}
    SpriteActive_Main(k);unsigned diff=0;
    if(memcmp(g_ram+16,ref+16,low+1-16)||memcmp(g_ram+0x200,ref+0x200,0x1fe00))for(unsigned a=16;a<sizeof ref;a++)if(!(a>low&&a<=0x1ff)&&g_ram[a]!=ref[a]){if(diff++<20)fprintf(stderr,"%05x native=%02x ref=%02x\n",a,g_ram[a],ref[a]);}
    if(diff){fprintf(stderr,"week=%u side=%u k=%u f=%u diff=%u\n",week,side,k,f,diff);return 1;}
    assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
    cases++;steps+=n;hidden+=Sprite_GetX(k)!=0x1280;messages+=main_module_index==0x0a;solicited+=main_module_index==0x0a && (side || !((f>>2)&1));
  }
  printf("week=%u active=%u hidden=%u messages=%u solicited=%u instructions=%llu\n",week,cases,hidden,messages,solicited,steps);return 0;
}
int main(int argc,char **argv) {assert(argc==5);if(!strcmp(argv[4],"prep"))return Prep(4,argv,false);if(!strcmp(argv[4],"init"))return Prep(4,argv,true);assert(!strcmp(argv[4],"active"));return Active(4,argv);}
