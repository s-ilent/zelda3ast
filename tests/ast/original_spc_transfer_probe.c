// Coupled original CPU/SPC reference; bounded bus cadence, not a physical frame.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "snes/apu.h"
#include "src/types.h"
#include "src/spc_player.h"
#include "src/zelda_rtl.h"
#include "src/audio.h"
#include <assert.h>

static uint8 ram[0x20000], rom[0x100000], before[0x10000], after[0x10000];
static Apu *apu;
static Snes dummy;
static SpcPlayer *native;
static DspRegWriteHistory native_history, ref_history;
static AstOverworldSpcBank bank;
static unsigned cadence, phase, instructions, writes, min_sp;
static unsigned locks, lock_depth;
ZeldaEnv g_zenv;
uint8 g_ram[0x20000];
bool ZeldaAstOriginalCampaign(void) { return true; }
void ZeldaApuLock(void) { assert(lock_depth == 0); lock_depth++; locks++; }
void ZeldaApuUnlock(void) { assert(lock_depth == 1); lock_depth--; }
static bool compare_transfer, entered, finished;
static unsigned echo_base, echo_size;

void HookedFunctionRts(int l) { (void)l; abort(); }
static void Tick(void) {
  // Explicitly selected, synthetic bus cadence. No wall/audio time claim.
  if (++phase != cadence) return;
  phase = 0;
  if (compare_transfer && !apu->cpuCyclesLeft) {
    if (!entered && apu->spc->pc == 0x0a01) {
      entered = true;
      // Initialize both sides at the SPC command handler boundary.
      memcpy(before, apu->ram, sizeof(before));
      memcpy(native->ram, before, sizeof(before));
      SpcPlayer_CopyVariablesFromRam(native);
      memcpy(native->input_ports, apu->inPorts, 4);
      *native->dsp = *apu->dsp;
      native->dsp->apu_ram = native->ram;
      echo_base = apu->dsp->echoBufferAdr;
      echo_size = 4 * apu->dsp->echoDelay;
      native_history.count = apu->hist.count = 0;
      ZeldaAstFinishOverworldSpc();
      SpcPlayer_CopyVariablesToRam(native);
    } else if (entered && !finished && apu->spc->pc == 0x08ca) {
      finished = true;
      memcpy(after, apu->ram, sizeof(after));
      ref_history = apu->hist;
    }
  }
  apu_cycle(apu);
}
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s; Tick(); unsigned b = a >> 16, o = a & 65535;
  if (b == 0x7e || b == 0x7f) return ram[a - 0x7e0000];
  if ((b & 127) < 0x40 && o < 0x2000) return ram[o];
  if ((b & 127) < 0x40 && o >= 0x2140 && o <= 0x2143) return apu->outPorts[o - 0x2140];
  size_t p = (b & 127) * 32768u + (o & 32767);
  assert(o >= 0x8000 && p < sizeof(rom)); return rom[p];
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s; Tick(); unsigned b = a >> 16, o = a & 65535;
  if (b == 0x7e || b == 0x7f) { ram[a - 0x7e0000] = v; return; }
  if ((b & 127) < 0x40 && o < 0x2000) { ram[o] = v; return; }
  assert((b & 127) < 0x40);
  if (o >= 0x2140 && o <= 0x2143) { writes++; apu->inPorts[o - 0x2140] = v; return; }
  assert(o == 0x4200 || o == 0x420c);
}
static void Run(unsigned b, unsigned pc) {
  Cpu c = {0}; c.mem = &dummy; c.k = c.db = b; c.pc = pc; c.mf = c.xf = true; c.i = true;
  c.sp = 0x1fd; ram[0x1fe] = 0xff; ram[0x1ff] = 0x7f;
  unsigned n = 0; min_sp = c.sp;
  while (!(c.k == b && c.pc == 0x8000) && n < 5000000) { cpu_runOpcode(&c); n++; if (c.sp < min_sp) min_sp = c.sp; }
  assert(n < 5000000 && c.sp == 0x1ff); instructions += n;
}
static void Wait(unsigned cycles) { for (unsigned i = 0; i < cycles; i++) Tick(); }
static void CheckTransfer(void) {
  assert(entered && finished);
  assert(ref_history.count == 3 && native_history.count == 3);
  assert(!memcmp(ref_history.addr, native_history.addr, 3));
  assert(!memcmp(ref_history.val, native_history.val, 3));
  unsigned diffs = 0;
  for (unsigned i = 0; i < sizeof(after); i++) {
    // Loader destination pointer, physical APU registers and active SPC stack.
    if (i == 0x14 || i == 0x15 || (i >= 0xf0 && i <= 0xff) || (i >= 0x1c0 && i <= 0x1ff)) continue;
    // The asynchronous DSP continues writing its echo ring during
    // the serial upload. The native upload is atomic, not timed PCM.
    if (((i - echo_base) & 0xffff) < echo_size) continue;
    if (after[i] != native->ram[i]) {
      if (diffs++ < 20) fprintf(stderr, "SPC difference at %04x: %02x %02x\n", i, after[i], native->ram[i]);
    }
  }
  assert(diffs == 0);
  assert(!memcmp(after + 0x36d0, bank.stream + 4, 45));
  // Song bank is not rewritten; any DSP echo overlap was handled above.
  assert(!memcmp(before + 0xd000, after + 0xd000, 0x2dae));
  assert(!memcmp(before + 0x800, after + 0x800, 4005));
  for (unsigned i = 0; i < 4; i++) assert(!native->input_ports[i]);
}
int main(int argc, char **argv) {
  assert(argc == 2); FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF); fclose(f);
  assert(SpcPlayer_ExtractAstOverworldBank(rom, sizeof(rom), &bank));
  assert(!SpcPlayer_ExtractAstOverworldBank(rom, sizeof(rom) - 1, &bank));
  assert(!SpcPlayer_ExtractAstOverworldBank(NULL, sizeof(rom), &bank));
  assert(!SpcPlayer_ExtractAstOverworldBank(rom, sizeof(rom), NULL));
  // Structural rejection without mutating the previously extracted stream.
  static const unsigned bad_offsets[] = {0x960, 0xd1efd, 0xd1eff, 0xd1f2e};
  AstOverworldSpcBank original_bank = bank;
  for (unsigned i = 0; i < sizeof(bad_offsets) / sizeof(*bad_offsets); i++) {
    rom[bad_offsets[i]] ^= 1;
    assert(!SpcPlayer_ExtractAstOverworldBank(rom, sizeof(rom), &bank));
    assert(!memcmp(&bank, &original_bank, sizeof(bank)));
    rom[bad_offsets[i]] ^= 1;
  }
  assert(ZeldaConfigureAstOverworldSpc(rom, sizeof(rom)));
  unsigned cases = 0, active = 0, skipped = 0;
  dummy.astReference = true;
  for (cadence = 1; cadence <= 3; cadence++) {
    for (unsigned fixture = 0; fixture < 4; fixture++) {
      phase = 0; compare_transfer = entered = finished = false;
      apu = apu_init(); apu_reset(apu);
      native = SpcPlayer_Create(); SpcPlayer_Initialize(native); native->reg_write_history = &native_history;
      g_zenv.player = native;
      memset(ram, 0, sizeof(ram));
      Run(0x80, 0x894d); // Actual original startup upload, boot IPL executing.
      Wait(100000 * cadence);
      assert(!apu->outPorts[0] && !apu->romReadable);
      if (fixture & 1) apu->inPorts[0] = 2;
      if (fixture & 2) apu->inPorts[1] = 1;
      Wait(180000 * cadence);
      // Verify zero-flag branch first, with no native audio writes.
      ram[0x136] = 0; memcpy(g_ram, ram, sizeof(g_ram));
      native_history.count = 0; writes = locks = 0;
      ZeldaAstFinishOverworldSpc(); Run(0x82, 0x852b);
      assert(!locks && !native_history.count && !writes);
      for (unsigned i = 0; i < sizeof(ram); i++)
        if (i < 0x1fe || i >= 0x200) assert(g_ram[i] == ram[i]);
      skipped++;
      ram[0x136] = fixture & 1 ? 255 : 1;
      memcpy(g_ram, ram, sizeof(g_ram));
      // Simulate queued old host commands; the synchronous original upload
      // clears the CPU-side ports. Test saved pending ports after parity.
      for (unsigned port = 0; port < 4; port++) zelda_apu_write(0x2140 + port, 0x20 + port);
      ZeldaPushApuState();
      writes = locks = 0; compare_transfer = true;
      Run(0x82, 0x852b);
      Wait(100000 * cadence);
      CheckTransfer();
      for (unsigned i = 0; i < sizeof(ram); i++)
        if (i <= min_sp || i >= 0x200) assert(g_ram[i] == ram[i]);
      assert(locks == 1 && lock_depth == 0);
      assert(!ram[0x136] && writes == 103 && !apu->outPorts[0]);
      if (fixture & 1) assert(before[4] == 2);
      if (fixture & 2) assert(before[0x3cf] != 0);
      if (before[4] || before[0x1a]) active++;
      ZeldaSaveMusicStateToRam_Locked();
      for (unsigned i = 0; i < 4; i++) assert(!native->ram[0x410 + i]);
      apu_free(apu); dsp_free(native->dsp); free(native); cases++;
    }
  }
  printf("transfers=%u active=%u skipped=%u cpu_instructions=%u\n", cases, active, skipped, instructions);
  return 0;
}
