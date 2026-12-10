#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ancilla.h"
#include "src/player.h"
#include "src/dungeon.h"
#include "snes/dma.h"
// Original broadcast cartridge save window. No reference state is fed back
// into the native engine after fixture initialization.
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t b, uint16_t a) {
  if(b>=0x10 && b<=0x12 && a>=0x5000 && a<0x6000) return c->ram[(b-0x10)*0x1000+a-0x5000];
  return __real_cart_read(c,b,a);
}
void __wrap_cart_write(Cart *c, uint8_t b, uint16_t a, uint8_t v) {
  if(b>=0x10 && b<=0x12 && a>=0x5000 && a<0x6000) {c->ram[(b-0x10)*0x1000+a-0x5000]=v;return;}
  __real_cart_write(c,b,a,v);
}
static unsigned long long steps;
static unsigned Run(Snes *sn, unsigned bank, unsigned pc, unsigned a, unsigned k) {
  Cpu *c=sn->cpu; c->k=bank; c->db=bank==0x81?0:bank; c->pc=pc; c->dp=0; c->e=false; c->sp=0x1fd;
  cpu_setFlags(c,0x30); c->a=a; c->x=k; c->y=0;
  WORD(sn->ram[0x1fe])=0x7fff;
  unsigned n=0, low=c->sp;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    if(++n>=500000){fprintf(stderr,"timeout PC=%02x:%04x SP=%04x\n",c->k,c->pc,c->sp);abort();}cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<low)low=c->sp;
  }
  steps+=n;return low;
}
static bool Equal(Snes *sn,unsigned low) {
  unsigned diff=0;
  for(unsigned i=16;i<0x20000;i++)if(!(i>low&&i<=0x1ff)&&g_ram[i]!=sn->ram[i]) {
    if(diff++<16)fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);
  }
  unsigned s=memcmp(g_zenv.sram,sn->cart->ram,0x4000)!=0;
  unsigned v=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
  unsigned c=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
  unsigned o=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
  if(diff||s||v||c||o)fprintf(stderr,"diff=%u s=%u v=%u c=%u o=%u\n",diff,s,v,c,o);
  return !(diff||s||v||c||o);
}
int main(int argc,char **argv) {
  assert(argc==4);size_t rs,as;uint8 *rom=ReadWholeFile(argv[1],&rs),*assets=ReadWholeFile(argv[2],&as);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(ZeldaConfigureAstCampaign(rom,rs,week));assert(Sprite_ConfigureAst(rom,rs,week,false));
  uint8 ref[0x20000];Snes *sn=snes_init(ref);cart_load(sn->cart,1,rom,rs,0x4000);sn->astReference=true;
  unsigned cases=0,pickups=0;
  const uint8 items[]={0x37,0x10,0xf,0x38,0x39,0x26,0x20};
  for(unsigned k=0;k<5;k++)for(unsigned it=0;it<sizeof(items);it++)for(unsigned variant=0;variant<512;variant++) {
    unsigned f=variant<256?variant:(((variant-256)*73)&255)|(((variant-256)%16)<<8);
    memset(g_ram,0,0x20000);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);
    main_module_index=3;player_is_indoors=1;dungeon_room_index=(f&1)?6:0x15;cur_palace_index_x2=4;
    WORD(g_ram[0x2b2])=(week-1)*2;
    ancilla_type[k]=0x29;ancilla_numspr[k]=0x10;ancilla_item_to_link[k]=items[it];
    ancilla_z[k]=(uint8[]){0,8,23,24,32,128,2,0}[(f>>3)&7];ancilla_z_vel[k]=(f&1)?-48:24;ancilla_z_subpixel[k]=f*17;
    ancilla_step[k]=(f>>1)%3;ancilla_aux_timer[k]=(f&4)?0:9;ancilla_L[k]=(f>>1)%3;ancilla_arr3[k]=f&2;
    dung_savegame_state_bits=(uint16[]){0x8000,0x4000,0,0x8000}[(f>>6)&3];byte_7E04C2=(uint8[]){0,1,128,0}[(f>>4)&3];ancilla_G[k]=(f&0x40)?1:0;
    submodule_index=(f&2)?2:0;ancilla_floor[k]=f&1;sort_sprites_setting=(f>>2)&1;
    BG2HOFS_copy=BG2VOFS_copy=BG2HOFS_copy2=BG2VOFS_copy2=0x1200;static const int positions[]={0x80,-8,0,0xf8};
    uint16 px=0x1200+positions[(f>>8)&3], py=0x1200+positions[(f>>10)&3];
    Ancilla_SetX(k,px);Ancilla_SetY(k,py);
    link_x_coord=(f&0x20)?px:px+64;link_y_coord=(f&0x20)?py-4+ancilla_z[k]:py+64;
    g_ram[0xf340]=1;g_ram[0xf36e]=80;g_ram[0xf36f]=64;g_ram[0xf370]=64;g_ram[0xf371]=2;
    link_sword_type=1;link_shield_type=0;link_armor=0;link_direction_facing=2;
    frame_counter=f;cur_object_index=k;Oam_ResetRegionBases();oam_cur_ptr=0x800;oam_ext_cur_ptr=0xa20;
    memset(g_ram+0x800,0xf0,0x200);memcpy(ref,g_ram,sizeof ref);
    unsigned low=Run(sn,0x88,0x8348,0x29,k);Ancilla_ExecuteOne(0x29,k);
    if(!Equal(sn,low)){fprintf(stderr,"week=%u slot=%u item=%02x f=%u\n",week,k,items[it],f);return 1;}
    cases++;pickups+=item_receipt_method==3;
  }
  unsigned chains=0,ticks=0,prizes=0;
  // Two current-episode destination records. Start with a defeated boss
  // and its original room tag; no player movement or boss fight is claimed.
  const uint8 *op=rom+0x6165,*from=rom+(WORD(op[9])-0x8000),*to=rom+(WORD(op[15])-0x8000);
  const uint8 *reward=rom+0xc7d2,*mask=rom+0x8000+(WORD(reward[17])-0x8000);
  for(unsigned boss=0;boss<2;boss++)for(unsigned f=0;f<8;f++) {
    unsigned idx=2*(week-1)+boss,room=from[idx],palace=idx+1;
    unsigned match=2*week;while(match&&from[match-1]!=room)match--;assert(match);
    snes_reset(sn,true);ppu_reset(g_zenv.ppu);memset(g_ram,0,sizeof ref);memset(g_zenv.sram,0,0x4000);memset(sn->cart->ram,0,0x4000);
    main_module_index=3;player_is_indoors=1;dungeon_room_index=dungeon_room_index_prev=dungeon_room_index2=room;
    WORD(g_ram[0x2b2])=(week-1)*2;cur_palace_index_x2=palace*2;
    g_ram[0xf340]=1;g_ram[0xf36e]=80;g_ram[0xf36f]=64;g_ram[0xf370]=64;g_ram[0xf371]=f&3;
    link_sword_type=1;link_shield_type=0;link_armor=0;link_direction_facing=2;link_z_coord=0xffff;
    BG2HOFS_copy=BG2HOFS_copy2=(room&15)*512;BG2VOFS_copy=BG2VOFS_copy2=(room>>4)*512;
    link_x_coord=BG2HOFS_copy2+0x78;link_y_coord=BG2VOFS_copy2+0x74;
    dung_hdr_tag[f&1]=0x25;g_ram[14]=f&1;dung_savegame_state_bits=0x8000;
    ancilla_alloc_rotate=f%5;sort_sprites_setting=f&1;link_is_on_lower_level=(f>>1)&1;
    memcpy(attributes_for_tile,rom+0x728ed,0x140);memcpy(attributes_for_tile+0x1c0,rom+0x728ed+0x140,0x40);
    memcpy(ref,g_ram,sizeof ref);
    unsigned low=Run(sn,0x81,0xc7d2,0,0);RoomTag_GetHeartForPrize(f&1);
    if(!Equal(sn,low)){fprintf(stderr,"chain tag w=%u boss=%u f=%u\n",week,boss,f);return 1;}
    unsigned slot=5;for(unsigned j=0;j<5;j++)if(ancilla_type[j]==0x29){assert(slot==5);slot=j;}assert(slot<5&&ancilla_item_to_link[slot]==0x37);
    unsigned paid=0;
    for(unsigned tick=0;tick<480;tick++) {
      // Independent fixture clocks and dialogue dismissal, as in the
      // existing receipt tick probe. No game state is copied between sides.
      frame_counter++;ref[0x1a]++;
      if(main_module_index==0xa && tick%4==0){main_module_index=saved_module_for_menu;submodule_index=0;}
      if(ref[0x10]==0xa && tick%4==0){ref[0x10]=ref[0x10c];ref[0x11]=0;}
      Oam_ResetRegionBases();const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};memcpy(ref+0xfe0,bases,sizeof bases);
      oam_cur_ptr=WORD(ref[0x90])=0x800;oam_ext_cur_ptr=WORD(ref[0x92])=0xa20;
      unsigned type=ancilla_type[slot];assert(type==ref[0xc4a+slot]);
      cur_object_index=ref[0xfa0]=slot;
      unsigned used=Run(sn,0x88,0x8348,type,slot);if(used<low)low=used;Ancilla_ExecuteOne(type,slot);ticks++;
      if(!Equal(sn,low)){fprintf(stderr,"chain w=%u boss=%u f=%u tick=%u type=%02x slot=%u\n",week,boss,f,tick,type,slot);return 1;}
      if(type==0x29 && ancilla_type[slot]!=0x29) {
        unsigned next=5;for(unsigned j=0;j<5;j++)if(ancilla_type[j]==0x22){assert(next==5);next=j;}
        assert(next<5&&item_receipt_method==3&&(g_ram[0xf37c]&mask[palace]));slot=next;paid++;prizes++;
      } else if(type==0x22 && !ancilla_type[slot]) {
        assert(paid==1 && !item_receipt_method && dungeon_room_index==to[match-1]);chains++;break;
      }
      assert(tick!=479);
    }
  }
  printf("week=%u cases=%u pickups=%u chains=%u chain_ticks=%u prizes=%u steps=%llu\n",week,cases,pickups,chains,ticks,prizes,steps);snes_free(sn);return 0;
}
