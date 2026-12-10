// Original SPC scratch-word and feedback parity. These words are live data
// when the original SFX reader aliases direct page; no physical timing claim.
#include "src/spc_player.c"
#include "snes/apu.h"

static uint8 rom[0x100000];
static AstStartupSpcBank bank;
static Apu *apu;
static SpcPlayer *native;
static DspRegWriteHistory hist;
static unsigned instructions, compares;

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
  apu->spc->pc = 0x0800;
  unsigned n = 0;
  while (apu->spc->pc != 0x0873 && n++ < 100000) spc_runOpcode(apu->spc);
  assert(apu->spc->pc == 0x0873);
  instructions += n;
}

// Execute the original 7-instruction feedback sequence at the end of the
// driver loop. Inject identical input state, never copy a computed result.
static void CheckRng(void) {
  for (unsigned seed = 0; seed < 65536; ++seed) {
    WORD(apu->ram[0x18]) = native->lfsr_value = seed;
    apu->spc->pc = 0x0868;
    unsigned n = 0;
    while (apu->spc->pc != 0x0873 && n++ < 16) spc_runOpcode(apu->spc);
    assert(apu->spc->pc == 0x0873);
    hist.count = 0;
    Spc_Loop_Part1(native);
    assert(WORD(apu->ram[0x18]) == native->lfsr_value);
    compares++;
  }
}

static void CheckContinuous(void) {
  assert(native->lfsr_value == WORD(apu->ram[0x18]));
  for (unsigned i = 0; i < 8192; ++i) {
    unsigned ticks = 1 + (i % 15);
    apu->timer[0].counter = ticks;
    apu->hist.count = hist.count = 0;
    unsigned n = 0;
    do { spc_runOpcode(apu->spc); n++; } while (apu->spc->pc != 0x0873 && n < 100000);
    assert(apu->spc->pc == 0x0873);
    Spc_Loop_Part2(native, ticks);
    Spc_Loop_Part1(native);
    assert(WORD(apu->ram[0x18]) == native->lfsr_value);
    assert(apu->hist.count == hist.count);
    assert(!memcmp(apu->hist.addr, hist.addr, hist.count));
    assert(!memcmp(apu->hist.val, hist.val, hist.count));
    if (i % 127 == 0) {
      // Exercise the existing RAM serialization contract, not a new format.
      SpcPlayer_CopyVariablesToRam(native);
      native->lfsr_value ^= 0xffff;
      SpcPlayer_CopyVariablesFromRam(native);
      assert(WORD(apu->ram[0x18]) == native->lfsr_value);
    }
    compares++;
  }
}

static void CheckPitch(void) {
  for (unsigned note = 0; note < 128; ++note)
    for (unsigned frac = 0; frac < 256; ++frac)
      for (unsigned mask = 0; mask < 2; ++mask) {
        unsigned voice = (note + frac) & 7;
        uint16 pitch = note * 256 + frac;
        uint16 instrument = (uint16)(note * 977 + frac * 257);
        native->cur_chan_bit = apu->ram[0x47] = 1 << voice;
        native->is_chan_on = apu->ram[0x1a] = mask ? 1 << voice : 0;
        WORD(apu->ram[0x220 + voice * 2]) = native->channel[voice].instrument_pitch_base = instrument;
        WORD(apu->ram[0x10]) = pitch;
        apu->spc->pc = 0x096f;
        apu->spc->x = voice * 2;
        apu->spc->sp = 0xcd;
        apu->ram[0x1ce] = 0x73;
        apu->ram[0x1cf] = 0x08;
        apu->hist.count = hist.count = 0;
        unsigned n = 0;
        while (apu->spc->pc != 0x0873 && n++ < 3000) spc_runOpcode(apu->spc);
        assert(apu->spc->pc == 0x0873);
        WritePitch(native, &native->channel[voice], pitch);
        if (WORD(apu->ram[0x10]) != native->temp_accum || WORD(apu->ram[0x14]) != native->addr0 || WORD(apu->ram[0x16]) != native->addr1) {
          fprintf(stderr, "pitch %04x instrument %04x mask %u scratch: %04x/%04x %04x/%04x %04x/%04x\n", pitch, instrument, mask, WORD(apu->ram[0x10]), native->temp_accum, WORD(apu->ram[0x14]), native->addr0, WORD(apu->ram[0x16]), native->addr1);
          abort();
        }
        assert(apu->hist.count == hist.count);
        assert(!memcmp(apu->hist.addr, hist.addr, hist.count));
        assert(!memcmp(apu->hist.val, hist.val, hist.count));
        compares++;
      }
}

int main(int argc, char **argv) {
  assert(argc == 2);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF);
  fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
  apu = apu_init();
  native = SpcPlayer_Create();
  native->reg_write_history = &hist;
  Init();
  CheckRng();
  printf("rng transitions=%u\n", compares);
  Init();
  CheckPitch();
  printf("scratch comparisons=%u\n", compares);
  Init();
  CheckContinuous();
  printf("total comparisons=%u\n", compares);
  assert(compares == 139264);
  SpcPlayer_Initialize(native);
  assert(!native->original_ast);
  native->lfsr_value = 0x1234;
  native->temp_accum = 0x2345;
  native->addr0 = 0x3456;
  native->addr1 = 0x4567;
  WritePitch(native, &native->channel[0], 0x3000);
  Spc_Loop_Part1(native);
  assert(native->lfsr_value == 0x1234 && native->temp_accum == 0x2345 &&
         native->addr0 == 0x3456 && native->addr1 == 0x4567);
  apu_free(apu);
  dsp_free(native->dsp);
  free(native);
  return 0;
}
