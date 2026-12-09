#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/ancilla.h"
static unsigned native_reads, reference_reads;
static uint8 Counter(void *unused) { return (uint8)(native_reads++ * 73 + 29); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  if (adr == 0x3c) return (uint8)(reference_reads++ * 73 + 29);
  return __real_ppu_read(p, adr);
}
static unsigned steps, min_stack;
static unsigned Run(Snes *sn, uint8 bank, uint16 pc, uint8 a, uint8 x) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = pc; c->dp = 0; c->e = false; c->sp = 0x1fd;
  cpu_setFlags(c, 0x30); c->a = a; c->x = x; c->y = 0;
  sn->ram[0x1fe] = 0xff; sn->ram[0x1ff] = 0x7f;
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
  unsigned count=0, full=0, sparks=0, reads=0, cancelled=0, released=0, calls=0;
  // Synthetic hold-state fixtures, independent from initialization onward.
  for (unsigned dir=0;dir<4;dir++) for (unsigned sword=0;sword<6;sword++)
  for (unsigned bonus=0;bonus<2;bonus++) for (unsigned speed=0;speed<3;speed++)
  for (unsigned occupied=0;occupied<5;occupied++) for (unsigned initial=0;initial<4;initial++) {
    memset(g_ram, 0, sizeof(ref)); native_reads=reference_reads=0; min_stack=0x1fd;
    player_is_indoors=1; main_module_index=7; link_direction_facing=dir*2;
    link_sword_type=sword==5?255:sword; link_x_coord=0x1280+32*dir; link_y_coord=0x127f;
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200; link_is_on_lower_level=dir&1;
    button_b_frames=9; button_mask_b_y=0x80; link_spin_attack_step_counter=(uint8[]){0,1,46,47}[initial];
    link_speed_setting=(uint8[]){0,4,16}[speed];
    WORD(g_ram[0x2b6])=bonus?0x100:0;
    if (occupied==1) ancilla_type[4]=0x30;
    if (occupied==2) memset(ancilla_type,0x20,10);
    if (occupied==3) ancilla_type[9]=0x3c;
    if (occupied==4) memset(ancilla_type+5,0x20,5);
    memcpy(ref,g_ram,sizeof(ref));
    for (unsigned frame=0;frame<72;frame++) {
      frame_counter=ref[0x1a]=frame;
      joypad1H_last=ref[0xf0]=kJoypadH_B;
      unsigned sp=Run(sn,0x87,0x9fef-(week>=3?5:0),0,0);
      Player_Sword_SpinAttackJerks_HoldDown();
      if (!Equal(sn,sp)) { fprintf(stderr,"hold w=%u dir=%u sword=%u bonus=%u speed=%u occupied=%u initial=%u frame=%u reads=%u/%u\n",week,dir,sword,bonus,speed,occupied,initial,frame,native_reads,reference_reads); return 1; }
      count++;
      for (int k=9;k>=0;k--) {
        uint8 type=ancilla_type[k]; if (type!=0x3c && type!=0x0d) continue;
        Oam_ResetRegionBases(); oam_cur_ptr=0x800; oam_ext_cur_ptr=0xa20;
        WORD(ref[0x90])=0x800; WORD(ref[0x92])=0xa20;
        const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140}; memcpy(ref+0xfe0,bases,sizeof(bases));
        cur_object_index=ref[0xfa0]=k;
        sp=Run(sn,0x88,0x8348,type,k); Ancilla_ExecuteOne(type,k);
        if(!Equal(sn,sp)){fprintf(stderr,"effect w=%u dir=%u type=%u frame=%u slot=%d\n",week,dir,type,frame,k);return 1;}
        calls++; full+=type==0x0d; sparks+=type==0x3c;
      }
    }
    reads+=native_reads;
    set_when_damaging_enemies=ref[0x47]=1;
    unsigned sp=Run(sn,0x87,0x9fef-(week>=3?5:0),0,0);
    Player_Sword_SpinAttackJerks_HoldDown();
    if(!Equal(sn,sp)){fprintf(stderr,"cancel w=%u dir=%u sword=%u\n",week,dir,sword);return 1;}
    cancelled++;
    // Release before full charge. Compare the original control routine's
    // actual return, not a separately invoked reset helper.
    button_b_frames=ref[0x3c]=9;
    link_spin_attack_step_counter=ref[0x79]=(uint8[]){0,1,46,47}[initial];
    joypad1H_last=ref[0xf0]=0;
    link_speed_setting=ref[0x5e]=12;
    button_mask_b_y=ref[0x3a]=0x81;
    bitmask_of_dragstate=ref[0x48]=0x89;
    link_cant_change_direction=ref[0x50]=3;
    sp=Run(sn,0x87,0x9fc2-(week>=3?5:0),0,0);
    HandleSwordControls();
    if(!Equal(sn,sp)){fprintf(stderr,"release w=%u dir=%u sword=%u\n",week,dir,sword);return 1;}
    released++;
  }
  printf("week=%u hold=%u effects=%u full=%u sparkle=%u rng=%u cancel=%u release=%u cpu=%u\n",week,count,calls,full,sparks,reads,cancelled,released,steps);
  snes_free(sn);return 0;
}
