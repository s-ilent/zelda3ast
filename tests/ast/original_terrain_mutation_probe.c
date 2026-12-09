#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/ancilla.h"
#include "src/overworld.h"
static unsigned native_reads, reference_reads;
static uint8 Counter(void *unused) { return (uint8)(native_reads++ * 73 + 29); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  if (adr == 0x3c) return (uint8)(reference_reads++ * 73 + 29);
  return __real_ppu_read(p, adr);
}
static unsigned steps, min_stack;
static unsigned RunEx(Snes *sn, uint8 bank, uint16 pc, uint8 a, uint8 x, uint8 y, bool rtl) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = pc; c->dp = 0; c->e = false; c->sp = rtl ? 0x1fc : 0x1fd;
  cpu_setFlags(c, 0x30); c->a = a; c->x = x; c->y = y;
  sn->ram[c->sp+1] = 0xff; sn->ram[c->sp+2] = 0x7f; if (rtl) sn->ram[0x1ff] = bank;
  unsigned minsp = c->sp, n = 0;
  while (c->k != bank || c->pc != 0x8000 || c->sp != 0x1ff) {
    assert(++n < 10000); cpu_runOpcode(c); if (c->sp < minsp) minsp = c->sp;
  }
  steps += n;
  if (minsp < min_stack) min_stack = minsp;
  return min_stack;
}
static bool Equal(Snes *sn, unsigned minsp) {
  if (!memcmp(g_ram, sn->ram, minsp + 1) && !memcmp(g_ram + 0x200, sn->ram + 0x200, 0x1fe00))
    return native_reads == reference_reads;
  unsigned diff = 0;
  for (unsigned i=0; i<0x20000; i++) {
    if (i > minsp && i <= 0x1ff) continue;
    if (g_ram[i] != sn->ram[i]) {
      if (diff++ < 16) fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);
    }
  }
  return !diff && native_reads == reference_reads;
}
static unsigned Run16(Snes *sn, uint8 bank, uint16 pc, uint16 a, uint16 x, uint16 y, bool rtl) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = pc; c->dp = 0; c->e = false; c->sp = rtl ? 0x1fc : 0x1fd;
  cpu_setFlags(c, 0); c->a = a; c->x = x; c->y = y;
  sn->ram[c->sp+1] = 0xff; sn->ram[c->sp+2] = 0x7f; if (rtl) sn->ram[0x1ff] = bank;
  unsigned n=0, minsp=c->sp;
  while(c->k!=bank || c->pc!=0x8000 || c->sp!=0x1ff) {
    assert(++n<10000); cpu_runOpcode(c); if(c->sp<minsp)minsp=c->sp;
  }
  steps+=n; return minsp;
}
static uint16 Rom16(const uint8 *rom, unsigned address) {
  const uint8 *p=rom+((address>>16)&0x7f)*0x8000+(address&0x7fff);
  return p[0]|p[1]<<8;
}
int main(int argc, char **argv) {
  assert(argc==4 || argc==5); unsigned week=atoi(argv[3]); assert(week>=1 && week<=4);
  size_t rs,as; uint8 *rom=ReadWholeFile(argv[1],&rs), *assets=ReadWholeFile(argv[2],&as);
  assert(rs==0x100000 && ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL); assert(ZeldaConfigureAstCampaign(rom,rs,week));
  assert(Sprite_ConfigureAst(rom,rs,week,false)); Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref[0x20000]; Snes *sn=snes_init(ref); cart_load(sn->cart,1,rom,rs,0x4000);
  if (argc==5) {
    unsigned sc=0; uint16 pos=0, tile=Rom16(rom,0x9bb891);
    memset(g_ram,0,sizeof(ref)); main_module_index=9;
    if (!strcmp(argv[4],"marker")) {
      bool found=false;
      for(sc=0;sc<64 && !found;sc++) {
        unsigned ptr=Rom16(rom,0x9bbdc1+2*sc);
        while(Rom16(rom,0x9b0000|ptr)!=0xffff){
          unsigned data=rom[0x1b*0x8000+ptr-0x8000+2];
          if(data>=0x80 && Rom16(rom,0x9bc058+(data&15))>=4096){pos=Rom16(rom,0x9b0000|ptr)&0x7fff;found=true;break;}
          ptr+=3;
        }
      }
      assert(found); --sc; tile=Rom16(rom,0x9bb8c9); link_position_mode=1;
    } else if (!strcmp(argv[4],"powder")) {
      link_item_in_hand=0x40;
    } else if (!strcmp(argv[4],"full-memory")) {
      num_memorized_tiles=0x200;
    } else assert(0);
    overworld_screen_index=sc; overworld_offset_mask_y=0x3f0; overworld_offset_mask_x=0x7e;
    uint16 x=pos&0x7e,y=(pos>>7)*16;
    overworld_tileattr[pos>>1]=tile; WORD(g_ram[0])=y; WORD(g_ram[2])=x;
    Overworld_ToolAndTileInteraction(x,y);
    fprintf(stderr,"Unsupported mutation did not fail closed\n"); return 1;
  }
  unsigned secret=0, dig=0, found=0, persist=0, transient=0, unsupported=0;
  for(unsigned sc=0;sc<65;sc++) for(unsigned variant=0;variant<4;variant++) {
    unsigned screen=sc==64?128:sc;
    for(unsigned pos=0;pos<0x2000;pos+=2) {
      memset(g_ram,0,sizeof(ref));
      overworld_screen_index=screen; link_item_in_hand=variant&1?0x40:0;
      if(screen<64)g_ram[0xf280+screen]=variant&2?2:0;
      dung_secrets_unk1=0xabcd; WORD(g_ram[0xe])=0x1357; WORD(g_ram[0])=0x5555; WORD(g_ram[2])=0x7777;
      memcpy(ref,g_ram,sizeof(ref));
      unsigned sp=Run16(sn,0x9b,0xc060,0,pos,0,false);
      uint16 ret=Overworld_RevealSecret(pos);
      bool present=WORD(ref[0xe])!=0x1357; // No-record exit also clears carry; fallback is untouched.
      if(!Equal(sn,sp) || ret!=(present?WORD(ref[0xe]):0)) {
        fprintf(stderr,"secret w=%u screen=%u pos=%04x variant=%u ret=%04x ref=%04x present=%d\n",week,screen,pos,variant,ret,sn->cpu->a,present);return 1;
      }
      secret++; found+=present;
    }
  }
  // Original diggable tile operands. Sweep every real secret location and
  // several ordinary positions, with nonempty upload/memorized buffers.
  uint16 tile[10]; for(unsigned i=0;i<10;i++)tile[i]=Rom16(rom,0x9bb8c9+5*i);
  for(unsigned sc=0;sc<64;sc++) {
    uint16 positions[64]={0,2,0x1ffe,0x7e0,0x800,0x1000}; unsigned count=6;
    unsigned ptr=Rom16(rom,0x9bbdc1+2*sc);
    while(Rom16(rom,0x9b0000|ptr)!=0xffff){assert(count<64);positions[count++]=Rom16(rom,0x9b0000|ptr)&0x7fff;ptr+=3;}
    for(unsigned p=0;p<count;p++) for(unsigned t=0;t<10;t++) for(unsigned v=0;v<4;v++) {
      uint16 pos=positions[p];
      // The original secret directory may supply a special non-Map16 marker.
      // It must be rejected rather than read as a 12-bit tile.
      unsigned ptr=Rom16(rom,0x9bbdc1+2*sc); bool invalid=false;
      while(Rom16(rom,0x9b0000|ptr)!=0xffff) {
        if((Rom16(rom,0x9b0000|ptr)&0x7fff)==pos) {
          unsigned data=rom[0x1b*0x8000+ptr-0x8000+2];
          invalid=data>=0x80 && Rom16(rom,0x9bc058+(data&15))>=4096;break;
        }ptr+=3;
      }
      if(invalid){unsupported++;continue;}
      memset(g_ram,0,sizeof(ref)); min_stack=0x1ff; main_module_index=9; overworld_screen_index=sc;
      overworld_offset_base_y=0x1200; overworld_offset_base_x=0x240;
      overworld_offset_mask_y=0x3f0; overworld_offset_mask_x=0x7e;
      // Original 64-wide map: pos = y*8 + x.
      uint16 x=0x240+(pos&0x7e)+(v&1), y=0x1200+(pos>>7)*16;
      if(v&2)y+=8; // select the other fine quadrant before redraw
      uint16 actual_pos=((y-0x1200)&0x3f0)*8+((x-0x240)&0x7e);
      assert(actual_pos==pos);
      overworld_tileattr[pos>>1]=tile[t]; link_position_mode=1;
      dung_secrets_unk1=0x8600; scratch_0=0x1357; scratch_1=0x2468;
      WORD(g_ram[0])=y;WORD(g_ram[2])=x;WORD(g_ram[6])=0xaabb;WORD(g_ram[0xe])=0xcdef;
      vram_upload_offset=v*16; num_memorized_tiles=v*2;
      for(unsigned j=0;j<64;j++)vram_upload_data[j]=0x1234+j;
      for(unsigned j=0;j<4;j++){memorized_tile_addr[j]=0x10+j;memorized_tile_value[j]=0x30+j;}
      memcpy(ref,g_ram,sizeof(ref));
      unsigned sp=RunEx(sn,0x9b,0xb84e,0,0,0,true);
      uint16 ret=Overworld_ToolAndTileInteraction(x,y);
      if(!Equal(sn,sp) || (uint8)ret!=(uint8)sn->cpu->a) {
        fprintf(stderr,"dig w=%u screen=%u pos=%04x tile=%04x variant=%u ret=%04x ref=%04x\n",week,sc,pos,tile[t],v,ret,sn->cpu->a);return 1;
      }
      assert(overworld_tileattr[pos>>1]!=tile[t] && nmi_load_bg_from_vram==1 && word_7E04B2==pos);
      dig++;if(num_memorized_tiles==v*2+2)persist++;else{assert(num_memorized_tiles==v*2);transient++;}
    }
  }
  unsigned cut=0, drops=0, cut_persist=0, cut_transient=0, cut_blocked=0, rng=0, cut_unsupported=0;
  uint16 tiles[]={Rom16(rom,0x9bb8fb),Rom16(rom,0x9bb891),Rom16(rom,0x9bb899)};
  for(unsigned sc=0;sc<64;sc++) {
    uint16 positions[64]={0,2,0x1ffe,0x7e0,0x800,0x1000}; unsigned count=6;
    unsigned ptr=Rom16(rom,0x9bbdc1+2*sc);
    while(Rom16(rom,0x9b0000|ptr)!=0xffff){assert(count<64);positions[count++]=Rom16(rom,0x9b0000|ptr)&0x7fff;ptr+=3;}
    for(unsigned p=0;p<count;p++)for(unsigned kind=0;kind<3;kind++)for(unsigned frame=0;frame<4;frame++)for(unsigned occupied=0;occupied<4;occupied++)for(unsigned flags=0;flags<4;flags++){
      uint16 pos=positions[p];
      unsigned ptr=Rom16(rom,0x9bbdc1+2*sc); bool invalid=false;
      while(Rom16(rom,0x9b0000|ptr)!=0xffff) {
        if((Rom16(rom,0x9b0000|ptr)&0x7fff)==pos) {
          unsigned data=rom[0x1b*0x8000+ptr-0x8000+2];
          invalid=data>=0x80 && Rom16(rom,0x9bc058+(data&15))>=4096;break;
        }ptr+=3;
      }
      if(invalid){cut_unsupported++;continue;}
      memset(g_ram,0,sizeof(ref)); native_reads=reference_reads=0; min_stack=0x1ff;
      main_module_index=9; overworld_screen_index=sc; overworld_area_index=sc; frame_counter=(frame*61+p*11+sc*7)&255;
      overworld_offset_base_y=0x1200; overworld_offset_base_x=0x240;
      overworld_offset_mask_y=0x3f0; overworld_offset_mask_x=0x7e;
      uint16 x=0x240+(pos&0x7e)+(flags&1),y=0x1200+(pos>>7)*16+(flags&2?8:0);
      assert(((y-0x1200)&0x3f0)*8+((x-0x240)&0x7e)==pos);
      overworld_tileattr[pos>>1]=tiles[kind]; link_position_mode=0;
      link_x_coord=x*8;link_y_coord=y; BG2HOFS_copy2=link_x_coord-128; BG2VOFS_copy2=link_y_coord-128;
      g_ram[0xf3c7]=flags&1?2:0; g_ram[0xf359]=flags&2?1:0;
      overworld_secret_subst_ctr=(frame+sc+p)&15; is_in_dark_world=frame&1;
      if(occupied==1) memset(sprite_state,9,14);
      if(occupied==2) memset(sprite_state,9,15);
      if(occupied==3) memset(sprite_state,9,16);
      WORD(g_ram[0])=y;WORD(g_ram[2])=x;WORD(g_ram[6])=0xaabb;WORD(g_ram[0xe])=0xcdef;
      dung_secrets_unk1=0xab00; vram_upload_offset=16; num_memorized_tiles=4;
      memcpy(ref,g_ram,sizeof(ref));
      unsigned sp=RunEx(sn,0x9b,0xb84e,0,0,0,true);
      uint16 ret=Overworld_ToolAndTileInteraction(x,y);
      if(!Equal(sn,sp) || (uint8)ret!=(uint8)sn->cpu->a) {
        fprintf(stderr,"cut w=%u kind=%u frame=%u occupied=%u flags=%u screen=%u pos=%04x ret=%04x ref=%04x rng=%u/%u\n",week,kind,frame,occupied,flags,sc,pos,ret,sn->cpu->a,native_reads,reference_reads);return 1;
      }
      assert(overworld_tileattr[pos>>1]!=tiles[kind] && nmi_load_bg_from_vram==1);
      if(occupied==3)cut_blocked++;else assert(sprite_type[15]==0xec && sprite_state[15]==6);
      if(num_memorized_tiles==6)cut_persist++;else{assert(num_memorized_tiles==4);cut_transient++;}
      if(occupied<2 && sprite_state[14]==9 && sprite_type[14]!=0) drops++;
      rng+=native_reads;cut++;
    }
  }
  printf("week=%u secret=%u found=%u dig=%u persist=%u transient=%u unsupported=%u cut=%u drops=%u cut_persist=%u cut_transient=%u cut_blocked=%u cut_unsupported=%u rng=%u cpu=%u\n",week,secret,found,dig,persist,transient,unsupported,cut,drops,cut_persist,cut_transient,cut_blocked,cut_unsupported,rng,steps);
  snes_free(sn);return 0;
}
