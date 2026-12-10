// Independent original SPC routine timing; no physical bus-timing claim.
#define main original_pcm_probe_main
#include "original_spc_pcm_probe.c"
#undef main
#include "src/ast_spc_voice_timing.h"

static unsigned pitch_cases, volume_cases, pan_cases, live_pan_cases, live_loops;
static unsigned long long timed_writes;

static void CheckWrites(void) {
  assert(apu->hist.count == hist.count && hist.count < 256);
  assert(!memcmp(apu->hist.addr, hist.addr, hist.count));
  assert(!memcmp(apu->hist.val, hist.val, hist.count));
  assert(!memcmp(apu->dsp->ram, native->dsp->ram, 128));
}

static void StepRoutine(unsigned stop, AstSpcVoiceTiming plan) {
  unsigned cycles = 0, start = apu->hist.count;
  do {
    unsigned before = apu->hist.count;
    unsigned cost = spc_runOpcode(apu->spc);
    if (apu->hist.count != before) {
      unsigned n = before - start;
      assert(apu->hist.count == before + 1 && n < plan.count);
      assert(cycles == plan.writes[n]);
    }
    cycles += cost;
    assert(cycles < 20000);
  } while (apu->spc->pc != stop);
  assert(cycles == plan.cycles && apu->hist.count - start == plan.count);
  timed_writes += plan.count;
}

static void Direct(unsigned entry, unsigned voice, AstSpcVoiceTiming plan) {
  apu->spc->pc = entry;
  apu->spc->x = voice * 2;
  apu->spc->sp = 0xcd;
  apu->ram[0x1ce] = 0x73;
  apu->ram[0x1cf] = 0x08;
  apu->hist.count = hist.count = 0;
  StepRoutine(0x0873, plan);
}

static Channel *Voice(unsigned voice, bool masked) {
  native->cur_chan_bit = apu->ram[0x47] = 1 << voice;
  native->is_chan_on = apu->ram[0x1a] = (unsigned)masked << voice;
  return &native->channel[voice];
}

static void CheckPitchTiming(void) {
  Init();
  for (unsigned pitch = 0; pitch < 65536; ++pitch)
    for (unsigned mask = 0; mask < 2; ++mask) {
      unsigned voice = pitch & 7;
      Channel *c = Voice(voice, mask);
      WORD(apu->ram[0x220 + voice * 2]) = c->instrument_pitch_base = pitch * 31;
      WORD(apu->ram[0x10]) = pitch;
      Direct(0x096f, voice, AstSpcTiming_Pitch(pitch, mask));
      WritePitch(native, c, pitch);
      CheckWrites();
      pitch_cases++;
    }
}

static void CheckVolumeTiming(void) {
  Init();
  for (unsigned phase = 0; phase < 4; ++phase)
    for (unsigned mask = 0; mask < 2; ++mask)
      for (unsigned pan = 0; pan <= 20; ++pan)
        for (unsigned frac = 0; frac < 256; ++frac) {
          unsigned voice = frac & 7;
          Channel *c = Voice(voice, mask);
          c->pan_flag_with_phase_invert = apu->ram[0x351 + voice * 2] = phase << 6;
          c->final_volume = apu->ram[0x321 + voice * 2] = frac * 31;
          unsigned val = pan * 256 + frac;
          WORD(apu->ram[0x10]) = val;
          Direct(0x0f97, voice, AstSpcTiming_Volume(phase << 6, mask));
          WriteVolumeToDsp(native, c, val);
          CheckWrites();
          volume_cases++;
        }
}

