#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_broadcast.h"
#include "src/overworld.h"
#include "src/nmi.h"
#include "src/load_gfx.h"
#include "snes/dma.h"

static bool Compare(Snes *sn, const uint8 *ref_ram, unsigned minsp,
                    unsigned week, unsigned sc, unsigned f,
                    const char *stage, unsigned steps) {
  unsigned diff = 0;
  // Only direct-page call scratch and the actual touched CPU stack.
  if (memcmp(g_ram+16,ref_ram+16,minsp-15) || memcmp(g_ram+0x200,ref_ram+0x200,0x1fe00))
  for (unsigned i = 0; i < 0x20000; i++) if (g_ram[i] != ref_ram[i]) {
    if (i < 16 || (i > minsp && i <= 0x1ff)) continue;
    if (++diff <= 20) fprintf(stderr, "%s WRAM %05x %02x %02x\n", stage, i, g_ram[i], ref_ram[i]);
  }
  unsigned sr = memcmp(g_zenv.sram, sn->cart->ram, 0x4000) != 0;
  unsigned v = memcmp(g_zenv.ppu->vram, sn->ppu->vram, sizeof(sn->ppu->vram)) != 0;
  unsigned cg = memcmp(g_zenv.ppu->cgram, sn->ppu->cgram, sizeof(sn->ppu->cgram)) != 0;
  unsigned oa = memcmp(g_zenv.ppu->oam, sn->ppu->oam, sizeof(sn->ppu->oam)) != 0;
  printf("%u,%u,%s,%u,%u,%u,%u,%u,%u,%u\n", week, sc, stage, f, steps, diff, sr, v, cg, oa);
  if(diff || sr || v || cg || oa) fflush(stdout);
  return !(diff || sr || v || cg || oa);
}

#include "src/sprite.h"
#include "src/sprite_main.h"

