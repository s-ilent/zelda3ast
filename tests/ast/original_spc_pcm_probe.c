// Compare PCM from the original sequencer and native player using the
// same 64-sample driver cadence. Also characterize free-running APU timing.
#include "src/spc_player.c"
#include "snes/apu.h"

static uint8 rom[0x100000];
static AstStartupSpcBank bank;
static Apu *apu;
static SpcPlayer *native;
static DspRegWriteHistory hist;
static unsigned instructions;
static unsigned song, bank_kind, variant;
static AstDungeonSpcBank dungeon;

static void Init(void) {
  apu_reset(apu);
  apu->romReadable = false;
  SpcPlayer_InitializeAst(native, &bank);
  SpcPlayer_CopyVariablesToRam(native);
  assert(native->original_ast);
  // Load original stream independently; no native state copied to reference.
  const uint8 *p = rom + 0xc8000;
  while (p[0] || p[1]) {
    unsigned len = p[0] | p[1] << 8, dest = p[2] | p[3] << 8;
    assert(dest + len <= 65536 && p + 4 + len <= rom + sizeof(rom));
    memcpy(apu->ram + dest, p + 4, len);
    p += 4 + len;
  }
  if (bank_kind) {
    // Explicit initial bank fixture; actual serial uploads tested separately.
    CopyUploadBlocks(native, dungeon.stream);
    p = rom + 0xd8000;
    while (p[0] || p[1]) {
      unsigned len=p[0] | p[1]<<8, dest=p[2] | p[3]<<8;
      assert(dest + len <= 65536 && p+4+len <= rom+sizeof(rom));
      memcpy(apu->ram+dest,p+4,len); p += 4+len;
    }
  }
  apu->spc->pc = 0x0800;
  unsigned n = 0;
  while (apu->spc->pc != 0x0873 && n++ < 100000) spc_runOpcode(apu->spc);
  assert(apu->spc->pc == 0x0873);
  instructions += n;
}


static void Input(unsigned frame) {
  if (!frame) apu->inPorts[0] = native->input_ports[0] = song;
  if (variant) {
    if (frame % 7 == 2) apu->inPorts[2] = native->input_ports[2] = 1 + (frame + song) % 63 | ((frame / 7) % 4 << 6);
    if (frame % 11 == 5) apu->inPorts[3] = native->input_ports[3] = 1 + (frame + song * 3) % 63 | ((frame / 11) % 4 << 6);
    if (frame % 13 == 6) apu->inPorts[1] = native->input_ports[1] = 1 + frame / 13 % 3;
    if (frame == 20) apu->inPorts[0] = native->input_ports[0] = 0xf2;
    if (frame == 30) apu->inPorts[0] = native->input_ports[0] = 0xf3;
  }
}
static unsigned ref_timer;
static void QuantizedReferenceFrame(void) {
  while (apu->dsp->sampleOffset < 534) {
    if (ref_timer == 64) {
      apu->timer[0].counter = 1;
      unsigned n = 0;
      do { spc_runOpcode(apu->spc); n++; } while (apu->spc->pc != 0x0873 && n < 100000);
      assert(n < 100000);
      instructions += n;
      ref_timer = 0;
    }
    dsp_cycle(apu->dsp);
    ref_timer++;
  }
}
static unsigned long long samples, audible, physical_samples, physical_diffs, physical_abs_error;
static unsigned first_diff, first_ref_sound, first_native_sound;
static unsigned long long timer_counts[16];
// Measure the workload that causes timer reads to batch. All timestamps come
// from the independently executing original SPC, not the native sequencer.
// apu_cycle executes an instruction's bus effects at its first modeled cycle;
// DSP-write offsets below are therefore emulator instruction-boundary times,
// not measurements of a physical SPC700 bus.
enum { kWorkSfx = 1, kWorkMusic = 2, kWorkPan = 4, kWorkKinds = 8 };
enum { kPhaseSfx, kPhaseMusic, kPhaseFlush, kPhases };
typedef struct WorkStats {
  unsigned long long loops, cycles, phase_cycles[kPhases], writes[kPhases];
  unsigned long long overruns, next_ticks[16], wait_cycles;
  unsigned min_cycles, max_cycles, max_wait, first_write, last_write;
} WorkStats;
static WorkStats workload[kWorkKinds];
static unsigned long long partial_loops;
typedef struct WorkLoop {
  bool active, prior_valid;
  unsigned kind, phase, start, phase_start, prior_kind, prior_end, first_tick;
  unsigned phase_cycles[kPhases], writes[kPhases], first_write, last_write;
} WorkLoop;

static void EndWorkPhase(WorkLoop *w, unsigned now) {
  w->phase_cycles[w->phase] += now - w->phase_start;
  w->phase_start = now;
}

