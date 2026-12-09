#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"
#include "src/ancilla.h"

// Test-only original cartridge save window, as in the existing receipt probe.
uint8_t __real_cart_read(Cart *,uint8_t,uint16_t);
void __real_cart_write(Cart *,uint8_t,uint16_t,uint8_t);
uint8_t __wrap_cart_read(Cart *c,uint8_t bank,uint16_t addr) {
  if (bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) return c->ram[(bank-0x10)*0x1000+addr-0x5000];
  return __real_cart_read(c,bank,addr);
}
void __wrap_cart_write(Cart *c,uint8_t bank,uint16_t addr,uint8_t v) {
  if (bank>=0x10 && bank<=0x12 && addr>=0x5000 && addr<0x6000) {c->ram[(bank-0x10)*0x1000+addr-0x5000]=v;return;}
  __real_cart_write(c,bank,addr,v);
}

static bool Compare(Snes *sn, const uint8 *ref_ram, unsigned minsp,
                    unsigned week, unsigned slot, unsigned f,
                    const char *stage, unsigned steps, bool receipt) {
  unsigned diff = 0;
  // The existing receipt-caller exclusion for ROM decompressor pointer
  // scratch $C8-$CD applies only to successful item receipt frames.
  if (memcmp(g_ram+16,ref_ram+16,minsp-15) || memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    if (i < 16 || (i > minsp && i <= 0x1ff) || (receipt && i >= 0xc8 && i <= 0xcd)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, slot, stage, f, steps, diff, sr, v, cg, oa);
  if(diff || sr || v || cg || oa) fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

static unsigned RunReturn(Snes *sn, unsigned bank, unsigned entry, bool long_return,
                          unsigned flags, unsigned x, unsigned y, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=c->db=bank; c->pc=entry; c->dp=0; c->e=false;
  c->sp=long_return?0x1fc:0x1fd; cpu_setFlags(c,flags);
  c->a=0; c->x=x; c->y=y;
  WORD(sn->ram[c->sp+1])=0x7fff;
  if(long_return) sn->ram[0x1ff]=bank;
  *minsp=c->sp;
  unsigned steps=0;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++steps<200000); cpu_runOpcode(c);
    while(sn->dma->dmaBusy) dma_doDma(sn->dma);
    if(c->sp<*minsp)*minsp=c->sp;
  }
  return steps;
}
static void Clear(Snes *sn) {
  snes_reset(sn,true); ppu_reset(g_zenv.ppu);
  memset(g_ram,0,0x20000);
  memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
  ZeldaSetMainModule(9);
}
// Current headless PPU reads $213C as $FF. Independently supply the same
// counter sample to the native RNG; this does not claim raster timing parity.
static uint8 Counter(void *unused) { (void)unused; return 0xff; }

