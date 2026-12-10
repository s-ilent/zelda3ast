// Original driver command timing, independent reference opcode execution.
#define main original_pcm_probe_main
#include "original_spc_pcm_probe.c"
#undef main
#include "src/ast_spc_command_timing.h"

static unsigned cases, writes, port1_cases, scan_cases, port23_cases, chained_cases, reuse_cases;
static void Check(unsigned entry, AstSpcCommandTiming t, void (*fn)(SpcPlayer *)) {
  apu->spc->pc = entry;
  apu->spc->sp = 0xcd;
  apu->ram[0x1ce] = 0x73;
  apu->ram[0x1cf] = 8;
  hist.count = apu->hist.count = 0;
  unsigned cycles = 0;
  do {
    unsigned n = apu->hist.count, pc = apu->spc->pc;
    unsigned cost = spc_runOpcode(apu->spc);
    if (apu->hist.count != n && (n >= t.count || t.writes[n] != cycles)) {
      fprintf(stderr, "case %u entry %04x write %u at %u predicted %u PC %04x\n", cases, entry, n, cycles, n < t.count ? t.writes[n] : 0, pc); abort();
    }
    assert(apu->hist.count <= n+1);
    cycles += cost;
    assert(cycles < 100000);
  } while (apu->spc->pc != 0x0873);
  if (cycles != t.cycles || apu->hist.count != t.count) {
    fprintf(stderr,"case %u entry %04x cycles %u predicted %u writes %u predicted %u\n",cases,entry,cycles,t.cycles,apu->hist.count,t.count);abort();
  }
  fn(native);
  assert(hist.count == t.count);
  assert(!memcmp(apu->hist.addr, hist.addr, hist.count));
  assert(!memcmp(apu->hist.val, hist.val, hist.count));
  assert(!memcmp(apu->dsp->ram, native->dsp->ram, 128));
  SpcPlayer_CopyVariablesToRam(native);
  static const unsigned addresses[] = {1,2,3,5,0x1a,0x4a,0x3cb,0x3cd,0x3cf,0x3e3,0x3e4,0x3e5};
  for (unsigned i=0;i<countof(addresses);i++) assert(apu->ram[addresses[i]] == native->ram[addresses[i]]);
  for (unsigned a=0x3a0;a<0x3b0;a++) assert(apu->ram[a] == native->ram[a]);
  cases++; writes+=t.count;
}

static void Port1(void) {
  for (unsigned cmd=0;cmd<256;cmd++) {
    for (unsigned mask=0;mask<256;mask+=64) {
      Init();
      apu->ram[1]=native->new_value_from_snes[1]=cmd;
      apu->ram[0x1a]=native->is_chan_on=mask;
      apu->ram[0x3cf]=native->port1_active=mask;
      Check(0x1370,AstSpcTiming_Port1Command(native),Port1_HandleCmd);
      port1_cases++;
    }
  }
  for (unsigned mask=0;mask<256;mask+=64)
  for (unsigned counter=0;counter<256;counter++) {
    Init();
    apu->ram[0x3e4]=native->port1_counter=counter;
    apu->ram[0x3cf]=native->port1_active=mask;
    apu->ram[0x1a]=native->is_chan_on=mask;
    AstSpcCommandTiming t;
    if (mask && counter != 1) { assert(!AstSpcTiming_Port1IdleScan(native,&t)); continue; }
    assert(AstSpcTiming_Port1IdleScan(native,&t));
    Check(0x144c,t,Port1_StartNewSound);
    scan_cases++;
  }
}

