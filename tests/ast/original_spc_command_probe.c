// White-box native timer-loop test; use the existing SPC driver as reference.
// Timer increments are injected explicitly; no PCM or physical timing claim.
#include "src/spc_player.c"
#include "snes/apu.h"

static uint8 rom[0x100000];
static AstStartupSpcBank bank;
static Apu *apu;
static SpcPlayer *native;
static DspRegWriteHistory hist;
static unsigned instructions, compares, dsp_writes, volume_writes;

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

static void CheckByte(unsigned a) {
  if (apu->ram[a] != native->ram[a]) {
    fprintf(stderr, "SPC RAM %04x: %02x != %02x, iteration %u\n", a, apu->ram[a], native->ram[a], compares);
    abort();
  }
}

static void Step(void) {
  apu->hist.count = hist.count = 0;
  apu->timer[0].counter = 1;
  unsigned n = 0;
  do { spc_runOpcode(apu->spc); n++; } while (apu->spc->pc != 0x0873 && n < 100000);
  assert(n < 100000);
  instructions += n;
  Spc_Loop_Part2(native, 1);
  Spc_Loop_Part1(native);
  SpcPlayer_CopyVariablesToRam(native);
  assert(apu->hist.count < 256 && hist.count < 256);
  if (apu->hist.count != hist.count || memcmp(apu->hist.addr, hist.addr, hist.count) ||
      memcmp(apu->hist.val, hist.val, hist.count)) {
    fprintf(stderr, "DSP trace differs at iteration %u: %u vs %u writes\n", compares, apu->hist.count, hist.count);
    abort();
  }
  // Explicit persistent command, timing, echo and SFX voice fields. This
  // is not a full RAM comparison; CPU scratch and unrelated music state
  // are outside this probe's scope.
  static const unsigned fields[] = {
    0,1,2,3,4,5,6,7,8,9,10,11,0x1a,0x43,0x47,0x51,
    0x3cb,0x3cd,0x3cf,0x45,0x46,0x48,0x49,0x4a,0x4b,0x4c,
    0x4d,0x4e,0x3c7,0x3cc,0x3ce,0x3e0,0x3e3,0x3e4,0x3e5,
  };
  for (unsigned i = 0; i < countof(fields); i++) CheckByte(fields[i]);
  for (unsigned a = 0x360; a < 0x3c0; a++) CheckByte(a);
  for (unsigned a = 0x3d0; a < 0x3e0; a += 2) CheckByte(a);
  assert(!memcmp(apu->dsp->ram, native->dsp->ram, 128));
  dsp_writes += hist.count;
  for (unsigned i = 0; i < hist.count; i++)
    if ((hist.addr[i] & 15) <= 1) volume_writes++;
  compares++;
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
  for (unsigned port = 2; port <= 3; port++) for (unsigned pan = 0; pan < 4; pan++)
    for (unsigned sound = 0; sound <= 63; sound++) {
      Init();
      apu->inPorts[port] = native->input_ports[port] = sound | pan << 6;
      for (unsigned i = 0; i < 128; i++) {
        Step();
        if (!sound) assert(!native->is_chan_on);
      }
    }
  for (unsigned pan = 0; pan < 4; pan++) for (unsigned sound = 1; sound <= 63; sound++) {
    Init();
    // Explicit common fixture: echo-enabled voices and a stale music mask.
    apu->ram[0x3c3] = native->echo_channels = 255;
    apu->ram[0x4a] = native->reg_EON = 255;
    apu->ram[0x47] = native->cur_chan_bit = 1u << (sound % 8);
    for (unsigned i = 0; i < 128; i++) {
      if (i % 16 == 0) {
        apu->inPorts[2] = native->input_ports[2] = ((sound + i/16 - 1) % 63 + 1) | (pan << 6);
        apu->inPorts[3] = native->input_ports[3] = ((sound + i/8 - 1) % 63 + 1) | ((3 - pan) << 6);
      }
      Step();
    }
  }
  assert(compares == 97792);
  // Port 1 can reuse a voice already owned by port 2 or 3. The original
  // shared SFX handler then tail-dispatches by the active owner rather
  // than the entering port, and removes one owner at sound completion.
  // Exercise independent command sequences without the unresolved
  // port-1 fade indexed-indirect path ($169f).
  unsigned before = compares;
  for (unsigned seed = 1; seed <= 64; seed++) {
    Init();
    unsigned rng = seed;
    for (unsigned i = 0; i < 1024; i++) {
      rng = rng * 1664525u + 1013904223u;
      if (i % 53 == 0) apu->inPorts[1] = native->input_ports[1] = 1 + ((rng >> 16) % 5);
      if (i % 31 == 7) apu->inPorts[2] = native->input_ports[2] = 1 + rng % 63;
      if (i % 41 == 9) apu->inPorts[3] = native->input_ports[3] = 1 + ((rng >> 8) % 63);
      Step();
    }
  }
  assert(compares - before == 65536);
  printf("overlapping owner iterations=%u\n", compares - before);
  SpcPlayer_CopyVariablesFromRam(native);
  assert(native->original_ast); // same-instance snapshot restore retains mode
  SpcPlayer_Initialize(native);
  assert(!native->original_ast); // normal reset retains original ALTTP policy
  apu_free(apu);
  dsp_free(native->dsp);
  free(native);
  printf("comparisons=%u instructions=%u dsp_writes=%u volume_writes=%u\n", compares, instructions, dsp_writes, volume_writes);
}
