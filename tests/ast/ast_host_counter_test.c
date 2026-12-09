// ROM-free check of the offline desktop H-counter input model.
#include "src/ast_host.h"
#include <stdio.h>
#include <assert.h>
#ifdef NDEBUG
#error Counter tests require assertions
#endif

static uint64 Next(uint64 *state) {
  *state = *state * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
  return *state;
}

static void Check(uint64 ticks, uint64 freq) {
  assert(AstHostCounterFrequencySupported(freq));
  // Independent wide-integer oracle; no overflow-prone reduced arithmetic.
  uint8 expected = (uint8)(((__uint128_t)ticks * 5369318 / freq) % 341);
  assert(AstHostHorizontalCounter(ticks, freq) == expected);
}

int main(void) {
  const uint64 max_freq = UINT64_MAX / 5369318;
  assert(!AstHostCounterFrequencySupported(0));
  assert(!AstHostCounterFrequencySupported(max_freq + 1));
  assert(!AstHostCounterFrequencySupported(UINT64_MAX));
  assert(AstHostHorizontalCounter(0, 5369318) == 0);
  assert(AstHostHorizontalCounter(255, 5369318) == 255);
  assert(AstHostHorizontalCounter(256, 5369318) == 0);
  assert(AstHostHorizontalCounter(340, 5369318) == 84);
  assert(AstHostHorizontalCounter(341, 5369318) == 0);
  const uint64 frequencies[] = {1, 1000, 5369318, 10000000, 1000000000, max_freq};
  unsigned count = 0;
  for (unsigned i = 0; i < countof(frequencies); i++) {
    uint64 f = frequencies[i];
    const uint64 ticks[] = {0, 1, f - 1, f, f + 1, UINT64_MAX - 1, UINT64_MAX};
    for (unsigned j = 0; j < countof(ticks); j++, count++) Check(ticks[j], f);
  }
  uint64 state = UINT64_C(0x4a756d704f66664c);
  for (unsigned i = 0; i < 100000; i++, count++) {
    uint64 t = Next(&state), f = Next(&state) % max_freq + 1;
    Check(t, f);
  }
  printf("%u desktop counter model cases passed\n", count);
  return 0;
}
