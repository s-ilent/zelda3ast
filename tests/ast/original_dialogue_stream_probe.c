// Compare ROM-selected dialogue directories and buffers with the actual
// 65816 routines, including relocated restoration data. This does not boot
// a restoration or substitute its executable for the original native game.
#include "src/types.h"
#include "src/assets.h"
#include "src/ast_broadcast.h"
#include "src/ast_rom.h"
#include "src/config.h"
#include "src/messaging.h"
#include "src/variables.h"
#include "src/zelda_rtl.h"
#include "src/util.h"
#include "snes/snes.h"
#include "snes/cpu.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

Config g_config;
void ZeldaApuLock(void) {}
void ZeldaApuUnlock(void) {}
void Die(const char *msg) { fprintf(stderr, "Die: %s\n", msg); abort(); }

static unsigned Run(Snes *sn, unsigned bank, unsigned pc, bool long_return) {
  Cpu *c = sn->cpu;
  c->k = c->db = bank; c->pc = pc; c->dp = 0; c->e = false;
  c->sp = long_return ? 0x1fc : 0x1fd;
  cpu_setFlags(c, 0x30); c->a = c->x = c->y = 0;
  unsigned i = c->sp + 1;
  sn->ram[i] = 0xff; sn->ram[i + 1] = 0x7f;
  if (long_return) sn->ram[i + 2] = bank;
  unsigned n = 0;
  while (!(c->k == bank && c->pc == 0x8000 && c->sp == 0x1ff)) {
    assert(++n < 2000000); cpu_runOpcode(c);
  }
  return n;
}

static unsigned Word(const uint8 *p) { return p[0] | p[1] << 8; }
static unsigned Offset(unsigned a) { return ((a >> 16) & 127) * 32768u + (a & 32767); }

int main(int argc, char **argv) {
  assert(argc == 4);
  size_t rs, as, os;
  uint8 *rom = ReadWholeFile(argv[1], &rs), *assets = ReadWholeFile(argv[2], &as),
      *original = ReadWholeFile(argv[3], &os);
  assert(rom && original && assets && ZeldaInstallAssetPack(assets, as));
  unsigned week, original_week;
  AstRomKind kind = AstIdentifyRom(rom, rs, &week);
  assert(kind != kAstRomUnknown && AstIdentifyRom(original, os, &original_week) == kAstRomOriginal && week == original_week);
  assert(rs == 0x100000 || rs == 0x200000 || rs == 0x400000);
  AstEventTables actual, expected;
  assert(AstBroadcast_ExtractEventTables(rom, rs, &actual));
  assert(AstBroadcast_ExtractEventTables(original, os, &expected));
  assert(!memcmp(actual.stage, expected.stage, sizeof(actual.stage)) &&
      !memcmp(actual.weather_start, expected.weather_start, sizeof(actual.weather_start)) &&
      !memcmp(actual.weather_end, expected.weather_end, sizeof(actual.weather_end)) &&
      !memcmp(actual.bombos, expected.bombos, sizeof(actual.bombos)) &&
      !memcmp(actual.selection_mask, expected.selection_mask, sizeof(actual.selection_mask)) &&
      !memcmp(actual.selection_value, expected.selection_value, sizeof(actual.selection_value)));
  // Wrong SRAM operand must not be accepted as a known mapping.
  unsigned root = Offset(0x8c0000 | Word(rom + 0xaad));
  unsigned dir = Offset(0x8c0000 | Word(rom + root + 0x4d));
  unsigned tbl = Offset(0x8c0000 | Word(rom + dir));
  unsigned handler = Offset(0x8c0000 | Word(rom + tbl + 4));
  rom[handler + 0x13] ^= 1;
  assert(!AstBroadcast_ExtractEventTables(rom, rs, &actual));
  rom[handler + 0x13] ^= 1;
  ZeldaInitializeAst(); ZeldaSetLanguage(NULL);
  assert(ZeldaConfigureAstDialogue(rom, rs));
  // The actual source-bank and end operands must agree, not a length guess.
  rom[Offset(0x8e9938)] ^= 1;
  assert(!ZeldaConfigureAstDialogue(rom, rs));
  rom[Offset(0x8e9938)] ^= 1;
  rom[Offset(0x9cc0f2)] ^= 1;
  assert(!ZeldaConfigureAstDialogue(rom, rs));
  rom[Offset(0x9cc0f2)] ^= 1;
  assert(ZeldaConfigureAstDialogue(rom, rs));

  uint8 ref[0x20000], ref_directory[366 * 2 + 16];
  Snes *sn = snes_init(ref);
  cart_load(sn->cart, 1, rom, rs, 0x4000);
  sn->astReference = kind == kAstRomOriginal;
  memset(ref, 0xa5, sizeof ref); memset(g_ram, 0xa5, sizeof ref);
  // Build each directory independently and include the untouched tail.
  unsigned long long steps = Run(sn, 0x9c, 0xc097, true);
  unsigned messages = kind == kAstRomOriginal ? 365 : 364;
  ZeldaAstBuildMessagePointers();
  memcpy(ref_directory, ref + 0x171c0, sizeof(ref_directory));
  assert(!memcmp(ref_directory, g_ram + 0x171c0, sizeof(ref_directory)));
  unsigned source_bank = rom[Offset(0x8e9938)];
  const uint8 *stream = rom + Offset(source_bank << 16 | 0x8000);
  unsigned buffers = 0;
  for (unsigned i = 0; i < messages; ++i) {
    unsigned begin = Word(ref_directory + 2 * i) - 0x8000,
        end = Word(ref_directory + 2 * (i + 1)) - 0x8000;
    unsigned variants = 1;
    for (unsigned j = begin; j + 1 < end; ++j)
      if (stream[j] == 0xfe && stream[j + 1] == 0x6c) variants = 16;
    for (unsigned v = 0; v < variants; ++v) {
      memset(ref, 0, sizeof ref); memset(g_ram, 0, sizeof ref);
      // Seed each engine from its own previously generated directory, not
      // from the other's output. Shared initial input is explicit below.
      memcpy(ref + 0x171c0, ref_directory, sizeof(ref_directory));
      ZeldaAstBuildMessagePointers();
      dialogue_message_index = i;
      dialogue_number[0] = dialogue_number[1] = v | v << 4;
      memcpy(ref + 0x1cd0, g_ram + 0x1cd0, 0x40);
      memset(ref + 0x11200, 0x5a, 0x600); memset(g_ram + 0x11200, 0x5a, 0x600);
      steps += Run(sn, 0x8e, 0x992a, false);
      ZeldaAstLoadDialogueBuffer();
      if (memcmp(ref + 0x11200, g_ram + 0x11200, 0x600) ||
          memcmp(ref + 0x1cd9, g_ram + 0x1cd9, 2) ||
          memcmp(ref + 0x1cdd, g_ram + 0x1cdd, 2) ||
          memcmp(ref + 0x1cd2, g_ram + 0x1cd2, 3)) {
        fprintf(stderr, "dialogue mismatch week=%u source=%u message=%u variant=%u\n", week, kind, i, v);
        return 1;
      }
      buffers++;
    }
  }
  printf("week=%u source=%u messages=%u buffers=%u instructions=%llu event_tables=PASS directory_and_buffers=PASS\n", week, kind, messages, buffers, steps);
  snes_free(sn);
  return 0;
}
