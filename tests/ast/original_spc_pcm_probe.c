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
    for(unsigned frame=0;frame<64;frame++) {
      Input(frame);
      while(apu->dsp->sampleOffset<534) {
        if (!apu->cpuCyclesLeft && apu->spc->pc==0x0873 && apu->timer[0].counter)
          timer_counts[apu->timer[0].counter]++;
        apu_cycle(apu);
      }
      SpcPlayer_GenerateSamples(native); CheckFrame(false,frame);
    }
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
  apu_free(apu); dsp_free(native->dsp); free(native);
}
