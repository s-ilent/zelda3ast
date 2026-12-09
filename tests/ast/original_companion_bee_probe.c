// Original companion-bee hook and active B2 handler, independent CPU/native.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "snes/dma.h"
static unsigned nr,rr,seed,steps;
static uint8 Sample(void *unused) { (void)unused; return seed+73*nr++; }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p,uint8_t a) {return a==0x3c?(uint8)(seed+73*rr++):__real_ppu_read(p,a);}
static unsigned Run(Snes *sn,unsigned bank,unsigned addr,unsigned x,bool rtl) {
 Cpu *c=sn->cpu;c->k=c->db=bank;c->pc=addr;c->dp=0;c->e=false;c->sp=rtl?0x1fc:0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=x;
 WORD(sn->ram[c->sp+1])=0x7fff;if(rtl)sn->ram[0x1ff]=bank;
 unsigned n=0,low=c->sp;
 while(c->k!=bank||c->pc!=0x8000||c->sp!=0x1ff){assert(++n<200000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<low)low=c->sp;}
 steps+=n;return low;
}
static void Check(Snes *sn,unsigned low,unsigned phase,unsigned f) {
 unsigned diff=0;
 for(unsigned i=16;i<0x20000;i++)if(!(i>low&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]){if(diff++<20)fprintf(stderr,"phase=%u fixture=%u WRAM %05x native=%02x ref=%02x\n",phase,f,i,g_ram[i],sn->ram[i]);}
 if(nr!=rr)fprintf(stderr,"RNG %u %u\n",nr,rr);
 assert(!diff&&nr==rr);
 assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
 assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
 assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
 assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
int main(int argc,char **argv) {
 assert(argc==4);unsigned week=atoi(argv[3]);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
 assert(rs==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,rs,week,false));assert(ZeldaConfigureAstCampaign(rom,rs,week));Sprite_SetAstCounterSource(Sample,NULL);
 uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);
 unsigned spawn=0,active=0,random=0;
 for(unsigned ep=0;ep<4;ep++)for(unsigned f=0;f<256;f++) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
  main_module_index=f&128?0x17:5;player_is_indoors=f&1;WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e0a]=f&2;
  g_ram[0xf359]=f&4;link_bottle_info[(f>>3)&3]=f&32?8:2;
  link_x_coord=0x12f8+(f&3);link_y_coord=0x34f0+(f&7);link_is_on_lower_level=f&3;frame_counter=f;
  hud_cur_item=f&1;g_ram[0xf33f+hud_cur_item]=1;byte_7E0FA1=f*3;
  for(unsigned i=0;i<(f&16?16:f&8?3:0);i++) {sprite_state[15-i]=9;sprite_type[15-i]=f&64?0xb2:0x79;sprite_head_dir[15-i]=f&64?1:0;}
  seed=f*11;nr=rr=0;memcpy(ref,g_ram,sizeof ref);unsigned low=Run(sn,0x89,0xa215,0xff,true);
  if(Sprite_AstNeedsInventoryBee())Sprite_AstSpawnInventoryBee();
  Check(sn,low,0,ep*256+f);spawn++;random+=nr;
 }
 printf("week=%u spawn=%u rng=%u\n",week,spawn,random);fflush(stdout);
 for(unsigned ep=0;ep<4;ep++)for(unsigned k=0;k<16;k++)for(unsigned f=0;f<256;f++) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
  main_module_index=5;WORD(g_ram[0x2b2])=ep*2;g_ram[0x1e0a]=f&2;g_ram[0xf359]=f&4?1:0;g_ram[0x1ffff]=f&8?20:15;
  sprite_type[k]=0xb2;SpritePrep_LoadProperties(k);sprite_state[k]=9;sprite_ai_state[k]=1;sprite_head_dir[k]=f&1;
  sprite_B[k]=(f&16)?20:0;sprite_delay_aux4[k]=f&32?40:0;submodule_index=f&64?1:0;
  BG2HOFS_copy2=BG2VOFS_copy2=0x1200;Sprite_SetX(k,0x1280);Sprite_SetY(k,0x1240);sprite_z[k]=16;sprite_x_vel[k]=3;sprite_y_vel[k]=-5; sprite_obj_prio[k]=0x20;
  link_x_coord=0x1298;link_y_coord=0x12b0;frame_counter=f;byte_7E0FA1=f*17;cur_object_index=k;Sprite_Get16BitCoords(k);
  if(f&128) {
    int j=(k+1)&15; sprite_type[j]=0x4f;sprite_state[j]=9;SpritePrep_LoadProperties(j);sprite_ignore_projectile[j]=0;
    sprite_flags2[j]&=0x7f;sprite_flags4[j]&=~0x40;sprite_flags[j]&=~2;sprite_floor[j]=sprite_floor[k];
    Sprite_SetX(j,(f&4)?0x127a:0x12b0);Sprite_SetY(j,(f&4)?0x1234:0x1280);
    Sprite_LoadAstDamageData();
  }
  oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;Oam_ResetRegionBases();seed=f*29;nr=rr=0;memcpy(ref,g_ram,sizeof ref);
  unsigned low=Run(sn,0x86,0x91b3,k,false);SpriteActive_Main(k);Check(sn,low,1,(ep*16+k)*256+f);active++;random+=nr;
 }
 unsigned capture=0,received=0;
 for(unsigned k=0;k<16;k++)for(unsigned f=0;f<64;f++) {
  snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
  main_module_index=5;WORD(g_ram[0x2b2])=(week-1)*2;g_ram[0x1e0a]=1;
  sprite_type[k]=0xb2;SpritePrep_LoadProperties(k);sprite_state[k]=9;sprite_ai_state[k]=2;sprite_head_dir[k]=f&1;
  submodule_index=f&2?2:0;dialogue_message_index=f&4?0x49:0x50;
  choice_in_multiselect_box=f&8?1:0;g_ram[0xf359]=1;link_bottle_info[0]=f&16?2:3;
  link_bottle_info[1]=link_bottle_info[2]=link_bottle_info[3]=3;g_ram[0xf36e]=24;g_ram[0xf36f]=24;
  oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;Oam_ResetRegionBases();seed=f*29;nr=rr=0;memcpy(ref,g_ram,sizeof ref);
  unsigned low=Run(sn,0x86,0x91b3,k,false);SpriteActive_Main(k);Check(sn,low,2,k*64+f);capture++;received+=!sprite_state[k];
 }
 printf("week=%u active=%u capture=%u received=%u rng=%u instructions=%u\n",week,active,capture,received,random,steps);snes_free(sn);free(rom);free(assets);return 0;
}
