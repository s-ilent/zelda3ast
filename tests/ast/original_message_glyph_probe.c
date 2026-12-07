#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/messaging.h"
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t bank,uint16_t addr) {
 if(bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) return c->ram[(bank-0x10)*0x1000+addr-0x5000];
 return __real_cart_read(c,bank,addr);
}
static unsigned run_to_rts(Snes *sn, unsigned addr, unsigned *minsp, bool longret) {
 Cpu *c=sn->cpu;c->k=addr>>16;c->pc=addr;c->db=c->k;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
 unsigned steps=0;*minsp=c->sp;
 while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==(longret?0x6b:0x60))) {
  assert(++steps<1000000);cpu_runOpcode(c);if(c->sp<*minsp)*minsp=c->sp;
 }
 return steps;
}
int main(int argc,char **argv) {
 assert(argc==4);size_t os,as;uint8 *orig=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);unsigned week=atoi(argv[3]);
 assert(ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(orig,os,week,false));assert(ZeldaConfigureAstCampaign(orig,os,week));
 uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,orig,os,0x4000);
 snes_reset(sn,true);memset(g_ram,0,0x20000);unsigned minsp;unsigned steps=run_to_rts(sn,0x9cc097,&minsp,true);
 ZeldaAstBuildMessagePointers();assert(!memcmp(g_ram+0x171c0,ref_ram+0x171c0,732));fprintf(stderr,"DIRECTORY_PASS %u %u\n",week,steps);
 puts("week,message,fixture,steps,raw,non_scratch,output_bytes,source_bytes");
 for(unsigned m=0;m<512;m++)for(unsigned f=0;f<8;f++) {
  memset(g_ram,0,0x20000);memset(g_ram+0x10000,0x53+f,0x780);memset(g_zenv.sram,0,0x4000);
  ZeldaAstBuildGlyphIndex();ZeldaAstBuildMessagePointers();main_module_index=10;submodule_index=2;
  messaging_module=1;text_render_state=3;text_msgbox_topleft=(f&1)?0x6125:0x6244;
  for(unsigned j=0;j<120;j++)WORD(g_ram[0x1300+2*j])=0x3980+j;
  // Two independent glyph locations and all pixel shifts. Speed 2 prevents
  // the original recursive path from consuming a second glyph in one call.
  dialogue_msg_src_offs=(f&1)?40:0;text_next_position=f;vwf_line_speed=2;vwf_line_speed_cur=1;dialogue_text_color=0x39;
  WORD(g_ram[0x11200])=swap16(m);WORD(g_ram[0x11202])=0xff00;
  memcpy(ref_ram,g_ram,0x20000);memcpy(sn->cart->ram,g_zenv.sram,0x4000);
  steps=run_to_rts(sn,0x8e9c9b,&minsp,false);
  ZeldaAstDrawDialogueCharacter();unsigned raw=0,out=0;
  for(unsigned i=0;i<0x20000;i++)if(g_ram[i]!=ref_ram[i]){raw++;if(i>=16 && !(i>=0xbd && i<=0xcd) && !(i>minsp && i<=0x1ff)){out++;if(out<20)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}
  printf("%u,%u,%u,%u,%u,%u,%u,%u\n",week,m,f,steps,raw,out,dialogue_msg_read_pos,dialogue_msg_src_offs);fflush(stdout);if(out)return 1;
 }
 snes_free(sn);return 0;
}
