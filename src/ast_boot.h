#ifndef ZELDA3_AST_BOOT_H_
#define ZELDA3_AST_BOOT_H_
#include "types.h"

// First bounded original-ROM boot boundary, not a runnable game. Call only
// in a fresh process after installing the base Zelda3 asset pack. The caller
// must authenticate the private ROM revisions; structural checks are not hashes.
// A configuration failure is terminal for this process, not a retry path.
typedef enum AstBootResult {
  kAstBootInvalidInput,
  kAstBootAlreadyInitialized,
  kAstBootConfigurationFailed,
  kAstBootNeedsBsxDetection,
} AstBootResult;
AstBootResult ZeldaAstBeginOriginalBoot(const uint8 *original, size_t original_size,
                                       const uint8 *supplement, size_t supplement_size,
                                       unsigned week);
#endif
