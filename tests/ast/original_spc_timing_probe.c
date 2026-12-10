// Reuse original ROM initialization and deterministic command fixtures.
#define main original_pcm_probe_main
#include "original_spc_pcm_probe.c"
#undef main
#include "src/ast_spc_timing.h"

static unsigned long long footer_cases, footer_writes, prefix_cases, idle_cases, port_cases, sfx_dispatch_cases, music_dispatch_cases, pan_dispatch_cases;
static unsigned long long timer_pairs, multi_reads;
static unsigned max_body;

static void CheckTimerArithmetic(void) {
  // Independent event-by-event counter oracle, including exact edge,
  // overrun, counter wrap and a second wrap. No reference cycle inputs
  // are used to decide when the next read succeeds.
  static const unsigned bodies[] = {6, 32, 404, 2047, 2048, 2049, 2055, 4096,
      21118, 30720, 32767, 32768, 32769, 34816, 65536, 65543};
  for (unsigned phase = 0; phase < 2048; ++phase)
    for (unsigned j = 0; j < countof(bodies); ++j) {
      unsigned read = bodies[j], next_tick = phase, counter = 0;
      for (;;) {
        while (next_tick < read) { counter = (counter + 1) & 15; next_tick += 2048; }
        if (counter) break;
        read += 8;
      }
      AstSpcTimerRead predicted = AstSpcTiming_NextRead(phase, bodies[j]);
      assert(predicted.elapsed == read && predicted.count == counter && predicted.phase == next_tick - read);
    }
}

static void CheckFooter(void) {
  // The plan comes from native live state. The reference independently
  // executes the original footer and records DSP writes at opcode starts.
  AstSpcFooterTiming plan = AstSpcTiming_Footer(native->echo_stored_time, native->echo_parameter_EDL);
  assert(apu->spc->pc == 0x0844);
  hist.count = apu->hist.count = 0;
  unsigned cycles = 0;
  do {
    unsigned count = apu->hist.count;
    unsigned cost = spc_runOpcode(apu->spc);
    if (apu->hist.count != count) {
      assert(apu->hist.count == count + 1 && count < plan.count);
      assert(cycles == plan.writes[count]);
    }
    cycles += cost;
    assert(cycles < 500);
  } while (apu->spc->pc != 0x0873);
  Spc_Loop_Part1(native);
  assert(cycles == plan.cycles && hist.count == plan.count && apu->hist.count == plan.count);
  assert(!memcmp(hist.addr, apu->hist.addr, hist.count));
  assert(!memcmp(hist.val, apu->hist.val, hist.count));
  assert(!memcmp(native->dsp->ram, apu->dsp->ram, 128));
  assert(native->lfsr_value == WORD(apu->ram[0x18]));
  footer_cases++; footer_writes += hist.count;
}

static void ExhaustiveFooter(void) {
  Init();
  // Explicit identical inputs, not copied reference output. Vary live echo,
  // key masks and volume fields to check actual write values and timing.
  for (unsigned edl = 0; edl < 16; ++edl)
    for (unsigned stored = 0; stored < 256; ++stored) {
      apu->ram[0x4c] = native->echo_stored_time = stored;
      apu->ram[0x4d] = native->echo_parameter_EDL = edl;
      apu->ram[0x45] = native->key_ON = (stored * 31 + edl * 9) & 255;
      apu->ram[0x46] = native->key_OFF = (stored * 53 + edl * 7) & 255;
      apu->spc->pc = 0x0844;
      CheckFooter();
    }
}