static unsigned RunReturn(Snes *sn, unsigned bank, unsigned entry, bool long_return,
                          unsigned flags, unsigned x, unsigned y, unsigned *minsp) {
  Cpu *c=sn->cpu;
  c->k=bank; c->db=bank==0x8c?0x80:bank; c->pc=entry; c->dp=0; c->e=false;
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
// Supply independently sampled synthetic $213C values to both sides.
// This compares RNG state and call counts, not physical raster timing.
static unsigned samples, ref_samples;
static uint8 seed;
static uint8 Counter(void *unused) { (void)unused; samples++; return seed; }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t addr) {
  if (addr==0x3c) {ref_samples++; return seed;}
  return __real_ppu_read(p,addr);
}
int main(int argc,char **argv) {
  assert(argc==4);
  unsigned week=atoi(argv[3]);assert(week>=1&&week<=4);
  size_t os,as;uint8 *rom=ReadWholeFile(argv[1],&os),*assets=ReadWholeFile(argv[2],&as);
  assert(os==0x100000&&ZeldaInstallAssetPack(assets,as));
  ZeldaInitializeAst();ZeldaSetLanguage(NULL);assert(Sprite_ConfigureAst(rom,os,week,false));assert(ZeldaConfigureAstCampaign(rom,os,week));
  Sprite_SetAstCounterSource(Counter,NULL);
  uint8 ref_ram[0x20000];Snes *sn=snes_init(ref_ram);cart_load(sn->cart,1,rom,os,0x4000);
  puts("week,screen,stage,fixture,steps,wram_outside_scratch,sram,vram,cgram,oam");
  unsigned flags=0, drops=0, outcomes[3]={0}; unsigned long long steps_total=0;
  const uint8 types[]={8,10,12,0x13,0x45,0x58,0x9b,0xbe};
  for(unsigned k=0;k<16;k++)for(unsigned ti=0;ti<sizeof(types);ti++)for(unsigned f=0;f<256;f++) {
    Clear(sn);player_is_indoors=f&1;ZeldaSetMainModule(player_is_indoors?7:9);
    sprite_type[k]=types[ti];SpritePrep_LoadProperties(k);sprite_state[k]=6;
    sprite_flags5[k]=(f&0xf0)|(f&15); sprite_die_action[k]=0; sprite_N[k]=(f&2)?0xff:(f>>2)&15;
    sprite_defl_bits[k]=(f&4)?1:0; dungeon_room_index2=(f*17)&255;
    sprite_where_in_room[dungeon_room_index2]=0x4200; sprite_G[0]=f;
    g_ram[0x1e16]=(f&8)?0x81:1; item_drop_luck=(f>>4)&3; luck_kill_counter=f;
    prizes_arr1[1]=f; num_sprites_killed=f; byte_7E0FA1=f*19;
    sram_progress_indicator=2;overworld_area_index=0x18;
    seed=f*73+k*13; samples=ref_samples=0; Sprite_SetX(k, 0x12f0+f); sprite_z[k]=f;
    memcpy(ref_ram,g_ram,sizeof(ref_ram));unsigned minsp;
    unsigned steps=RunReturn(sn,0x86,0xeb5d,false,0x30,k,0,&minsp);
    Sprite_DoTheDeath(k);
    flags+=sprite_where_in_room[dungeon_room_index2]!=0x4200;
    assert(samples==ref_samples);
    if(f&15) {assert(samples==1 && sprite_state[k]==9 && sprite_type[k]>=0xd9 && sprite_type[k]<=0xdb); drops++; outcomes[sprite_type[k]-0xd9]++;}
    else {assert(!samples && !sprite_state[k]);}
    assert(num_sprites_killed==(uint8)(f+1)); steps_total+=steps;
    if(!Compare(sn,ref_ram,minsp,week,k,f+ti*256,"event_prize_death",steps))return 1;
  }
  assert(flags);
  printf("event_prizes,%u,%u,%u,%u,%u,%llu\n",drops,outcomes[0],outcomes[1],outcomes[2],flags,steps_total);
  // A scheduled prize must not swallow an explicit progression key.
  unsigned keys=0; unsigned long long key_steps=0;
  for(unsigned k=0;k<16;k++)for(unsigned f=0;f<128;f++) {
    Clear(sn); player_is_indoors=1; main_module_index=3; sprite_type[k]=0x83;
    SpritePrep_LoadProperties(k); sprite_state[k]=6; sprite_die_action[k]=1;
    sprite_flags5[k]=(sprite_flags5[k]&0xf0)|(f&15); sprite_N[k]=f&15;
    sprite_z[k]=f&15; byte_7E0B9B=f&1; Sprite_SetX(k,0x1280+(f&4?127:0));
    Sprite_SetY(k,0x1240); dungeon_room_index=dungeon_room_index2=0x51;
    g_ram[0x1e16]=1; item_drop_luck=(f>>4)&3; samples=ref_samples=0;
    memcpy(ref_ram,g_ram,sizeof(ref_ram)); unsigned minsp;
    unsigned n=RunReturn(sn,0x86,0xeb5d,false,0x30,k,0,&minsp);
    Sprite_DoTheDeath(k); assert(!samples && !ref_samples && sprite_type[k]==0xe4 && sprite_state[k]==9);
    if(!Compare(sn,ref_ram,minsp,week,k,f,"event_explicit_key",n))return 1;
    keys++;key_steps+=n;
  }
  printf("event_keys,%u,%llu\n",keys,key_steps);
  // Derive the actual episode's minute masks and delay operands from its
  // original scheduler. Two pre-existing enemies let the event and its
  // expiry affect separate deaths without reinitializing either side.
  unsigned root=WORD(rom[0xaad]), update=WORD(rom[0xaba]);
  const uint8 *bank=rom+12*32768-0x8000;
  unsigned mask_ptr=WORD(bank[WORD(bank[root+7])+2*(week-1)]);
  unsigned delay_ptr=WORD(bank[WORD(bank[root+12])+2*(week-1)]);
  AstEventTables tables;
  assert(AstBroadcast_ExtractEventTables(rom,os,&tables));
  AstEventContext event={&tables,g_zenv.sram,0x4000,NULL};
  unsigned chains=0, checks=0, expired_deaths=0, pickups=0, pickup_ticks=0;
  unsigned long long scheduler_steps=0;
  for(unsigned start=1;start<59;start++) {
    if(!(WORD(bank[mask_ptr+2*start])&16) || (WORD(bank[mask_ptr+2*(start-1)])&16)) continue;
    unsigned end=start+1;
    while(end<60 && (WORD(bank[mask_ptr+2*end])&16)) end++;
    assert(end<60);
    for(unsigned f=0;f<16;f++) {
      Clear(sn); player_is_indoors=1; main_module_index=3; g_ram[0x2b2]=(week-1)*2;
      g_ram[0x5d]=1; WORD(g_ram[0xf2db])=0xffff; g_ram[0xf36e]=40; g_ram[0xf36f]=24;
      for(unsigned k=0;k<2;k++) {sprite_type[k]=8;SpritePrep_LoadProperties(k);sprite_state[k]=6;sprite_flags5[k]=4;sprite_die_action[k]=0;}
      for(unsigned k=0;k<7;k++) prizes_arr1[k]=f&7;
      Sprite_SetX(0,0x1280); Sprite_SetY(0,0x1240);
      Sprite_SetX(1,0x1380); Sprite_SetY(1,0x1240);
      BG2HOFS_copy2=BG2VOFS_copy2=0x1200;
      link_x_coord=0x1280; link_y_coord=0x1240;
      sprcoll_x_base=sprcoll_y_base=0x1200; sprcoll_x_size=sprcoll_y_size=0x200;
      memset(g_ram+0x800,0xf0,0x200);
      seed=f*17; byte_7E0FA1=f*13; samples=ref_samples=0;
      memcpy(ref_ram,g_ram,sizeof(ref_ram)); unsigned lowest=0x1ff;
      // Accelerated minute edges: one activation/update at each boundary.
      // No claim about intervening gameplay or wall-clock duration.
      for(unsigned stage=0;stage<3;stage++) {
        unsigned minute=(unsigned[]){start-1,start,end}[stage];
        g_ram[0x1ffff]=minute; ref_ram[0x1ffff]=minute;
        unsigned minsp;
        unsigned n=RunReturn(sn,0x8c,root,true,0x04,0,0,&minsp); if(minsp<lowest)lowest=minsp;
        assert(AstBroadcast_ActivateEvents(g_ram,WORD(bank[mask_ptr+2*minute]),WORD(bank[delay_ptr+2*minute]),AstBroadcast_NativeEvent,&event));
        if(!Compare(sn,ref_ram,lowest,week,f,minute,"schedule_activate",n))return 1; scheduler_steps+=n; checks++;
        n=RunReturn(sn,0x8c,update,true,0x04,0,0,&minsp); if(minsp<lowest)lowest=minsp;
        assert(AstBroadcast_UpdateEvents(g_ram,AstBroadcast_NativeEvent,&event));
        if(!Compare(sn,ref_ram,lowest,week,f,minute,"schedule_update",n))return 1; scheduler_steps+=n; checks++;
        assert(!!g_ram[0x1e16]==(stage==1));
        if(stage==1 || (stage==2 && main_module_index==3)) {
          unsigned k=stage-1, old=prizes_arr1[3], before=samples;
          n=RunReturn(sn,0x86,0xeb5d,false,0x30,k,0,&minsp); if(minsp<lowest)lowest=minsp;
          Sprite_DoTheDeath(k);
          assert(samples==ref_samples && samples==before+1 && sprite_state[k]==9);
          if(stage==1) assert(prizes_arr1[3]==old && sprite_type[k]>=0xd9 && sprite_type[k]<=0xdb);
          else {assert(prizes_arr1[3]==((old+1)&7) && sprite_type[k]>=0xdc && sprite_type[k]<=0xde); expired_deaths++;}
          if(!Compare(sn,ref_ram,lowest,week,f,minute,"schedule_death",n))return 1; scheduler_steps+=n;checks++;
          if(stage==1) {
            // Advance the dropped actor through the original timer/physics
            // path with a stationary player, no artificial pickup or reseed.
            unsigned item=sprite_type[0];
            unsigned amount=(unsigned[]){1,5,20}[item-0xd9];
            unsigned before_rupees=WORD(g_ram[0xf360]);
            for(unsigned tick=0;tick<120 && sprite_state[0];tick++) {
              frame_counter++; ref_ram[0x1a]++;
              Oam_ResetRegionBases(); const uint16 bases[]={0x30,0x1d0,0,0x30,0x120,0x140};
              memcpy(ref_ram+0xfe0,bases,sizeof bases);
              cur_object_index=ref_ram[0xfa0]=0;
              n=RunReturn(sn,0x86,0x84fc,false,0x30,0,0,&minsp); if(minsp<lowest)lowest=minsp;
              Sprite_ExecuteSingle(0);
              if(!Compare(sn,ref_ram,lowest,week,f,tick,"schedule_pickup",n))return 1;
              scheduler_steps+=n; checks++; pickup_ticks++;
            }
            assert(!sprite_state[0] && WORD(g_ram[0xf360])==before_rupees+amount);
            pickups++;
          }
        }
      }
      chains++;
    }
  }
  printf("event_schedule,%u,%u,%u,%u,%u,%llu\n",chains,checks,expired_deaths,pickups,pickup_ticks,scheduler_steps);
  Sprite_SetAstCounterSource(NULL,NULL); snes_free(sn); free(rom); free(assets);
  return 0;
}
