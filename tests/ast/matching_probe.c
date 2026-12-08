// Headless driver for snesrev's existing StateRecorder and frame matcher.
#include "src/zelda_rtl.h"
#include "src/zelda_cpu_infra.h"
#include "src/assets.h"
#include "src/config.h"
#include "src/util.h"
#include "snes/snes.h"
#include "snes/cpu.h"
extern Snes *g_snes;
extern unsigned AstTestMatchedFrames;
Config g_config;
void ZeldaApuLock(void) {}
void ZeldaApuUnlock(void) {}
void Die(const char *e) { fprintf(stderr, "Die: %s\n", e); abort(); }
#ifndef BASELINE
void Ast57Watch(uint32_t adr, bool write) { (void)adr; (void)write; }
#else
bool ZeldaInstallAssetPack(uint8 *, size_t);
#endif
static uint32 digest(const void *ptr, size_t n) {
  const uint8 *p = ptr; uint32 h = 2166136261u;
  while (n--) h = (h ^ *p++) * 16777619u;
  return h;
}
int main(int argc, char **argv) {
  assert(argc == 5);
  size_t size, asize;
  uint8 *rom = ReadWholeFile(argv[1], &size), *assets = ReadWholeFile(argv[2], &asize);
  assert(rom && assets && ZeldaInstallAssetPack(assets, asize));
  int chapter = atoi(argv[3]), frames = atoi(argv[4]);
  assert(chapter >= 1 && chapter <= 13 && frames > 0);
  ZeldaInitialize(); ZeldaSetLanguage(NULL);
  assert(EmuInitialize(rom, size));
  SaveLoadSlot(kSaveLoad_Replay, 255 + chapter);
  // A chapter with a base snapshot starts at the normal ALTTP loop boundary.
  // SaveLoadSlot initializes shared memory, but the fresh emulator CPU is still
  // at reset; do not run reset over the explicitly loaded fixture.
  if (chapter != 1) {
    assert(g_snes->cpu->k == 0 && g_snes->cpu->pc == 0x8000);
    g_snes->cpu->pc = 0x8034;
  }
  setvbuf(stdout, NULL, _IOLBF, 0);
  for (int i = 1; i <= frames; ++i) {
    bool replayed = ZeldaRunFrame(0);
    if (!replayed || AstTestMatchedFrames != (unsigned)i) {
      fprintf(stderr, "MATCH_SKIPPED,%d,%u,%d\n", i, AstTestMatchedFrames, replayed);
      return 1;
    }
    printf("MATCH,%d,%u,%02x%04x,%02x,%02x,%08x\n", i, AstTestMatchedFrames,
           g_snes->cpu->k, g_snes->cpu->pc, g_zenv.ram[0x10], g_zenv.ram[0x11],
           digest(g_zenv.ram, 0x20000));
  }
  return 0;
}
