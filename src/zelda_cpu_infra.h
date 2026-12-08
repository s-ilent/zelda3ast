#ifndef ZELDA3_ZELDA_CPU_INFRA_H_
#define ZELDA3_ZELDA_CPU_INFRA_H_
#include "types.h"

extern uint8 g_emulated_ram[0x20000];

uint8 *GetPtr(uint32 addr);

void RunEmulatedFuncSilent(uint32 pc, uint16 a, uint16 x, uint16 y, bool mf, bool xf, int b, int whatflags);
void RunEmulatedFunc(uint32 pc, uint16 a, uint16 x, uint16 y, bool mf, bool xf, int b, int whatflags);

bool EmuInitialize(uint8 *data, size_t size);

// Explicit reference-only entry point until AST native snapshots are supported.
// Input must be an unheadered supported restored AST ROM.
bool EmuInitializeAstReference(const uint8 *data, size_t size);
// AST returns at the main wait/NMI boundary or an NMI-disabled VBlank.
// This is not yet wired to the native frame comparison callback.
bool EmuRunReferenceFrame(uint16 input_state, int run_what);
void EmuShutdownReference(void);
// Explicit first-restoration-logo poll boundary, not a matched game frame.
bool EmuRunRestoredLogoReferenceStep(unsigned step, uint16 input_state);
bool EmuRunRestoredTitleGraphicsReferenceStep(unsigned step);
bool EmuRunRestoredSaveFadeReferenceStep(unsigned step, uint16 input_state);

// Explicit development checkpoint: initialize the native runtime with
// ZeldaInitializeAst(), install the intended assets, then run the reference
// to a normal wait/NMI boundary before attaching. Not a native boot.
typedef enum EmuAstCompareStatus {
  kAstCompare_NotAttached, kAstCompare_PreMismatch, kAstCompare_ReferenceFailed,
  kAstCompare_PollBoundary, kAstCompare_Diverged, kAstCompare_Equal,
  kAstCompare_IntroScratchOnly,
  kAstCompare_IntroPresentationBoundary, // partial frame, raw differences retained
  kAstCompare_IntroSaveBoundary, // historical boundary at presentation entry
  kAstCompare_IntroSaveScreenBoundary, // partial frame at first presentation poll
} EmuAstCompareStatus;
typedef struct EmuAstCompareResult {
  EmuAstCompareStatus status;
  // Byte counts and first differing byte offset (UINT32_MAX if equal).
  // Order: WRAM, SRAM, VRAM, CGRAM, OAM.
  uint32 count[5], first[5];
  uint8 native_module, native_submodule, reference_module, reference_submodule;
} EmuAstCompareResult;
bool EmuAttachAstComparison(void);
// Register the existing host frame matcher for a restored AST fixture at
// an exact common wait boundary. No native/reference state copying.
// Unsupported/partial boundaries and mismatches fail closed in ZeldaRunFrame.
bool EmuStartAstFrameMatching(void);
unsigned EmuAstMatchedFrames(void);
EmuAstCompareResult EmuAstLastMatchedFrame(void);
EmuAstCompareResult EmuCompareAstFrame(uint16 input_state);
// Diagnostic opt-in, limited to the first intro dispatch at an empty CPU stack.
// Raw byte counts are retained. No state is copied or normalized.
EmuAstCompareResult EmuCompareAstFrameWithIntroScratch(uint16 input_state);

#endif  // ZELDA3_ZELDA_CPU_INFRA_H_