static void FinishWork(WorkLoop *w, unsigned now) {
  assert(w->active && w->phase == kPhaseFlush);
  assert((w->kind & (kWorkMusic | kWorkPan)) != (kWorkMusic | kWorkPan));
  EndWorkPhase(w, now);
  unsigned elapsed = now - w->start;
  assert(w->first_write != UINT32_MAX); // every complete loop flushes DSP registers
  assert(elapsed && elapsed == w->phase_cycles[0] + w->phase_cycles[1] + w->phase_cycles[2]);
  WorkStats *s = &workload[w->kind];
  if (!s->loops || elapsed < s->min_cycles) s->min_cycles = elapsed;
  if (elapsed > s->max_cycles) s->max_cycles = elapsed;
  if (!s->loops || w->first_write < s->first_write)
    s->first_write = w->first_write;
  if (w->last_write > s->last_write) s->last_write = w->last_write;
  s->loops++; s->cycles += elapsed;
  // Timer 0 is programmed for 16 * 128 APU cycles = 64 DSP samples.
  assert(apu->timer[0].enabled && apu->timer[0].target == 16);
  s->overruns += elapsed >= 16 * 128;
  for (unsigned i = 0; i < kPhases; i++) {
    s->phase_cycles[i] += w->phase_cycles[i];
    s->writes[i] += w->writes[i];
  }
  w->active = false;
  w->prior_valid = true; w->prior_kind = w->kind; w->prior_end = now;
}

static bool BeforeWorkCycle(WorkLoop *w) {
  if (apu->cpuCyclesLeft) return false;
  unsigned pc = apu->spc->pc, now = apu->cycles;
  if (pc == 0x0873) {
    if (w->active) FinishWork(w, now);
    unsigned ticks = apu->timer[0].counter;
    if (ticks) {
      timer_counts[ticks]++;
      if (w->prior_valid) {
        WorkStats *s = &workload[w->prior_kind];
        unsigned wait = now - w->prior_end;
        // The read happens before this APU cycle's timer increment. Zero
        // polling reads between nonzero reads do not consume any ticks.
        unsigned elapsed = now - w->start;
        unsigned expected = elapsed <= w->first_tick ? 0 : 1 + (elapsed - 1 - w->first_tick) / 2048;
        assert(expected && expected < 16 && ticks == expected);
        s->next_ticks[ticks]++; s->wait_cycles += wait;
        if (wait > s->max_wait) s->max_wait = wait;
      }
      const Timer *timer = &apu->timer[0];
      assert(timer->enabled && timer->target == 16 && timer->divider < 16 && timer->cycles <= 128);
      unsigned first_tick = timer->cycles + (15 - timer->divider) * 128;
      *w = (WorkLoop){.active = true, .start = now, .phase_start = now,
                      .first_write = UINT32_MAX, .first_tick = first_tick};
    }
  }
  if (!w->active) return false;
  switch (pc) {
  case 0x0883: w->kind |= kWorkSfx; break; // carry in SFX accumulator
  case 0x08b7: // music accumulator entry, even if neither music branch runs
    assert(w->phase == kPhaseSfx);
    EndWorkPhase(w, now); w->phase = kPhaseMusic; break;
  case 0x08c2: w->kind |= kWorkMusic; break;
  case 0x08d1: w->kind |= kWorkPan; break;
  case 0x0844: // common DSP flush before returning to the timer wait
    assert(w->phase == kPhaseMusic);
    EndWorkPhase(w, now); w->phase = kPhaseFlush; break;
  }
  // Keep the diagnostic history from saturating. It is not emulated state.
  apu->hist.count = 0;
  return true;
}

static void AfterWorkCycle(WorkLoop *w, bool instruction) {
  if (!instruction || !apu->hist.count) return;
  assert(w->active);
  unsigned at = apu->cycles - 1 - w->start;
  if (w->first_write == UINT32_MAX) w->first_write = at;
  w->last_write = at;
  w->writes[w->phase] += apu->hist.count;
}