int main(int argc,char **argv) {
 assert(argc==4);unsigned week=atoi(argv[3]); size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
 assert(ZeldaInstallAssetPack(assets,as)); ZeldaInitializeAst(); ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));Sprite_SetAstCounterSource(Counter,NULL);
 uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);sn->astReference=true;
 puts("week,slot,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
 unsigned cases=0,dialogues=0,rewards=0,repeated=0;unsigned long long steps=0;
 for(int k=0;k<16;k++)for(unsigned state=0;state<3;state++)for(unsigned f=0;f<256;f++) {
  Clear(sn);player_is_indoors=1;ZeldaSetMainModule(7);sprite_type[k]=0xbb;SpritePrep_LoadProperties(k);sprite_state[k]=9; sprite_subtype2[k]=2;sprite_ai_state[k]=state;
  dungeon_room_index=(f&1)?0x78:0x68;dung_savegame_state_bits=(f&2?0x2000:0)|(f&4?0x4000:0);
  BG2HOFS_copy2=0x400+(f&8?0x100:0);BG2VOFS_copy2=0x600;Sprite_SetX(k,BG2HOFS_copy2+0x80);Sprite_SetY(k,0x670);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
  link_x_coord=Sprite_GetX(k)+(f&16?32:0);link_y_coord=Sprite_GetY(k)+16;link_x_coord_prev=link_x_coord;link_y_coord_prev=link_y_coord;
  link_direction_facing=f&32?2:0;filtered_joypad_L=f&64?0:0x80;sprite_delay_aux4[k]=f&128?1:0;
  oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;cur_object_index=k;
  memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
  unsigned n=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&minsp);
  SpriteActive_Main(k);
  if(!Compare(sn,ref_ram,minsp,week,k,state*256+f,"gift",n,state==1 && sprite_ai_state[k]==2))return 1;
  cases++;steps+=n;
  if(!state && sprite_ai_state[k]==1)dialogues++;
  if(state==1 && sprite_ai_state[k]==2) {
    assert(dialogue_message_index==0x80 && link_receiveitem_index==0x46);
    unsigned receipts=0;for(unsigned j=0;j<5;j++) if(ancilla_type[j]==0x22){assert(ancilla_aux_timer[j]==1);receipts++;}
    assert(receipts==1);
    rewards++;
  }
  if(state==1 && !sprite_ai_state[k])repeated++;
 }
 // Compose solicitation -> reward -> credit -> repeat denial. These are
 // consecutive actual actor/receipt calls, with a modeled external message
 // dismissal between them, not a full-frame/controller route. Use the four
 // real gift rooms from the original prep directory, plus both X pages.
 unsigned sequences=0;unsigned long long sequence_steps=0;
 for(unsigned k=0;k<16;k++)for(unsigned room_index=0;room_index<4;room_index++)for(unsigned page=0;page<2;page++) {
   Clear(sn);ZeldaSetMainModule(7);player_is_indoors=1;
   dungeon_room_index=(unsigned[]){0x65,0x68,0x78,0x79}[room_index];
   sprite_type[k]=0xbb;SpritePrep_LoadProperties(k);sprite_state[k]=9;
   Sprite_AstPrepareShopkeeper(k);assert(sprite_subtype2[k]==2);
   BG2HOFS_copy2=0x400+page*0x100;BG2VOFS_copy2=0x600;
   Sprite_SetX(k,BG2HOFS_copy2+0x80);Sprite_SetY(k,0x670);cur_sprite_x=Sprite_GetX(k);cur_sprite_y=Sprite_GetY(k);
   link_x_coord=Sprite_GetX(k);link_y_coord=Sprite_GetY(k)+16;link_x_coord_prev=link_x_coord;link_y_coord_prev=link_y_coord;
   link_direction_facing=0;filtered_joypad_L=0x80;g_ram[0xf36e]=g_ram[0xf36f]=24;
   WORD(g_ram[0xf360])=0xfff0;WORD(g_ram[0xf362])=1;g_ram[0x40c]=0xff;
   oam_cur_ptr=0x830;oam_ext_cur_ptr=0xa2c;cur_object_index=k;
   memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned low=0x1ff,used,n;
   unsigned f=room_index*2+page;
   for(unsigned stage=0;stage<5;stage++) {
     // The common frame caller resets OAM bases; the actual receipt and
     // clerk routines still execute on independently evolving WRAM/PPU.
     oam_cur_ptr=WORD(ref_ram[0x90])=0x830;oam_ext_cur_ptr=WORD(ref_ram[0x92])=0xa2c;
     if(stage==1 || stage==2 || stage==4) {
       assert(main_module_index==0x0a && ref_ram[0x10]==0x0a);
       main_module_index=saved_module_for_menu;ref_ram[0x10]=ref_ram[0x10c];
       submodule_index=ref_ram[0x11]=0;
     }
     if(stage==2) {
       unsigned j=0;while(j<5 && ancilla_type[j]!=0x22)j++;assert(j<5);
       assert(ancilla_aux_timer[j]==1 && ref_ram[0x3b1+j]==1);
       n=RunReturn(sn,0x88,0xc20d,false,0x30,j,0,&used);
       assert(ZeldaAstRunReceiptUpdate(j));
       assert(!ancilla_type[j] && WORD(g_ram[0xf360])==0x11c && WORD(g_ram[0xf362])==2);
     } else {
       if(stage==3) { // retire state two, then attempt a second solicitation.
         n=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&used);SpriteActive_Main(k);
         if(used<low)low=used;sequence_steps+=n;
         if(!Compare(sn,ref_ram,low,week,k,f,"sequence_reset",n,true))return 1;
         assert(sprite_ai_state[k]==0);
         sprite_delay_aux4[k]=ref_ram[0xf10+k]=0;
         oam_cur_ptr=WORD(ref_ram[0x90])=0x830;oam_ext_cur_ptr=WORD(ref_ram[0x92])=0xa2c;
       }
       n=RunReturn(sn,0x86,0x91b3,false,0x30,k,0,&used);SpriteActive_Main(k);
     }
     if(used<low)low=used;sequence_steps+=n;
     if(!Compare(sn,ref_ram,low,week,k,f,(const char*[]){"sequence_prompt","sequence_grant","sequence_credit","sequence_repeat","sequence_denied"}[stage],n,stage>=1))return 1;
     if(stage==0 || stage==3)assert(sprite_ai_state[k]==1 && dialogue_message_index==0x51);
     if(stage==1)assert(sprite_ai_state[k]==2 && dialogue_message_index==0x80);
     if(stage==4)assert(sprite_ai_state[k]==0 && WORD(g_ram[0xf360])==0x11c && WORD(g_ram[0xf362])==2);
   }
   sequences++;
 }
 fprintf(stderr,"GIFT_SEQUENCE,%u,%llu\n",sequences,sequence_steps);
 assert(dialogues&&rewards&&repeated);fprintf(stderr,"GIFT,%u,%u,%u,%u,%llu\n",cases,dialogues,rewards,repeated,steps);return 0;
}
