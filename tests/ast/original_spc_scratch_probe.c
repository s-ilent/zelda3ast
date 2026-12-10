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

// Original signed fixed-point divide $0ed1-$0eec rotates the sign
// into live $12. Verify the result and retained low seven bits.
static void CheckDivision(void) {
  unsigned before = compares;
  for (int a = -255; a <= 255; ++a)
    for (unsigned b = 1; b <= 255; ++b) {
      uint8 scratch = (uint8)(a * 73 + b * 19);
      apu->ram[0x12] = native->ttt = scratch;
      apu->spc->pc = 0x0ed1;
      apu->spc->a = (uint8)a;
      apu->spc->x = b;
      apu->spc->c = a >= 0;
      apu->spc->sp = 0xcd;
      apu->ram[0x1ce] = 0x73;
      apu->ram[0x1cf] = 0x08;
      unsigned n = 0;
      while (apu->spc->pc != 0x0873 && n++ < 64) spc_runOpcode(apu->spc);
      assert(apu->spc->pc == 0x0873);
      uint16 result = SpcDivHelper(native, a, b);
      assert(result == (apu->spc->a | apu->spc->y << 8));
      assert(apu->ram[0x12] == native->ttt);
      compares++;
    }
  printf("division scratch comparisons=%u\n", compares - before);
  assert(compares - before == 130305);
}

// Direct original stereo volume writer ($0f97 through RTS) leaves
// $10/$11 at the input pan and $12 at the voice register plus two.
static void CheckVolume(void) {
  unsigned before = compares;
  for (unsigned voice = 0; voice < 8; ++voice)
    for (unsigned pan = 0; pan <= 20; ++pan)
      for (unsigned frac = 0; frac < 256; ++frac) {
        unsigned volume = (pan << 8) | frac;
        uint8 level = (uint8)(pan * 17 + frac * 31);
        uint8 phase = (uint8)((frac & 3) << 6);
        Channel *c = &native->channel[voice];
        c->final_volume = apu->ram[0x321 + voice * 2] = level;
        c->pan_flag_with_phase_invert = apu->ram[0x351 + voice * 2] = phase;
        native->cur_chan_bit = native->is_chan_on = 0;
        WORD(apu->ram[0x10]) = volume;
        apu->ram[0x12] = native->ttt = 0xff;
        apu->spc->pc = 0x0f97;
        apu->spc->x = voice * 2;
        apu->spc->sp = 0xcd;
        apu->ram[0x1ce] = 0x73;
        apu->ram[0x1cf] = 0x08;
        apu->hist.count = hist.count = 0;
        unsigned n = 0;
        while (apu->spc->pc != 0x0873 && n++ < 256) spc_runOpcode(apu->spc);
        assert(apu->spc->pc == 0x0873);
        WriteVolumeToDsp(native, c, volume);
        assert(apu->ram[0x12] == native->ttt);
        assert(WORD(apu->ram[0x10]) == native->temp_accum);
        assert(apu->hist.count == hist.count);
        assert(!memcmp(apu->hist.addr, hist.addr, hist.count));
        assert(!memcmp(apu->hist.val, hist.val, hist.count));
        compares++;
      }
  printf("volume scratch comparisons=%u\n", compares - before);
  assert(compares - before == 43008);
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
  Init();
  CheckDivision();
  Init();
  CheckVolume();
  printf("total comparisons=%u\n", compares);
  assert(compares == 312577);
  SpcPlayer_Initialize(native);
  assert(!native->original_ast);
  native->lfsr_value = 0x1234;
  native->temp_accum = 0x2345;
  native->addr0 = 0x3456;
  native->addr1 = 0x4567;
  native->ttt = 0xa5;
  (void)SpcDivHelper(native, -37, 9);
  WriteVolumeToDsp(native, &native->channel[0], 0x0a00);
  assert(native->ttt == 0xa5);
  WritePitch(native, &native->channel[0], 0x3000);
  Spc_Loop_Part1(native);
  assert(native->lfsr_value == 0x1234 && native->temp_accum == 0x2345 &&
         native->addr0 == 0x3456 && native->addr1 == 0x4567);
  apu_free(apu);
  dsp_free(native->dsp);
  free(native);
  return 0;
}
