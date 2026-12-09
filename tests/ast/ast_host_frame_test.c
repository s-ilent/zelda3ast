// ROM-free contract test for the host adapter only. The mock phase machine
// cannot establish native boot, gameplay, renderer or audio correctness.
#include "src/ast_host.h"
#include "src/ast_boot.h"
#include "src/zelda_rtl.h"
#include <assert.h>

ZeldaEnv g_zenv;
static AstBootResult phase;
static unsigned calls, fail_at;
static uint16 expected_input;

AstBootResult ZeldaAstBootGetPhase(void) { return phase; }
AstBootResult ZeldaAstBootAdvance(AstBootResult expected, uint16 input) {
  assert(phase == expected);
  calls++;
  if (expected == kAstBootNeedsLandingNmi) {
    assert(calls == 1 && input == expected_input);
    if (fail_at == calls) return kAstBootInvalidPhase;
    return phase = kAstBootNeedsOpeningMain;
  }
  assert(expected == kAstBootNeedsOpeningMain && calls == 2 && input == 0);
  if (fail_at == calls) return kAstBootInvalidPhase;
  return phase = kAstBootNeedsLandingNmi;
}

int main(void) {
  assert(!AstHostRequested(0, NULL));
  char *legacy[] = {"--config", "settings.ini", "zelda3.sfc"};
  assert(!AstHostRequested(3, legacy));
  char *options[] = {"--campaign", "--boot-check", "--opening-preview"};
  for (unsigned i = 0; i < 3; i++) assert(AstHostRequested(1, options + i));
  for (unsigned i = 0; i < 4096; i++) {
    phase = kAstBootNeedsLandingNmi;
    calls = 0;
    expected_input = i;
    if ((i & 0x30) == 0x30) expected_input &= ~0x30;
    if ((i & 0xc0) == 0xc0) expected_input &= ~0xc0;
    assert(AstHostAdvanceOpeningFrame(i));
    assert(calls == 2 && phase == kAstBootNeedsLandingNmi);
  }
  for (unsigned i = kAstBootInvalidInput; i <= kAstBootNeedsOpeningMain; i++) {
    if (i == kAstBootNeedsLandingNmi) continue;
    phase = (AstBootResult)i;
    calls = 0;
    assert(!AstHostAdvanceOpeningFrame(0) && !calls);
  }
  phase = kAstBootNeedsLandingNmi;
  calls = 0;
  g_zenv.ast_reference_seeded = true;
  assert(!AstHostAdvanceOpeningFrame(0) && !calls);
  g_zenv.ast_reference_seeded = false;
  expected_input = 0;
  for (fail_at = 1; fail_at <= 2; fail_at++) {
    phase = kAstBootNeedsLandingNmi;
    calls = 0;
    assert(!AstHostAdvanceOpeningFrame(0) && calls == fail_at);
  }
  puts("4096 input patterns, wrong phases, seeded runtime and failed NMI/main checks passed (mock phase API only)");
  return 0;
}
