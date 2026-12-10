#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/hud.h"
#include "src/nmi.h"

// Direct original long-call floor indicator and same-bank NMI upload routine.
static unsigned Run(Snes *sn, unsigned addr, bool long_call, unsigned *low) {
  Cpu *c = sn->cpu;
  c->k = addr >> 16; c->pc = addr; c->db = c->dp = 0; c->e = false;
  c->sp = long_call ? 0x1fc : 0x1fd; c->a = c->x = c->y = 0;
  cpu_setFlags(c, 0x30);
  sn->ram[c->sp+1] = 0xff; sn->ram[c->sp+2] = 0x7f;
  if (long_call) sn->ram[0x1ff] = c->k;
  unsigned steps = 0; if (c->sp < *low) *low = c->sp;
  while (c->pc != 0x8000 || c->sp != 0x1ff || c->k != addr >> 16) {
    assert(++steps < 100000); cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
    if (c->sp < *low) *low = c->sp;
  }
  return steps;
}
static bool Match(Snes *sn, unsigned low) {
  unsigned n = 0;
  for (unsigned i=16; i<0x20000; i++) {
    if (i > low && i < 0x200) continue;
    if (g_ram[i] != sn->ram[i]) { if (n++ < 12) fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]); }
  }
  unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
  unsigned c=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
  unsigned o=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  unsigned s=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0;
  if(n||v||c||o||s)fprintf(stderr,"DIFF wram=%u vram=%u cgram=%u oam=%u sram=%u\n",n,v,c,o,s);
  return !(n||v||c||o||s);
}
#define SET(v,value) do { (v)=(value);memcpy(ref_ram+((uint8*)&(v)-g_ram),&(v),sizeof(v)); } while(0)
int main(int argc,char **argv) {
  assert(argc==4);size_t rs,as;unsigned week=atoi(argv[3]);
  uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  memset(g_ram,0,sizeof ref_ram);memset(ref_ram,0,sizeof ref_ram);
  memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);ppu_reset(g_zenv.ppu);ppu_reset(sn->ppu);
  unsigned entry=0x8ab728-(week>=3?2:0),cases=0,uploads=0,chains=0;
  unsigned long long steps=0;
  for(int floor=-11;floor<=10;floor++)for(unsigned timer=0;timer<256;timer++)for(unsigned room=0;room<2;room++)for(unsigned prev=0;prev<2;prev++)for(unsigned progress=0;progress<2;progress++) {
    SET(dung_cur_floor,(uint8)floor);SET(dungeon_room_index,room?0x52:2);SET(dungeon_room_index_prev,prev?0x8044:0x44);
    SET(hud_floor_changed_timer,timer);g_ram[0x4a1]=ref_ram[0x4a1]=0x71;
    g_ram[0xa5]=ref_ram[0xa5]=0;g_ram[0xf3c7]=ref_ram[0xf3c7]=progress?2:1;
    SET(sound_effect_ambient,0x35);SET(flag_update_hud_in_nmi,0x19);
    for(unsigned k=0;k<4;k++){unsigned off=0xc872+2*(k%2)+64*(k/2);WORD(g_ram[off])=WORD(ref_ram[off])=0xabcd;}
    memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
    unsigned low=0x1ff;steps+=Run(sn,entry,true,&low);Hud_FloorIndicator();
    if(!Match(sn,low)){fprintf(stderr,"floor=%d timer=%u room=%u prev=%u progress=%u\n",floor,timer,room,prev,progress);return 1;}cases++;
  }
  // Two consecutive uploads, with each of the two original dungeon transfer
  // mechanisms independently selected, plus both and neither. The first HUD
  // DMA inherits OAM mode; the second inherits the actual final channel state.
  for(unsigned kind=0;kind<4;kind++)for(unsigned n=0;n<16;n++){
    memset(g_ram,0,sizeof ref_ram);memset(ref_ram,0,sizeof ref_ram);ppu_reset(g_zenv.ppu);ppu_reset(sn->ppu);
    dma_reset(sn->dma);dma_reset(g_zenv.dma);
    dma_write(sn->dma,0x4300,0);dma_write(sn->dma,0x4301,4);dma_write(g_zenv.dma,0x4300,0);dma_write(g_zenv.dma,0x4301,4);
    for(unsigned i=0;i<0x20000;i++)if((i>=0xc780&&i<0xc90e)||(i>=0x1000&&i<0x1800)||(i>=0x10000&&i<0x10200)||(i>=0x800&&i<0xa20))g_ram[i]=ref_ram[i]=(i*13+n*17)&255;
    SET(word_7E0219,0x6040+n);SET(dung_cur_floor,(uint8)(n%2?-1:1));SET(dungeon_room_index,0x52);SET(hud_floor_changed_timer,1);
    for(unsigned phase=0;phase<2;phase++){
      SET(nmi_disable_core_updates,1);
      SET(nmi_update_tilemap_dst,phase==0&&(kind&1)?0x20+n:0);SET(nmi_update_tilemap_src,0);
      SET(nmi_subroutine_index,phase==0&&(kind&2)?1:0);SET(nmi_load_target_addr,33+(n&1));
      memset(g_ram+0x100,0,0x100);memset(ref_ram+0x100,0,0x100);
    unsigned low=0x1ff;steps+=Run(sn,entry,true,&low);Hud_FloorIndicator();
      steps+=Run(sn,0x808ba1,false,&low);NMI_DoUpdates();
      if(!Match(sn,low) || sn->dma->channel[0].mode!=g_zenv.dma->channel[0].mode || sn->dma->channel[0].bAdr!=g_zenv.dma->channel[0].bAdr){fprintf(stderr,"DMA kind=%u n=%u phase=%u mode=%u/%u b=%02x/%02x\n",kind,n,phase,g_zenv.dma->channel[0].mode,sn->dma->channel[0].mode,g_zenv.dma->channel[0].bAdr,sn->dma->channel[0].bAdr);return 1;}uploads++;
    }chains++;
  }
  printf("week=%u cases=%u chains=%u uploads=%u instructions=%llu\n",week,cases,chains,uploads,steps);snes_free(sn);return 0;
}
