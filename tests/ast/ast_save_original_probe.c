// Produce valid cartridge images with the original executable itself. This
// is a routine fixture, not native boot or a test of the game's carry logic.
#include "snes/cpu.h"
#include "snes/snes.h"
#include "src/ast_save.h"
#include <assert.h>
#include <unistd.h>

static uint8_t rom[0x100000], ram[0x20000], sram[kAstSaveSize];
static unsigned writes;
static void Put16(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
void HookedFunctionRts(int l) { (void)l; abort(); }
static unsigned Offset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }
uint8_t snes_cpuRead(Snes *s, uint32_t a) {
  (void)s;
  unsigned b = a >> 16, o = a & 65535;
  if (b == 0x7e || b == 0x7f) return ram[a - 0x7e0000];
  if ((b & 127) < 0x40 && o < 0x2000) return ram[o];
  if (b >= 0x10 && b <= 0x12 && o >= 0x5000 && o < 0x6000)
    return sram[(b - 0x10) * 0x1000 + o - 0x5000];
  assert(o >= 0x8000 && Offset(a) < sizeof(rom));
  return rom[Offset(a)];
}
void snes_cpuWrite(Snes *s, uint32_t a, uint8_t v) {
  (void)s;
  unsigned b = a >> 16, o = a & 65535;
  if (b == 0x7e || b == 0x7f) { ram[a - 0x7e0000] = v; return; }
  if ((b & 127) < 0x40 && o < 0x2000) { ram[o] = v; return; }
  if (b >= 0x10 && b <= 0x12 && o >= 0x5000 && o < 0x6000) {
    sram[(b - 0x10) * 0x1000 + o - 0x5000] = v;
    return;
  }
  static const unsigned addresses[] = {0x4200, 0x2100, 0x420c, 0x420b};
  assert((b & 127) < 0x40 && writes < 4 && o == addresses[writes]);
  assert(v == (writes == 1 ? 0x80 : 0));
  writes++;
}

static unsigned Commit(unsigned week, unsigned id, unsigned av, unsigned score,
                       uint8_t out[kAstSaveSize]) {
  // Explicit fixture inputs. Preserve every byte of the otherwise opaque
  // fourth SRAM bank; original checksum covers only the first three banks.
  memset(ram, 0, sizeof(ram));
  memset(sram, 0, sizeof(sram));
  for (unsigned i = 0x3000; i < sizeof(sram); i++) sram[i] = i * 17 + id;
  ram[0x10] = 0x17; ram[0x11] = 0x24;
  ram[0x40c] = id * 2; ram[0xf371] = score;
  Put16(ram + 0xf3e3, 0x55aa);
  Put16(ram + 0xf40e, 2 * (week - 1));
  Put16(ram + 0xf416, id);
  Put16(ram + 0xf3e5, score);
  sram[0x1c] = av;
  writes = 0;
  Cpu c = {0};
  c.k = c.db = 0x9c; c.pc = 0xd18d; c.mf = c.xf = true; c.sp = 0x1ff;
  unsigned n = 0;
  while (!(c.k == 0x7f && c.pc == 0xc000) && n < 300000) {
    cpu_runOpcode(&c); n++;
  }
  assert(n < 300000 && c.i && c.sp == 0x1ff && writes == 4);
  assert(!memcmp(sram + 0x2000, ram + 0xf000, 0x500));
  assert(sram[0x240e] == 2 * (week - 1) && sram[0x2416] == id && sram[0x1c] == av);
  assert(AstSaveValidate(sram, sizeof(sram)) == kAstSaveOk);
  memcpy(out, sram, sizeof(sram));
  return n;
}

int main(int argc, char **argv) {
  assert(argc == 4);
  unsigned week = atoi(argv[2]);
  assert(week >= 1 && week <= 4);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(rom, 1, sizeof(rom), f) == sizeof(rom) && fgetc(f) == EOF && !fclose(f));
  char path[1024];
  int length = snprintf(path, sizeof(path), "%s/original-session.sram", argv[3]);
  assert(length > 0 && length < (int)sizeof(path));
  unsigned cases = 0;
  unsigned long long steps = 0;
  uint8_t first[kAstSaveSize], second[kAstSaveSize], actual[kAstSaveSize];
  for (unsigned id = 1; id <= 7; id++) for (unsigned av = 0; av <= 1; av++) {
    steps += Commit(week, id, av, 1, first);
    steps += Commit(week, id, av, 2, second);
    assert(memcmp(first, second, sizeof(first)));
    AstSaveSession session = {0};
    assert(AstSaveSessionBegin(&session, path, NULL, week, id, av) == kAstSaveOk);
    assert(AstSaveSessionCheckpoint(&session, first, sizeof(first)) == kAstSaveOk);
    assert(AstSaveRead(path, actual) == kAstSaveOk && !memcmp(actual, first, sizeof(first)));
    // A separate host process/session could resume the exact loaded image.
    AstSaveSession reload = {0};
    assert(AstSaveSessionBegin(&reload, path, actual, week, id, av) == kAstSaveOk);
    assert(AstSaveSessionCheckpoint(&reload, second, sizeof(second)) == kAstSaveOk);
    assert(AstSaveRead(path, actual) == kAstSaveOk && !memcmp(actual, second, sizeof(second)));
    assert(!unlink(path));
    cases++;
  }
  printf("week=%u sessions=%u original_commits=%u cpu_instructions=%llu\n", week, cases, cases * 2, steps);
  return 0;
}
