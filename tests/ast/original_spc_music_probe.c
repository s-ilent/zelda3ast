// Original music and overlapping SFX: actual SPC700 sequencing against
// the shared native player, starting from independent driver resets.
// Timer increments are injected explicitly; no PCM or physical timing claim.
#include "src/spc_player.c"
#include "snes/apu.h"

static uint8 rom[0x100000];
static AstStartupSpcBank bank;
static Apu *apu;
static SpcPlayer *native;
static DspRegWriteHistory hist;
static unsigned instructions, compares, dsp_writes, volume_writes;
static unsigned song, tick, bank_kind, variant;
static bool batched;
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

static void CheckByte(unsigned a) {
  if (apu->ram[a] != native->ram[a]) {
    fprintf(stderr, "SPC RAM %04x: %02x != %02x, iteration %u song %u tick %u\n", a, apu->ram[a], native->ram[a], compares,song,tick);
    abort();
  }
}

static void Step(void) {
  apu->hist.count = hist.count = 0;
  unsigned ticks = batched ? 1 + (tick*7 + song*3 + variant) % 15 : 1;
  apu->timer[0].counter = ticks;
  unsigned n = 0;
  do { spc_runOpcode(apu->spc); n++; } while (apu->spc->pc != 0x0873 && n < 100000);
  assert(n < 100000);
  instructions += n;
  Spc_Loop_Part2(native, ticks);
  Spc_Loop_Part1(native);
  SpcPlayer_CopyVariablesToRam(native);
  assert(apu->hist.count < 256 && hist.count < 256);
  if (apu->hist.count != hist.count || memcmp(apu->hist.addr, hist.addr, hist.count) ||
      memcmp(apu->hist.val, hist.val, hist.count)) {
    fprintf(stderr, "DSP trace differs at iteration %u song %u tick %u: %u vs %u writes\n", compares,song,tick,apu->hist.count,hist.count);
    for(unsigned i=0;i<apu->hist.count||i<hist.count;i++) fprintf(stderr,"%u: %02x=%02x vs %02x=%02x\n",i,apu->hist.addr[i],apu->hist.val[i],hist.addr[i],hist.val[i]);
    for(int c=0;c<8;c++) fprintf(stderr,"ch%d pan %04x %04x add %04x %04x vol %02x %02x ticks %02x %02x\n",c,WORD(apu->ram[0x330+c*2]),native->channel[c].pan_value,WORD(apu->ram[0x340+c*2]),native->channel[c].pan_add_per_tick,apu->ram[0x321+c*2],native->channel[c].final_volume,apu->ram[0x91+c*2],native->channel[c].pan_num_ticks);
    abort();
  }
  // Explicit persistent command, timing, echo, and voice fields. This
  // is not a full RAM comparison; CPU scratch and unmapped state are
  // outside this probe's scope.
  static const unsigned fields[] = {
    0,1,2,3,4,5,6,7,8,9,10,11,0x1a,0x43,0x47,0x51,
    0x3cb,0x3cd,0x3cf,0x45,0x46,0x48,0x49,0x4a,0x4b,0x4c,
    0x4d,0x4e,0x3c7,0x3cc,0x3ce,0x3e0,0x3e3,0x3e4,0x3e5,
  };
  for (unsigned i = 0; i < countof(fields); i++) CheckByte(fields[i]);
  for (unsigned a = 0x360; a < 0x3c0; a++) CheckByte(a);
  for (unsigned a = 0x3d0; a < 0x3e0; a += 2) CheckByte(a);
  // Song order, tempo, volume, echo fade and per-voice sequencer fields.
  for (unsigned a = 0x40; a <= 0x42; a++) CheckByte(a);
  for (unsigned a = 0x50; a <= 0x6a; a++) CheckByte(a);
  CheckByte(0xc); CheckByte(0x1b); CheckByte(0x3ca); CheckByte(0x3e1);
  for (unsigned a = 0x30; a < 0x40; a++) CheckByte(a);
  for (unsigned a = 0x70; a < 0xd0; a++) CheckByte(a);
  for (unsigned a = 0x200; a < 0x250; a++) CheckByte(a);
  for (unsigned a = 0x280; a < 0x360; a++) CheckByte(a);
  assert(!memcmp(apu->dsp->ram, native->dsp->ram, 128));
  dsp_writes += hist.count;
  for (unsigned i = 0; i < hist.count; i++)
    if ((hist.addr[i] & 15) <= 1) volume_writes++;
  compares++;
}

int main(int argc, char **argv) {
  assert(argc == 2 || (argc == 3 && !strcmp(argv[2], "batched")));
  batched = argc == 3;
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF);
  fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
  apu = apu_init();
  native = SpcPlayer_Create();
  native->reg_write_history = &hist;
  assert(SpcPlayer_ExtractAstDungeonBank(rom,sizeof(rom),&dungeon));
  // All populated original song IDs in startup and dungeon banks.
  // Three independent fixtures: music alone, music with overlapping SFX,
  // and those SFX plus duck, unduck, fade and restart commands.
  for(bank_kind=0;bank_kind<2;bank_kind++) for(song=1;song<=27;song++) for(variant=0;variant<3;variant++) {
    if (bank_kind ? (song <16 && song !=11) : song>15) continue;
    Init();
    assert(WORD(apu->ram[0xd000 + 2*(song-1)]) != 0);
    apu->inPorts[0]=native->input_ports[0]=song;
    for(tick=0;tick<(batched ? 1024 : 4096);tick++) {
      if (variant) {
        if (tick%97==31) apu->inPorts[2]=native->input_ports[2]=1+((tick+song)%63)|((tick/97)%4<<6);
        if (tick%151==71) apu->inPorts[3]=native->input_ports[3]=1+((tick+song*3)%63)|((tick/151)%4<<6);
        if (tick%227==111) apu->inPorts[1]=native->input_ports[1]=1+(tick/227)%3;
      }
      if (variant==2) {
        if(tick==512) apu->inPorts[0]=native->input_ports[0]=0xf2;
        if(tick==1024) apu->inPorts[0]=native->input_ports[0]=0xf3;
        if(tick==1536) apu->inPorts[0]=native->input_ports[0]=0xf1;
        if(tick==3072) apu->inPorts[0]=native->input_ports[0]=song;
      }
      Step();
    }
  }
  assert(compares == (batched ? 86016 : 344064));
  SpcPlayer_CopyVariablesFromRam(native);
  assert(native->original_ast); // same-instance snapshot restore retains mode
  SpcPlayer_Initialize(native);
  assert(!native->original_ast); // normal reset retains original ALTTP policy
  apu_free(apu);
  dsp_free(native->dsp);
  free(native);
  printf("%s comparisons=%u instructions=%u dsp_writes=%u volume_writes=%u\n", batched ? "batched" : "single", compares, instructions, dsp_writes, volume_writes);
}