static void ReportWorkload(unsigned sequences) {
  unsigned long long completed = 0, started = 0, paired = 0;
  for (unsigned ticks = 1; ticks < 16; ticks++) started += timer_counts[ticks];
  for (unsigned kind = 0; kind < kWorkKinds; kind++) {
    WorkStats *s = &workload[kind];
    if (!s->loops) continue;
    assert(s->cycles == s->phase_cycles[0] + s->phase_cycles[1] + s->phase_cycles[2]);
    unsigned long long next = 0, multi = 0;
    for (unsigned ticks = 1; ticks < 16; ticks++) {
      next += s->next_ticks[ticks];
      if (ticks > 1) multi += s->next_ticks[ticks];
    }
    assert(next <= s->loops && s->overruns <= s->loops);
    completed += s->loops; paired += next;
    printf("workload flags=%u loops=%llu cycles_min=%u cycles_max=%u cycles_sum=%llu "
           "overruns=%llu paired=%llu next_multi=%llu wait_sum=%llu wait_max=%u "
           "sfx_cycles=%llu music_cycles=%llu flush_cycles=%llu "
           "sfx_writes=%llu music_writes=%llu flush_writes=%llu first_write_min=%u last_write_max=%u next_ticks=",
           kind,s->loops,s->min_cycles,s->max_cycles,s->cycles,s->overruns,next,multi,
           s->wait_cycles,s->max_wait,s->phase_cycles[0],s->phase_cycles[1],s->phase_cycles[2],
           s->writes[0],s->writes[1],s->writes[2],s->first_write,s->last_write);
    for (unsigned ticks = 1; ticks < 16; ticks++) if (s->next_ticks[ticks])
      printf("%u:%llu,",ticks,s->next_ticks[ticks]);
    puts("");
  }
  // Each sequence's final timer read has no following nonzero read.
  assert(started == completed + partial_loops && paired == started - sequences);
  printf("workload_summary started=%llu completed=%llu partial=%llu paired=%llu\n",
         started,completed,partial_loops,paired);
}
static void CheckFrame(bool quantized, unsigned frame) {
  for (unsigned i = 0; i < 1068; i++) {
    int a = apu->dsp->sampleBuffer[i], b = native->dsp->sampleBuffer[i];
    if (quantized) {
      if (a != b) {
        fprintf(stderr,"PCM differs bank=%u song=%u variant=%u frame=%u sample=%u: %d != %d\n",bank_kind,song,variant,frame,i,a,b);
        abort();
      }
      samples++;
      if (a) audible++;
    } else {
      unsigned at = frame * 1068 + i;
      if (a && first_ref_sound == UINT32_MAX) first_ref_sound = at;
      if (b && first_native_sound == UINT32_MAX) first_native_sound = at;
      if (a != b) { if (first_diff == UINT32_MAX) first_diff = at; physical_diffs++; }
      physical_abs_error += abs(a-b);
      physical_samples++;
    }
  }
  if (quantized) assert(!memcmp(apu->dsp->ram,native->dsp->ram,128));
  // Only reset the output-buffer cursor; preserve DSP and driver state.
  apu->dsp->sampleOffset = native->dsp->sampleOffset = 0;
}
int main(int argc, char **argv) {
  assert(argc == 2);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF);
  fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
  assert(SpcPlayer_ExtractAstDungeonBank(rom,sizeof(rom),&dungeon));
  apu = apu_init(); native = SpcPlayer_Create(); native->reg_write_history = &hist;
  unsigned sequences=0;
  for (bank_kind=0;bank_kind<2;bank_kind++) for (song=1;song<=27;song++) for (variant=0;variant<2;variant++) {
    if (bank_kind ? (song <16 && song !=11) : song>15) continue;
    Init(); ref_timer=0;
    for (unsigned frame=0;frame<64;frame++) {
      Input(frame);
      QuantizedReferenceFrame(); SpcPlayer_GenerateSamples(native);
      CheckFrame(true,frame);
    }
    sequences++;
  }
  printf("quantized sequences=%u samples=%llu nonzero=%llu instructions=%u\n",sequences,samples,audible,instructions);
  assert(samples==56ull*64*1068 && audible>0);
  // A separately clocked original APU executes SPC instructions and DSP
  // samples concurrently. This is a characterization, not a parity gate:
  // native deliberately batches writes at 64-sample boundaries.
  unsigned timing_sequences=0, audible_sequences=0, divergent_sequences=0;
  int onset_min=INT32_MAX,onset_max=INT32_MIN;
  for (bank_kind=0;bank_kind<2;bank_kind++) for (song=1;song<=27;song++) for (variant=0;variant<2;variant++) {
    if (bank_kind ? (song <16 && song !=11) : song>15) continue;
    Init();
    first_diff=first_ref_sound=first_native_sound=UINT32_MAX;
    WorkLoop work = {0};
    for(unsigned frame=0;frame<64;frame++) {
      Input(frame);
      while(apu->dsp->sampleOffset<534) {
        bool instruction = BeforeWorkCycle(&work);
        apu_cycle(apu);
        AfterWorkCycle(&work, instruction);
      }
      SpcPlayer_GenerateSamples(native); CheckFrame(false,frame);
    }
    partial_loops += work.active;
    timing_sequences++;
    if (first_diff!=UINT32_MAX) divergent_sequences++;
    if(first_ref_sound!=UINT32_MAX && first_native_sound!=UINT32_MAX) {
      int delta=(int)(first_ref_sound/2)-(int)(first_native_sound/2);
      if(delta<onset_min)onset_min=delta;
      if(delta>onset_max)onset_max=delta;
      audible_sequences++;
    }
  }
  printf("free_running sequences=%u audible_sequences=%u divergent_sequences=%u samples=%llu differing=%llu abs_error=%llu onset_min_frames=%d onset_max_frames=%d\n",timing_sequences,audible_sequences,divergent_sequences,physical_samples,physical_diffs,physical_abs_error,onset_min,onset_max);
  printf("timer_counts");
  for(unsigned i=1;i<16;i++)if(timer_counts[i])printf(" %u:%llu",i,timer_counts[i]);
  puts("");
  assert(physical_samples==56ull*64*1068 && audible_sequences>0);
  ReportWorkload(timing_sequences);
  apu_free(apu); dsp_free(native->dsp); free(native);
}
