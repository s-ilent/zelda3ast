#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/sprite_main.h"
#include "snes/dma.h"
#include "src/nmi.h"
static unsigned RunReturn(Snes *sn,unsigned entry,unsigned k,unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=c->db=0x86;c->pc=entry;c->dp=0;c->e=false;
  c->sp=0x1fd;cpu_setFlags(c,0x30);c->a=c->y=0;c->x=k;
  WORD(sn->ram[0x1fe])=0x7fff;if(c->sp<*minsp)*minsp=c->sp;
  unsigned steps=0;
  while(c->k!=0x86||c->pc!=0x8000||c->sp!=0x1ff) {
    assert(++steps<10000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  assert(c->db==0x86 && (cpu_getFlags(c)&0x30)==0x30);return steps;
}
// Existing original NMI stripe consumer, stopping before the next task.
static unsigned Upload(Snes *sn,unsigned *minsp) {
  Cpu *c=sn->cpu;c->k=c->db=0x80;c->pc=0x8d91;c->dp=0;c->e=false;c->sp=0x1ff;
  cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
  unsigned steps=0;
  while(c->k!=0x80||c->pc!=0x8db5||c->sp!=0x1ff) {
    assert(++steps<100000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  HandleStripes14(g_ram+0x1002);vram_upload_offset=0;nmi_load_bg_from_vram=0;
  return steps;
}
static unsigned Offset(unsigned a) {return ((a>>16)&127)*32768+(a&32767);}
static unsigned Read16(const uint8 *p) {return p[0]|p[1]<<8;}
static void Check(Snes *sn,unsigned sp,unsigned side,unsigned k,unsigned leg,unsigned frame,bool upload) {
  if(memcmp(sn->ram+16,g_ram+16,sp-15)||memcmp(sn->ram+0x200,g_ram+0x200,0x1fe00))
    for(unsigned i=16;i<0x20000;i++) {
      if(i>sp&&i<=0x1ff)continue;
      if(sn->ram[i]!=g_ram[i]) {fprintf(stderr,"chain side=%u slot=%u leg=%u frame=%u upload=%u ai=%u A=%u B=%u WRAM %05x native=%02x ref=%02x\n",side,k,leg,frame,upload,sprite_ai_state[k],sprite_A[k],sprite_B[k],i,g_ram[i],sn->ram[i]);abort();}
    }
  if(!upload && WORD(g_ram[4])!=WORD(sn->ram[4])) {fprintf(stderr,"DP4 side=%u slot=%u leg=%u frame=%u native=%04x ref=%04x\n",side,k,leg,frame,WORD(g_ram[4]),WORD(sn->ram[4]));abort();}
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
}
int main(int argc,char **argv) {
  assert(argc==4);unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));ZeldaInitializeAst();ZeldaSetLanguage(NULL);
  assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  // Derive fixture coordinates and matching terrain from original operands.
  const uint8 *w=rom+Offset(0x86b576);unsigned npc=w[1]|w[2]<<8|w[3]<<16;
  const uint8 *p=rom+Offset(npc),*door=p+(0xa3b0-0x9c10);
  unsigned pos=Read16(door+10),mask=Read16(door+26),match=Read16(door+29),tile=0;
  const uint8 *map=rom+Offset(0x8f8000);
  while(tile<4096 && (Read16(map+tile*8+2)&mask)!=match)tile++;
  assert(tile<4096 && !(pos&1) && pos<0x1ffe);
  unsigned long long steps=0,uploads=0,upload_steps=0,calls=0,legs=0;
  for(unsigned side=0;side<2;side++)for(unsigned k=0;k<16;k++)for(unsigned terrain=0;terrain<2;terrain++) {
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    sprite_type[k]=0x36;cur_object_index=k;SpritePrep_LoadProperties(k);sprite_state[k]=9;
    player_is_indoors=side;main_module_index=side?3:5;sprite_ai_state[k]=side?0:4;
    g_ram[0x4db]=side?1:2;sprite_D[k]=side?3:1;sprite_defl_bits[k]|=0x80;
    const uint8 *h=p+(side?0x946:0x87);
    uint16 x=h[11]|h[16]<<8,y=h[1]|h[6]<<8;
    BG2HOFS_copy2=x&0xff00;BG2VOFS_copy2=y&0xff00;
    link_x_coord=x-64;link_y_coord=y-64;sort_sprites_setting=side;
    unsigned initial=tile;
    if(!terrain) {initial=0;while(initial<4096 && (Read16(map+initial*8+2)&mask)==match)initial++;assert(initial<4096);}
    dung_bg2[pos/2]=initial;dung_bg2[pos/2+1]=initial;vram_upload_data[0]=0xffff;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned sp=0x1ff;
    unsigned long long before_uploads=uploads;
    for(unsigned leg=0;leg<4;leg++) {
      unsigned goal=leg==0?(side?0:4):leg==1?(side?4:0):(side?0:4);
      if(leg==1||leg==2) {g_ram[0x4db]=side?(leg==1?2:1):(leg==1?1:2);ref_ram[0x4db]=side?(leg==1?2:1):(leg==1?1:2);}
      unsigned frame=0;
      do {
        assert(++frame<4096);
        frame_counter++;ref_ram[0x1a]++;
        steps+=RunReturn(sn,0x83ed,k,&sp);Oam_ResetRegionBases();
        steps+=RunReturn(sn,0x84fc,k,&sp);Sprite_ExecuteSingle(k);calls++;
        Check(sn,sp,side,k,leg,frame,false);
        if(nmi_load_bg_from_vram) {upload_steps+=Upload(sn,&sp);uploads++;Check(sn,sp,side,k,leg,frame,true);}
      }while(sprite_ai_state[k]!=goal);
      if(leg==1||leg==2) {assert(!flag_is_link_immobilized);legs++;}
      if(leg==0||leg==3)assert(Sprite_GetX(k)==x && Sprite_GetY(k)==y);
      if(k==0 && terrain)fprintf(stderr,"side=%u leg=%u frames=%u final=%04x,%04x ai=%u\n",side,leg,frame,Sprite_GetX(k),Sprite_GetY(k),sprite_ai_state[k]);
    }
    assert(uploads-before_uploads==(!side && terrain));
  }
  printf("%u,route_chain36,%llu,%llu,%llu,%llu,%llu\n",week,legs,calls,steps,uploads,upload_steps);snes_free(sn);return 0;
}
