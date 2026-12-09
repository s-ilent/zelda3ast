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
int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[3]); assert(week >= 1 && week <= 4);
  size_t rs, as;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as);
  assert(rs == 0x100000 && ZeldaInstallAssetPack(assets, as));
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstCampaign(rom, rs, week));
  assert(Sprite_ConfigureAst(rom, rs, week, false));
  Sprite_SetAstCounterSource(Counter, NULL);
  uint8 ref[0x20000]; Snes *sn = snes_init(ref); cart_load(sn->cart, 1, rom, rs, 0x4000);
  unsigned init=0, effects=0, closed=0;
  for(unsigned dir=0;dir<4;dir++) for(unsigned occupied=0;occupied<6;occupied++)
  for(unsigned pos=0;pos<8;pos++) for(unsigned floor=0;floor<2;floor++) for(unsigned sort=0;sort<2;sort++) {
    memset(g_ram,0,sizeof(ref)); min_stack=0x1ff;
    player_is_indoors=1; main_module_index=7; link_direction_facing=dir*2;
    link_x_coord=0x1200+(uint8[]){0,4,12,64,128,230,250,255}[pos];
    link_y_coord=0x1200+(uint8[]){0,4,12,64,128,230,250,255}[7-pos];
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200; link_is_on_lower_level=floor; link_is_on_lower_level_mirror=floor;
    sort_sprites_setting=sort; oam_priority_value=0x2000;
    if(occupied==1) ancilla_type[4]=0x31;
    if(occupied==2) ancilla_type[4]=ancilla_type[3]=0x1b;
    if(occupied==3) memset(ancilla_type,0x20,5);
    if(occupied==4) {memset(ancilla_type,0x20,5);ancilla_type[0]=0x3c;}
    if(occupied==5) {memset(ancilla_type,0x20,4);ancilla_type[4]=0x31;}
    memcpy(ref,g_ram,sizeof(ref));
    unsigned sp=RunEx(sn,0x89,0x9619,0x1b,0,1,true);
    AncillaAdd_WallTapSpark(0x1b,1);
    if(!Equal(sn,sp)){fprintf(stderr,"init w=%u dir=%u occupied=%u pos=%u floor=%u sort=%u\n",week,dir,occupied,pos,floor,sort);return 1;}
    init++;
    if(occupied==2)continue;
    int k=4;while(k>=0 && ancilla_type[k]!=0x1b)--k;
    if(k<0)continue;
    for(unsigned frame=0;frame<16 && ancilla_type[k];frame++) {
      Oam_ResetRegionBases(); oam_cur_ptr=0x800; oam_ext_cur_ptr=0xa20;
      WORD(ref[0x90])=0x800; WORD(ref[0x92])=0xa20;
      const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140}; memcpy(ref+0xfe0,bases,sizeof(bases));
      cur_object_index=ref[0xfa0]=k;
      uint8 type=ancilla_type[k];
      sp=RunEx(sn,0x88,0x8348,type,k,0,false); Ancilla_ExecuteOne(type,k);
      if(!Equal(sn,sp)){fprintf(stderr,"effect w=%u dir=%u occupied=%u pos=%u floor=%u sort=%u frame=%u type=%02x slot=%d\n",week,dir,occupied,pos,floor,sort,frame,type,k);return 1;}
      effects++;
    }
    assert(!ancilla_type[k]);closed++;
  }
  unsigned hold=0, taps=0;
  for(unsigned dir=0;dir<4;dir++) for(unsigned drag=0;drag<3;drag++)
  for(unsigned sword=0;sword<6;sword++) for(unsigned pos=0;pos<4;pos++)
  for(unsigned occupied=0;occupied<3;occupied++) for(unsigned floor=0;floor<2;floor++)
  for(unsigned outdoors=0;outdoors<2;outdoors++) {
    memset(g_ram,0,sizeof(ref)); min_stack=0x1ff;
    player_is_indoors=!outdoors; main_module_index=outdoors?9:7; link_direction_facing=dir*2;
    link_sword_type=sword==5?255:sword; bitmask_of_dragstate=(uint8[]){1,8,9}[drag];
    link_x_coord=0x1240+pos*32; link_y_coord=0x1240+pos*32;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200; link_is_on_lower_level=floor; link_is_on_lower_level_mirror=floor;
    tilemap_location_calc_mask=outdoors?0xfff:0x1ff;
    if(outdoors) {
      overworld_offset_base_y=0x1200; overworld_offset_base_x=0x240;
      overworld_offset_mask_y=0x1f8; overworld_offset_mask_x=0x3e;
      for(unsigned j=0;j<0x1000;j++) overworld_tileattr[j]=0;
    } else memset(dung_bg2_attr_table,1,0x2000);
    button_b_frames=12; link_delay_timer_spin_attack=0; button_mask_b_y=0x80;
    if(occupied==1) memset(ancilla_type,0x20,5);
    if(occupied==2) ancilla_type[4]=ancilla_type[3]=0x1b;
    memcpy(ref,g_ram,sizeof(ref));
    for(unsigned frame=0;frame<24;frame++) {
      bool tap = button_b_frames==12 && link_delay_timer_spin_attack==0 && sword!=0 && sword!=5;
      unsigned sp=RunEx(sn,0x87,0x9fef-(week>=3?5:0),0,0,0,false);
      Player_Sword_SpinAttackJerks_HoldDown();
      if(!Equal(sn,sp)){fprintf(stderr,"hold w=%u dir=%u drag=%u sword=%u pos=%u occupied=%u floor=%u outdoors=%u frame=%u\n",week,dir,drag,sword,pos,occupied,floor,outdoors,frame);return 1;}
      hold++;
      if(tap) { assert((sound_effect_1 & 0x3f)==(drag==0?5:6)); taps++; }
    }
  }
  // Exhaust all map16 indices for the ordinary non-destructive tool action.
  // The original three terrain-mutation classes are excluded explicitly;
  // those are guarded in production rather than replaced with ALTTP logic.
  unsigned lookup=0;
  uint16 mutation[3], shovel_tiles[10];
  const uint16 operands[] = {0xb890, 0xb898, 0xb8fa};
  for(unsigned i=0;i<3;i++) {
    const uint8 *p=rom+0x1b*0x8000+operands[i]-0x8000;
    assert(p[0]==0xc9); mutation[i]=p[1]|p[2]<<8;
  }
  for(unsigned i=0;i<10;i++) {
    const uint8 *p=rom+0x1b*0x8000+0x38c8+i*5;
    assert(p[0]==0xc9); shovel_tiles[i]=p[1]|p[2]<<8;
  }
  for(unsigned tile=0;tile<4096;tile++) for(unsigned mode=0;mode<4;mode++) {
    bool shovel = mode & 2, flag = mode & 1;
    if(!shovel && (tile==mutation[0] || tile==mutation[1] || (!flag && tile==mutation[2]))) continue;
    bool dig = false;
    for(unsigned i=0;i<10;i++) dig |= tile==shovel_tiles[i];
    if(shovel && !flag && dig) continue;
    memset(g_ram,0,sizeof(ref)); min_stack=0x1ff;
    player_is_indoors=0; main_module_index=9;
    uint16 x=0x240 + (tile&31)*2 + ((tile>>10)&1), y=0x1200 + ((tile>>5)&31)*8;
    overworld_offset_base_y=0x1200; overworld_offset_base_x=0x240;
    overworld_offset_mask_y=0x1f8; overworld_offset_mask_x=0x3e;
    uint16 index=((y-0x1200)*8 + (x-0x240))/2;
    overworld_tileattr[index]=tile;
    link_item_in_hand=flag?0x40:0; link_position_mode=shovel?1:0;
    scratch_0=0x1357; scratch_1=0x2468;
    WORD(g_ram[0])=y; WORD(g_ram[2])=x;
    WORD(g_ram[6])=0xffff; word_7E04B2=0xabcd; index_of_interacting_tile=0x4321;
    memcpy(ref,g_ram,sizeof(ref));
    unsigned sp=RunEx(sn,0x9b,0xb84e,0,0,0,true);
    uint8 result=Overworld_ToolAndTileInteraction(x,y);
    if(!Equal(sn,sp) || result!=(uint8)sn->cpu->a) {
      fprintf(stderr,"lookup w=%u tile=%u mode=%u return=%02x/%02x\n",week,tile,mode,result,(uint8)sn->cpu->a);return 1;
    }
    lookup++;
  }
  printf("week=%u init=%u effects=%u closed=%u hold=%u taps=%u lookup=%u cpu=%u\n",week,init,effects,closed,hold,taps,lookup,steps);
  snes_free(sn);return 0;
}
