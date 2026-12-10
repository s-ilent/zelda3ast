#ifndef ZELDA3_AST_BOOT_H_
#define ZELDA3_AST_BOOT_H_
#include "types.h"

// First bounded original-ROM boot boundary, not a runnable game. Call only
// in a fresh process. The ALTTP asset pack is optional for original AST; the caller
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
  kAstBootNeedsLandingNmi,
  kAstBootNeedsOpeningMain,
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
  // Fan restoration offline clock/service policy, not original BS-X hardware.
  kAstBootModemOffline,
} AstBootModem;
// Continue exactly once after a successful Begin; do not dispatch frames yet.
AstBootResult ZeldaAstContinueOriginalBoot(AstBootModem modem);
struct AstBroadcastReplay;
// Explicit synthetic/reconstruction platform channel input before the first
// clock poll. This is not a recovered BIOS service or physical receiver.
AstBootResult ZeldaAstBootAttachBroadcastReplay(struct AstBroadcastReplay *replay);
// Optional raw 16 KiB cartridge SRAM, plus explicit original platform inputs.
// NULL/0 selects fresh SRAM. Call once before Continue; no WRAM seed.
AstBootResult ZeldaAstBootSetPersistentInput(const uint8 *sram, size_t size,
                                             unsigned identity, unsigned avatar);
// Explicit modeled platform input: initialize the original native driver
// from its ROM before any logical frames, after the initial reset prefix. Not a claim that the
// original BIOS calls $80:894D. No implicit audio setup or state injection.
AstBootResult ZeldaAstBootInitializePlatformSpc(void);
// Inspect the pending startup operation. Advance exactly one main/NMI
// operation; input is consumed only by NMI. Wrong expected phases and the
// pending world audio boundary (without explicit platform SPC) reject. Never dispatch
// production gameplay through this interface. After modeled platform audio,
// continue through the shared original dispatcher with its mechanic guards.
AstBootResult ZeldaAstBootGetPhase(void);
AstBootResult ZeldaAstBootAdvance(AstBootResult expected, uint16 input);
#endif