static void CheckPanTiming(void) {
  Init();
  unsigned rng = 1;
  for (unsigned i = 0; i < 65536; ++i) {
    unsigned voice = i & 7;
    rng = rng * 1664525u + 1013904223u;
    unsigned m = rng >> 16;
    Channel *c = Voice(voice, m & 1);
    native->main_tempo_accum = apu->ram[0x51] = m >> 8;
    c->pan_num_ticks = (m >> 1) & 1;
    c->pitch_slide_length = (m >> 2) & 1;
    c->pitch_slide_delay_left = (m >> 3) & 1;
    c->vib_depth = (m & 16) ? (uint8_t)rng : 0;
    c->vibrato_delay_ticks = 0;
    c->vibrato_hold_count = (m >> 5) & 1;
    c->vibrato_rate = rng >> 8;
    c->vibrato_count = rng >> 24;
    c->pitch = 0x2000 + (rng & 0x1fff);
    c->pitch_add_per_tick = (int16_t)rng / 16;
    c->pan_value = 0x0a00;
    c->pan_add_per_tick = (int16_t)(rng >> 16) / 64;
    c->pan_flag_with_phase_invert = (m >> 6) << 6;
    c->final_volume = rng;
    c->instrument_pitch_base = rng >> 16;
    c->tremolo_depth = 0;
    // Explicit common fixture values, not outputs from either implementation.
    for (const MemMap *map = kChannel_Maps; map < kChannel_Maps + countof(kChannel_Maps); ++map)
      memcpy(apu->ram + (map->org_off & 0x7fff) + voice * 2,
             (const uint8_t *)c + map->off, map->org_off & 0x8000 ? 2 : 1);
    Direct(0x10d8, voice, AstSpcTiming_PanSweep(native, c));
    HandlePanAndSweep(native, c);
    CheckWrites();
    pan_cases++;
  }
}

static void LiveLoop(unsigned ticks) {
  assert(apu->spc->pc == 0x0873);
  apu->timer[0].counter = ticks;
  apu->hist.count = hist.count = 0;
  bool music_tick = Spc_Loop_AdvanceTimers(native, ticks);
  bool pan_scan = !music_tick && native->port_to_snes[0];
  unsigned n = 0, visited = 0;
  do {
    if (apu->spc->pc == 0x08da) {
      assert(pan_scan);
      // Execute the reference CALL; native derives the complete routine
      // schedule from its own state after the SFX/tempo accumulator phase.
      spc_runOpcode(apu->spc);
      assert(apu->spc->pc == 0x10d8);
      unsigned voice = apu->spc->x / 2;
      assert(voice < 8 && !(visited & (1 << voice)));
      visited |= 1 << voice;
      Channel *c = &native->channel[voice];
      assert(HIBYTE(c->pattern_order_ptr_for_chan));
      native->cur_chan_bit = 1 << voice;
      StepRoutine(0x08dd, AstSpcTiming_PanSweep(native, c));
      HandlePanAndSweep(native, c);
      live_pan_cases++;
    } else spc_runOpcode(apu->spc);
    assert(++n < 100000);
  } while (apu->spc->pc != 0x0873);
  if (music_tick) {
    Port0_HandleMusic(native);
    ReadPortFromSnes(native, 0);
  } else if (pan_scan) {
    unsigned expected = 0;
    for (unsigned i = 0; i < 8; ++i)
      if (HIBYTE(native->channel[i].pattern_order_ptr_for_chan)) expected |= 1 << i;
    assert(visited == expected);
    native->cur_chan_bit = 0;
  }
  Spc_Loop_Part1(native);
  CheckWrites();
  live_loops++;
}

int main(int argc, char **argv) {
  assert(argc == 2);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF);
  fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
  assert(SpcPlayer_ExtractAstDungeonBank(rom, sizeof(rom), &dungeon));
  apu = apu_init(); native = SpcPlayer_Create(); native->reg_write_history = &hist;
  CheckPitchTiming(); CheckVolumeTiming(); CheckPanTiming();
  assert(pitch_cases == 131072 && volume_cases == 43008 && pan_cases == 65536);
  for (bank_kind = 0; bank_kind < 2; ++bank_kind)
    for (song = 1; song <= 27; ++song)
      for (variant = 0; variant < 2; ++variant) {
        if (bank_kind ? (song < 16 && song != 11) : song > 15) continue;
        Init();
        for (unsigned frame = 0; frame < 64; ++frame) {
          Input(frame);
          for (unsigned i = 0; i < 16; ++i) LiveLoop(1);
        }
      }
  assert(live_loops == 57344 && live_pan_cases > 0);
  printf("pitch=%u volume=%u pan=%u live_loops=%u live_pan=%u timed_writes=%llu\n",
         pitch_cases, volume_cases, pan_cases, live_loops, live_pan_cases, timed_writes);
  apu_free(apu); dsp_free(native->dsp); free(native);
}
