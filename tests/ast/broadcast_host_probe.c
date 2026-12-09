// Headless real host API, not an SDL or independent original-frame test.
#include "src/ast_host.h"
#include "src/ast_save.h"
#include <string.h>
#include "src/zelda_rtl.h"
#include "src/config.h"
#include "src/sprite.h"
#include "src/variables.h"
#include <assert.h>
#include <stdio.h>

Config g_config;
void ZeldaApuLock(void) {}
void ZeldaApuUnlock(void) {}
void Die(const char *error) { fprintf(stderr,"Die: %s\n",error); abort(); }
static uint8 Counter(void *context) { (void)context; return 0xff; }
int main(int argc, char **argv) {
  bool preview = false;
  int status = AstHostPrepare(argc-1, argv+1, &preview);
  if (status || !preview) return status;
  assert(!g_zenv.ast_reference_seeded);
  assert(!ZeldaAstProgrammeMuted());
  // Explicit headless RNG input; no physical H-counter timing claim.
  Sprite_SetAstCounterSource(Counter,NULL);
  unsigned start = WORD(g_ram[0x1fffa]);
  bool has_replay = WORD(g_ram[0x1fff7]) == 0x2345;
  assert(g_ram[0x1ffff] == 6);
  if (has_replay) assert(g_ram[0x1fffc] == 1 && g_ram[0x1fff0] == 0x19);
  else assert(!g_ram[0x1fffc] && !g_ram[0x1fff0]);
  unsigned week = g_ram[0x1fff9], first_poll = 3660-start;
  for (unsigned i=0; i<64; i++) {
    assert(AstHostAdvanceOpeningFrame(0));
    unsigned polls = first_poll + i + 1;
    bool corrected = has_replay && polls > 60;
    assert(WORD(g_ram[0x1fffa]) == (corrected ? 3660-(polls-60) : start-i-1));
    assert(g_ram[0x1ffff] == (corrected ? 7 : 6) && g_ram[0x1fff9] == week);
    assert(WORD(g_ram[0x4d5]) == (corrected ? 7 : 6));
    if (has_replay) {
      assert(g_ram[0x1fff0] == (polls > 42 ? 0x21 : 0x19));
      assert(g_ram[0x1fffc] == 1 && WORD(g_ram[0x1fff7]) == 0x2345);
    } else assert(!g_ram[0x1fffc] && !g_ram[0x1fff0]);
  }
  assert(!has_replay || (g_ram[0x1fff0] == 0x21 && g_ram[0x1ffff] == 7));
  printf("host week=%u replay=%u frames=64 initial_ticks=%u final_ticks=%u marker=%u\n",week,has_replay,start,WORD(g_ram[0x1fffa]),g_ram[0x1fff0]);
  assert(AstHostFlushSave(true));
  for (int i = 1; i + 1 < argc; ++i) {
    if (!strcmp(argv[i], "--save-out")) {
      uint8 image[kAstSaveSize];
      assert(AstSaveRead(argv[i + 1], image) == kAstSaveOk);
      assert(g_zenv.sram_size == sizeof(image));
      assert(!memcmp(image, g_zenv.sram, sizeof(image)));
    }
  }
  // Isolated main-loop boundary fixtures, after the ordinary boot/save checks.
  // These verify production radio routing, not full episode progression.
  if (week == 4) {
    for (unsigned flag = 0; flag < 2; ++flag) {
      memset(g_ram + 0x1e00, 0, 0x60);
      WORD(g_ram[0x1e72]) = WORD(g_ram[0x1e74]) = 0;
      WORD(g_ram[0x4d5]) = (g_ram[0x1ffff] / 10) * 16 + g_ram[0x1ffff] % 10;
      WORD(g_ram[0x1e5c]) = 1; // ending event active
      main_module_index = 0x0a; // original ending postamble skips actors here
      submodule_index = 0;
      g_ram[0xf0b5] = flag ? 8 : 0;
      nmi_boolean = 1;
      ZeldaAstBootRunOpeningMain();
      assert(main_module_index == 0x17 && submodule_index == 2);
      assert(ZeldaAstProgrammeMuted() == !flag);
      // Original timed cue decrements $1e83 to $05b2 and clears bit 7.
      submodule_index = 0x2e;
      WORD(g_ram[0x1e83]) = 0x5b3;
      nmi_boolean = 1;
      ZeldaAstBootRunOpeningMain();
      assert(WORD(g_ram[0x1e83]) == 0x5b2 && !ZeldaAstProgrammeMuted());
    }
    puts("RADIO PASS: final-week entry, flag branch, timed unmute");
  }
  return 0;
}