static void Port23(void) {
  for (unsigned port=2;port<=3;port++) for(unsigned cmd=0;cmd<256;cmd++)
    for(unsigned mask=0;mask<256;mask++) {
      Init();
      apu->ram[port]=native->new_value_from_snes[port]=cmd;
      apu->ram[0x1a]=native->is_chan_on=mask;
      uint8 owned = mask & ((cmd & 1) ? 0x55 : 0xaa);
      if (port==2) apu->ram[0x3cb]=native->port2_active=owned;
      else apu->ram[0x3cd]=native->port3_active=owned;
      apu->ram[4]=native->port_to_snes[0]=(cmd & 2)?16:0;
      apu->ram[0x4a]=native->reg_EON=(cmd & 4)?255:mask;
      apu->ram[0x3e3]=native->sfx_channels_echo_mask2=(cmd & 8)?0x55:0xaa;
      for(unsigned i=0;i<8;i++) {
        apu->ram[0x3a0+i*2]=native->channel[i].sfx_which_sound= (mask & (1u<<i)) && (i & 1) ? (cmd & 63) : ((cmd+1)&63);
        apu->ram[0x3d0+i*2]=native->channel[i].sfx_pan=cmd & 192;
      }
      AstSpcCommandTiming t;
      assert(AstSpcTiming_PortCommand(native,port,&t));
      Check(port==2?0x13ba:0x13c1,t,port==2?Port2_HandleCmd:Port3_HandleCmd);
      unsigned kof=0;
      for (unsigned i=0;i<hist.count;i++) if (hist.addr[i]==KOF) {
        kof++;
        if (owned & hist.val[i]) reuse_cases++;
      }
      chained_cases += kof > 1;
      port23_cases++;
    }
}
// Continuous native/reference playback: independently choose the dispatch
// from native accumulators, compare command-body offsets at the actual call
// boundaries, and verify the complete loop's DSP trace.
static unsigned live_loops, live_commands, live_idle_scans, live_writes;
static void RunTo(unsigned pc) {
  unsigned n = 0;
  while (apu->spc->pc != pc) { spc_runOpcode(apu->spc); assert(++n < 100000); }
}
static void LiveCall(unsigned call, AstSpcCommandTiming plan, void (*fn)(SpcPlayer *)) {
  RunTo(call);
  spc_runOpcode(apu->spc);
  unsigned cycles = 0, start = apu->hist.count;
  do {
    unsigned n = apu->hist.count;
    unsigned cost = spc_runOpcode(apu->spc);
    if (apu->hist.count != n) {
      assert(apu->hist.count == n + 1 && n-start < plan.count);
      assert(cycles == plan.writes[n-start]);
    }
    cycles += cost;
    assert(cycles < 100000);
  } while (apu->spc->pc != call + 3);
  assert(cycles == plan.cycles && apu->hist.count - start == plan.count);
  fn(native);
  live_writes += plan.count;
}
static void LiveLoop(unsigned ticks) {
  assert(apu->spc->pc == 0x0873);
  apu->timer[0].counter = ticks;
  apu->hist.count = hist.count = 0;
  int t = native->sfx_timer_accum + (uint8)(ticks * 0x38);
  native->sfx_timer_accum = t;
  if (t >= 256) {
    native->cur_chan_bit = 0;
    AstSpcCommandTiming plan;
    if (AstSpcTiming_Port1IdleScan(native, &plan)) {
      LiveCall(0x0886, plan, Port1_StartNewSound); live_idle_scans++;
    } else Port1_StartNewSound(native);
    LiveCall(0x0889, AstSpcTiming_Port1Command(native), Port1_HandleCmd);
    ReadPortFromSnes(native, 1);
    Port2_StartNewSound(native);
    assert(AstSpcTiming_PortCommand(native, 2, &plan));
    LiveCall(0x0894, plan, Port2_HandleCmd);
    ReadPortFromSnes(native, 2);
    Port3_StartNewSound(native);
    assert(AstSpcTiming_PortCommand(native, 3, &plan));
    LiveCall(0x089f, plan, Port3_HandleCmd);
    ReadPortFromSnes(native, 3);
    if (native->echo_stored_time != native->echo_parameter_EDL && !(++native->echo_fract_incr & 1))
      native->echo_stored_time++;
    live_commands += 3;
  } else spc_runOpcode(apu->spc); // leave the read boundary before RunTo
  t = native->main_tempo_accum + (uint8)(ticks * HIBYTE(native->tempo));
  native->main_tempo_accum = t;
  if (t >= 256) {
    Port0_HandleMusic(native); ReadPortFromSnes(native, 0);
  } else if (native->port_to_snes[0]) {
    for (unsigned i = 0; i < 8; ++i) {
      native->cur_chan_bit = 1u << i;
      if (HIBYTE(native->channel[i].pattern_order_ptr_for_chan)) HandlePanAndSweep(native, &native->channel[i]);
    }
    native->cur_chan_bit = 0;
  }
  RunTo(0x0873);
  Spc_Loop_Part1(native);
  assert(apu->hist.count == hist.count && hist.count < 256);
  assert(!memcmp(apu->hist.addr, hist.addr, hist.count));
  assert(!memcmp(apu->hist.val, hist.val, hist.count));
  assert(!memcmp(apu->dsp->ram, native->dsp->ram, 128));
  live_loops++;
}

int main(int argc,char **argv) {
  assert(argc==2);
  FILE *f=fopen(argv[1],"rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom&&fgetc(f)==EOF);fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom,sizeof rom,&bank));
  apu=apu_init();native=SpcPlayer_Create();native->reg_write_history=&hist;
  Port1();Port23();
  assert(cases == 132355 && port23_cases == 131072);
  assert(SpcPlayer_ExtractAstDungeonBank(rom, sizeof(rom), &dungeon));
  for (bank_kind=0;bank_kind<2;bank_kind++) for (song=1;song<=27;song++) for (variant=0;variant<2;variant++) {
    if (bank_kind ? (song <16 && song !=11) : song>15) continue;
    Init();
    for (unsigned frame=0;frame<64;frame++) {
      Input(frame);
      for (unsigned i=0;i<16;i++) LiveLoop(1);
    }
  }
  assert(live_loops == 57344 && live_commands && live_idle_scans);
  printf("live loops=%u commands=%u idle scans=%u writes=%u\n",live_loops,live_commands,live_idle_scans,live_writes);
  printf("command cases=%u writes=%u port1=%u idle_scan=%u port23=%u chained=%u reused=%u\n",cases,writes,port1_cases,scan_cases,port23_cases,chained_cases,reuse_cases);
  apu_free(apu);dsp_free(native->dsp);free(native);
}
