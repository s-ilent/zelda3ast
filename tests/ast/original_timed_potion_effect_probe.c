#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/player.h"
#include "src/ancilla.h"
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
  assert(!memcmp(g_zenv.sram,sn->cart->ram,0x4000));
  assert(!memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram)));
  assert(!memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram)));
  assert(!memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam)));
  if (!memcmp(g_ram, sn->ram, minsp + 1) && !memcmp(g_ram + 0x200, sn->ram + 0x200, 0x1fe00))
    return true;
  unsigned diff = 0;
  for (unsigned i=0; i<0x20000; i++) {
    if (i > minsp && i <= 0x1ff) continue;
    if (g_ram[i] != sn->ram[i]) {
      if (diff++ < 16) fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],sn->ram[i]);
    }
  }
  return !diff;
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
  uint8 ref[0x20000]; Snes *sn = snes_init(ref); cart_load(sn->cart, 1, rom, rs, 0x4000);
  memset(g_zenv.sram,0,0x4000); memset(sn->cart->ram,0,0x4000);
  ppu_reset(g_zenv.ppu); ppu_reset(sn->ppu);
  unsigned init=0, effects=0, closed=0, failed_alloc=0, paused=0;
  unsigned emission_checks=0, emissions=0;
  // Check the actual shared player-tail gate, including zero/expiry,
  // non-multiple-of-four ticks and immobilization, both indoors/outdoors.
  for (unsigned t=0; t<10; t++) for (unsigned indoors=0; indoors<2; indoors++)
  for (unsigned immobilized=0; immobilized<2; immobilized++) for (unsigned dir=0; dir<4; dir++)
  for (unsigned phase=0; phase<8; phase++) {
    memset(g_ram,0,sizeof(ref)); min_stack=0x1ff;
    WORD(g_ram[0x2b6])=(uint16[]){0,1,2,3,4,5,8,35999,36000,65535}[t];
    player_is_indoors=indoors; main_module_index=indoors?3:5;
    flag_is_link_immobilized=immobilized; link_direction_facing=dir*2;
    frame_counter=phase*2; link_x_coord=0x1234; link_y_coord=0x1256; link_z_coord=0xffff;
    memcpy(ref,g_ram,sizeof(ref));
    unsigned sp=RunEx(sn,0x87,0x8683,0,0,0,false);
    HandleSomariaAndGraves();
    if (!Equal(sn,sp)) {fprintf(stderr,"emission w=%u t=%u indoors=%u immob=%u dir=%u phase=%u\n",week,t,indoors,immobilized,dir,phase);return 1;}
    bool emitted=ancilla_type[4]==0x44;
    assert(emitted==(!immobilized && WORD(g_ram[0x2b6]) && !(WORD(g_ram[0x2b6])&3)));
    emissions+=emitted; emission_checks++;
  }
  for(unsigned dir=0;dir<4;dir++) for(unsigned occupied=0;occupied<8;occupied++)
  for(unsigned pos=0;pos<8;pos++) for(unsigned floor=0;floor<2;floor++) for(unsigned sort=0;sort<2;sort++)
  for(unsigned phase=0;phase<8;phase++) {
    memset(g_ram,0,sizeof(ref)); min_stack=0x1ff;
    player_is_indoors=1; main_module_index=3; link_direction_facing=dir*2;
    link_x_coord=0x1200+(uint8[]){0,4,12,64,128,230,250,255}[pos];
    link_y_coord=0x1200+(uint8[]){0,4,12,64,128,230,250,255}[7-pos];
    link_z_coord=(uint16[]){0xffff,0,1,16}[pos&3];
    BG2HOFS_copy2=BG2VOFS_copy2=0x1200; link_is_on_lower_level=floor; link_is_on_lower_level_mirror=floor;
    sort_sprites_setting=sort; oam_priority_value=0x2000; frame_counter=phase*2;
    ancilla_alloc_rotate=1;
    if(occupied==1) ancilla_type[4]=0x31;
    if(occupied==2) ancilla_type[4]=0x44;
    if(occupied==3) memset(ancilla_type,0x20,5);
    if(occupied==4) {memset(ancilla_type,0x20,5);ancilla_type[0]=0x3c;}
    if(occupied==5) {memset(ancilla_type,0x20,4);ancilla_type[4]=0x31;}
    if(occupied==6) ancilla_type[4]=ancilla_type[3]=0x44;
    if(occupied==7) {memset(ancilla_type,0x20,5);ancilla_type[0]=0xa;}
    uint8 old_types[5];memcpy(old_types,ancilla_type,5);
    memcpy(ref,g_ram,sizeof(ref));
    unsigned sp=RunEx(sn,0x89,0x914b,0,0,0,true);
    Ancilla_AstTimedPotionSpark();
    if(!Equal(sn,sp)){fprintf(stderr,"init w=%u dir=%u occupied=%u pos=%u floor=%u sort=%u phase=%u\n",week,dir,occupied,pos,floor,sort,phase);return 1;}
    init++;
    int k=4;while(k>=0 && (ancilla_type[k]!=0x44 || old_types[k]==0x44))--k;
    if(k<0){failed_alloc++;continue;}
    for(unsigned frame=0;frame<20 && ancilla_type[k];frame++) {
      Oam_ResetRegionBases(); oam_cur_ptr=0x800; oam_ext_cur_ptr=0xa20;
      WORD(ref[0x90])=0x800; WORD(ref[0x92])=0xa20;
      const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140}; memcpy(ref+0xfe0,bases,sizeof(bases));
      // Synthetic interface pause: the shared dispatch must draw but not decrement.
      submodule_index=ref[0x11]=(frame>=2 && frame<5)?9:0;
      cur_object_index=ref[0xfa0]=k;
      WORD(g_ram[0x0e])=WORD(ref[0x0e])=0xa500+frame;
      uint8 type=ancilla_type[k];
      sp=RunEx(sn,0x88,0x8348,type,k,0,false); Ancilla_ExecuteOne(type,k);
      if(!Equal(sn,sp)){fprintf(stderr,"effect w=%u dir=%u occupied=%u pos=%u floor=%u sort=%u phase=%u frame=%u slot=%d\n",week,dir,occupied,pos,floor,sort,phase,frame,k);return 1;}
      effects++;paused+=submodule_index!=0;
    }
    assert(!ancilla_type[k]);closed++;
  }
  printf("week=%u init=%u effects=%u closed=%u failed_alloc=%u paused=%u emission_checks=%u emissions=%u cpu=%u\n",week,init,effects,closed,failed_alloc,paused,emission_checks,emissions,steps);
  snes_free(sn);return 0;
}