static void ExhaustivePortRead(void) {
  Init();
  for (unsigned port = 0; port < 4; ++port)
    for (unsigned old = 0; old < 256; ++old)
      for (unsigned input = 0; input < 256; ++input) {
        apu->inPorts[port] = native->input_ports[port] = input;
        apu->ram[8 + port] = native->last_value_from_snes[port] = old;
        apu->ram[4 + port] = native->port_to_snes[port] = old ^ input;
        apu->spc->pc = 0x08e6;
        apu->spc->x = port;
        apu->spc->sp = 0xcd;
        apu->ram[0x1ce] = 0x73;
        apu->ram[0x1cf] = 0x08;
        unsigned cycles = 0;
        do { cycles += spc_runOpcode(apu->spc); assert(cycles < 100); }
        while (apu->spc->pc != 0x0873);
        ReadPortFromSnes(native, port);
        assert(cycles == AstSpcTiming_ReadPort(input));
        assert(apu->ram[port] == native->new_value_from_snes[port]);
        assert(apu->ram[8 + port] == native->last_value_from_snes[port]);
        assert(apu->outPorts[port] == native->port_to_snes[port]);
        port_cases++;
      }
}

static void NativeLoop(unsigned ticks) {
  unsigned sfx = AstSpcTiming_SfxPrefix(native->sfx_timer_accum, ticks);
  unsigned music = AstSpcTiming_MusicPrefix(native->main_tempo_accum, HIBYTE(native->tempo), ticks);
  assert(apu->spc->pc == 0x0873);
  hist.count = apu->hist.count = 0;
  apu->timer[0].counter = ticks;
  unsigned cycles = 0, music_at = 0, sfx_at = 0, tail_at = 0;
  unsigned body_cycles = 0, call_start = 0, return_pc = 0, pan_calls = 0;
  unsigned sfx_fixed = AstSpcTiming_SfxDispatch(native->echo_stored_time,
      native->echo_parameter_EDL, native->echo_fract_incr);
  unsigned port_costs = AstSpcTiming_ReadPort(native->input_ports[1]) +
      AstSpcTiming_ReadPort(native->input_ports[2]) + AstSpcTiming_ReadPort(native->input_ports[3]);
  bool have_music_at = false, have_sfx = false, have_music = false, idle = false;
  do {
    unsigned pc = apu->spc->pc;
    // Track only the top-level variable routine bodies. Their measured
    // costs are subtracted, never fed into the fixed-cost formulas.
    // The stable port-read bodies are modeled separately and verified here.
    bool call = pc == 0x0886 || pc == 0x0889 || pc == 0x088e ||
        pc == 0x0891 || pc == 0x0894 || pc == 0x0899 || pc == 0x089c ||
        pc == 0x089f || pc == 0x08a4 || pc == 0x08c2 || pc == 0x08c7 || pc == 0x08da;
    if (call && !return_pc) {
      return_pc = pc + 3;
      call_start = cycles + 8;
      if (pc == 0x08da) pan_calls++;
    }
    cycles += spc_runOpcode(apu->spc);
    pc = apu->spc->pc;
    if (return_pc && pc == return_pc) {
      unsigned body = cycles - call_start;
      if (pc == 0x0891 || pc == 0x089c || pc == 0x08a7 || pc == 0x08ca) {
        unsigned port = pc == 0x0891 ? 1 : pc == 0x089c ? 2 : pc == 0x08a7 ? 3 : 0;
        assert(body == AstSpcTiming_ReadPort(native->input_ports[port]));
      } else body_cycles += body;
      return_pc = 0;
    }
    if (pc == 0x0883) { assert(cycles == sfx && sfx == 32); have_sfx = true; sfx_at = cycles; }
    if (pc == 0x08b7) {
      assert(have_sfx == (sfx == 32));
      if (!have_sfx) assert(cycles == sfx);
      else {
        assert(cycles - sfx_at == sfx_fixed + port_costs + body_cycles);
        sfx_dispatch_cases++;
      }
      body_cycles = 0;
      music_at = cycles; have_music_at = true;
    }
    if (pc == 0x08c2 || pc == 0x08cd) {
      assert(have_music_at && cycles - music_at == music);
      have_music = pc == 0x08c2;
      assert(have_music == (music == 27));
      idle = !have_music && !native->port_to_snes[0];
      tail_at = cycles;
    }
    assert(cycles < 100000);
  } while (apu->spc->pc != 0x0844);
  assert(have_music_at && have_music == (music == 27) && !return_pc);
  if (idle) { assert(cycles - tail_at == kAstSpcIdleMusicTail); idle_cases++; }
  else if (have_music) {
    assert(cycles - tail_at == kAstSpcMusicDispatch + AstSpcTiming_ReadPort(native->input_ports[0]) + body_cycles);
    music_dispatch_cases++;
  } else {
    unsigned active = 0;
    for (unsigned i = 0; i < 8; ++i) active += HIBYTE(native->channel[i].pattern_order_ptr_for_chan) != 0;
    assert(active == pan_calls);
    assert(cycles - tail_at == AstSpcTiming_PanDispatch(active) + body_cycles);
    pan_dispatch_cases++;
  }
  Spc_Loop_Part2(native, ticks);
  assert(hist.count == apu->hist.count && hist.count < 256);
  assert(!memcmp(hist.addr, apu->hist.addr, hist.count));
  assert(!memcmp(hist.val, apu->hist.val, hist.count));
  CheckFooter();
  prefix_cases++;
}

