// Coupled original CPU/SPC reference; bounded bus cadence, not a physical frame.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "snes/apu.h"
#include "src/types.h"
#include "src/spc_player.h"
#include "src/zelda_rtl.h"
#include "src/audio.h"
#include <assert.h>

static uint8 ram[0x20000], rom[0x100000], after[0x10000];
static Apu *apu;
static Snes dummy;
static SpcPlayer *native;
static DspRegWriteHistory native_history, ref_history;
static AstStartupSpcBank bank, expected;
static uint8_t ref_dsp[0x80];
static unsigned cadence, phase, instructions, writes;
static unsigned locks, lock_depth;
ZeldaEnv g_zenv;
uint8 g_ram[0x20000];
bool ZeldaAstOriginalCampaign(void) { return true; }
void ZeldaApuLock(void) { assert(lock_depth == 0); lock_depth++; locks++; }
void ZeldaApuUnlock(void) { assert(lock_depth == 1); lock_depth--; }
static bool driver_entered, driver_ready;
void HookedFunctionRts(int l) { (void)l; abort(); }
static void Tick(void) {
  if (++phase != cadence) return;
  phase = 0;
  if (!apu->cpuCyclesLeft && !driver_ready) {
    if (!driver_entered && apu->spc->pc == 0x0800) { driver_entered = true; apu->hist.count = 0; }
    if (driver_entered && apu->spc->pc == 0x0873) { driver_ready = true; memcpy(after, apu->ram, sizeof(after)); ref_history = apu->hist; memcpy(ref_dsp, apu->dsp->ram, sizeof(ref_dsp)); }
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
  unsigned n = 0;
  while (!(c.k == b && c.pc == 0x8000) && n < 5000000) { cpu_runOpcode(&c); n++; }
  assert(n < 5000000 && c.sp == 0x1ff); instructions += n;
}
int main(int argc, char **argv) {
  assert(argc == 2); FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF); fclose(f);
  assert(SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
  expected = bank;
  assert(!SpcPlayer_ExtractAstStartupBank(NULL, sizeof(rom), &bank));
  assert(!SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom)-1, &bank));
  assert(!SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), NULL));
  // Reject corrupt operands, and all ten malformed block headers including
  // the terminator. The previously extracted stream must stay unchanged.
  static const unsigned operands[] = {0x94d, 0x94e, 0x950, 0x95b, 0x95e};
  for (unsigned i = 0; i < sizeof(operands)/sizeof(*operands); i++) {
    rom[operands[i]] ^= 1;
    assert(!SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
    assert(!memcmp(&bank, &expected, sizeof(bank)));
    rom[operands[i]] ^= 1;
  }
  unsigned offset = 0;
  for (unsigned i=0; i<10; i++) {
    unsigned len = bank.stream[offset] | bank.stream[offset+1] << 8;
    for (unsigned j=0; j<4; j++) {
      rom[0xc8000+offset+j] ^= 1;
      assert(!SpcPlayer_ExtractAstStartupBank(rom, sizeof(rom), &bank));
      assert(!memcmp(&bank, &expected, sizeof(bank)));
      rom[0xc8000+offset+j] ^= 1;
    }
    offset += len+4;
  }
  assert(offset == sizeof(bank.stream));
  assert(ZeldaConfigureAstOverworldSpc(rom, sizeof(rom)));
  dummy.astReference = true;
  unsigned boots=0, compared=0;
  for (cadence = 1; cadence <= 3; cadence++) {
    phase = 0; driver_entered = driver_ready = false;
    apu = apu_init(); apu_reset(apu);
    native = SpcPlayer_Create(); native->reg_write_history = &native_history;
    // Native must reset dirty state, not rely on calloc or reference RAM.
    memset(native->ram, 0xa5, sizeof(native->ram));
    g_zenv.player = native; native_history.count = locks = writes = 0;
    for (unsigned i=0; i<4; i++) zelda_apu_write(0x2140+i, 0x20+i);
    ZeldaPushApuState();
    locks = 0;
    ZeldaAstInitializeSpc(); SpcPlayer_CopyVariablesToRam(native);
    assert(locks == 1 && lock_depth == 0);
    memset(ram, 0, sizeof(ram)); Run(0x80, 0x894d);
    for (unsigned n=0; !driver_ready && n<100000; n++) Tick();
    assert(driver_entered && driver_ready && !apu->romReadable);
    assert(native_history.count == 15 && ref_history.count == 15);
    assert(!memcmp(native_history.addr, ref_history.addr, 15));
    assert(!memcmp(native_history.val, ref_history.val, 15));
    assert(!memcmp(ref_dsp, native->dsp->ram, sizeof(ref_dsp)));
    assert(native->lfsr_value == 0x80 && native->timer_cycles == 0);
    // CPU-only IPL I/O mirrors and four actually touched driver stack bytes.
    // No exclusions in uploaded samples, driver or data; no echo exclusion.
    for (unsigned i=0; i<65536; i++) {
      if (i==0xf1 || i==0xf2 || i==0xf4 || i==0xf5 || i==0xfa || (i>=0x1cc && i<=0x1cf)) continue;
      if (after[i]!=native->ram[i]) {
        fprintf(stderr,"startup RAM %04x %02x != %02x\n",i,after[i],native->ram[i]); abort();
      }
      compared++;
    }
    for (unsigned i=0; i<4; i++) assert(!native->input_ports[i]);
    ZeldaSaveMusicStateToRam_Locked();
    for (unsigned i=0; i<4; i++) assert(!native->ram[0x410+i]);
    apu_free(apu); dsp_free(native->dsp); free(native); boots++;
  }
  printf("boots=%u compared_bytes=%u dsp_writes=%u cpu_instructions=%u\n", boots,compared,boots*15,instructions);
}
