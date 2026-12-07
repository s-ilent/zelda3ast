#ifndef ZELDA3_AST_BOOT_H_
#define ZELDA3_AST_BOOT_H_
#include "types.h"

// First bounded original-ROM boot boundary, not a runnable game. Call only
// in a fresh process after installing the base Zelda3 asset pack. The caller
// supplies the exact headerless original and supplemental ROM revisions;
// both are authenticated before runtime initialization.
// A configuration failure is terminal for this process, not a retry path.
typedef enum AstBootResult {
  kAstBootInvalidInput,
  kAstBootAlreadyInitialized,
  kAstBootConfigurationFailed,
  kAstBootNeedsBsxDetection,
  kAstBootInvalidPhase,
  kAstBootNeedsFirstNmi,
  kAstBootNeedsFirstMain,
  kAstBootNeedsSecondNmi,
  kAstBootNeedsSecondMain,
  kAstBootNeedsThirdNmi,
  kAstBootNeedsThirdMain,
  kAstBootNeedsFourthNmi,
  kAstBootNeedsGraphicsMain,
  kAstBootNeedsGraphicsNmi,
  kAstBootNeedsSaveNmi,
  kAstBootNeedsSaveMain,
  kAstBootNeedsWorldNmi,
  kAstBootNeedsWorldMain,
  kAstBootNeedsWorldAudio,
  kAstBootOriginalMismatch,
  kAstBootSupplementMismatch,
} AstBootResult;
AstBootResult ZeldaAstBeginOriginalBoot(const uint8 *original, size_t original_size,
                                       const uint8 *supplement, size_t supplement_size,
                                       unsigned week);
// A bounded boot input, not a broadcast event provider. The idle profile has
// working BS-X test/channel registers but no available clock packet. The
// unavailable profile takes the original hardware-detection failure branch.
typedef enum AstBootModem {
  kAstBootModemIdle,
  kAstBootModemUnavailable,
} AstBootModem;
// Continue exactly once after a successful Begin; do not dispatch frames yet.
AstBootResult ZeldaAstContinueOriginalBoot(AstBootModem modem);
// Deliver the first logical NMI; do not dispatch later frames yet.
AstBootResult ZeldaAstBootFirstNmi(uint16 input);
// Execute the first main iteration and its following NMI, each exactly once.
AstBootResult ZeldaAstBootFirstMain(void);
AstBootResult ZeldaAstBootSecondNmi(uint16 input);
AstBootResult ZeldaAstBootSecondMain(void);
AstBootResult ZeldaAstBootThirdNmi(uint16 input);
AstBootResult ZeldaAstBootThirdMain(void);
// Repeat NMI/main for the three remaining graphics initialization stages.
AstBootResult ZeldaAstBootGraphicsNmi(uint16 input);
AstBootResult ZeldaAstBootGraphicsMain(void);
// Optional raw 16 KiB cartridge SRAM, plus explicit original platform inputs.
// NULL/0 selects fresh SRAM. Call once before Continue; no WRAM seed.
AstBootResult ZeldaAstBootSetPersistentInput(const uint8 *sram, size_t size,
                                             unsigned identity, unsigned avatar);
AstBootResult ZeldaAstBootSaveNmi(uint16 input);
AstBootResult ZeldaAstBootSaveMain(void);
// Stops inside the first world main iteration, before SPC selection.
AstBootResult ZeldaAstBootWorldNmi(uint16 input);
AstBootResult ZeldaAstBootWorldMainPrefix(void);
#endif