static unsigned Phase(void) {
  Timer *t = &apu->timer[0];
  assert(t->target == 16 && t->enabled && t->divider < 16 && t->cycles < 128);
  return t->cycles + (15 - t->divider) * 128;
}

static void FreeRunning(void) {
  // Actual original APU execution. Use the measured body cost only at
  // the first return to the read instruction; predict subsequent waiting,
  // counter value and timer phase without observing the timer's outcome.
  Init();
  bool active = false, predicted = false;
  unsigned start = 0, phase = 0;
  AstSpcTimerRead next = {0};
  for (unsigned frame = 0; frame < 64; ++frame) {
    Input(frame);
    while (apu->dsp->sampleOffset < 534) {
      if (!apu->cpuCyclesLeft && apu->spc->pc == 0x0873) {
        if (active && !predicted) {
          unsigned body = apu->cycles - start;
          next = AstSpcTiming_NextRead(phase, body);
          if (body > max_body) max_body = body;
          predicted = true;
        }
        if (active) {
          uint64_t elapsed = apu->cycles - start;
          assert(elapsed <= next.elapsed);
          if (elapsed == next.elapsed) {
            assert(apu->timer[0].counter == next.count && Phase() == next.phase);
            timer_pairs++;
            multi_reads += next.count > 1;
          } else assert(!apu->timer[0].counter);
        }
        if (apu->timer[0].counter) {
          active = true; predicted = false; start = apu->cycles; phase = Phase();
        }
      }
      apu_cycle(apu);
    }
    apu->dsp->sampleOffset = 0;
  }
}

int main(int argc, char **argv) {
  assert(argc == 2);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF);
  fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
  assert(SpcPlayer_ExtractAstDungeonBank(rom, sizeof(rom), &dungeon));
  apu = apu_init(); native = SpcPlayer_Create(); native->reg_write_history = &hist;
  CheckTimerArithmetic();
  ExhaustiveFooter();
  ExhaustivePortRead();
  for (bank_kind = 0; bank_kind < 2; ++bank_kind)
    for (song = 1; song <= 27; ++song)
      for (variant = 0; variant < 2; ++variant) {
        if (bank_kind ? (song < 16 && song != 11) : song > 15) continue;
        Init();
        for (unsigned frame = 0; frame < 64; ++frame) {
          Input(frame);
          for (unsigned i = 0; i < 16; ++i) NativeLoop(1);
        }
        FreeRunning();
      }
  assert(prefix_cases == 56 * 64 * 16 && footer_cases == 4096 + prefix_cases);
  assert(timer_pairs && multi_reads && idle_cases && port_cases == 262144);
  printf("timer arithmetic=32768 timer_pairs=%llu multi_reads=%llu max_body=%u\n", timer_pairs, multi_reads, max_body);
  printf("footer_cases=%llu footer_writes=%llu prefix_cases=%llu idle_cases=%llu\n", footer_cases, footer_writes, prefix_cases, idle_cases);
  printf("stable port cases=%llu sfx_dispatch=%llu music_dispatch=%llu pan_dispatch=%llu\n", port_cases, sfx_dispatch_cases, music_dispatch_cases, pan_dispatch_cases);
  apu_free(apu); dsp_free(native->dsp); free(native);
}
