#ifndef ZELDA3_AST_HOST_H_
#define ZELDA3_AST_HOST_H_
#include "types.h"

// Explicit opt-in, before normal config/chdir/ALTTP initialization.
// argc/argv exclude the executable name. No AST option changes legacy calls.
bool AstHostRequested(int argc, char **argv);
// Terminal, read-only diagnostic. Returns 0 at the selected boot boundary,
// 2 for invalid arguments, 1 for invalid inputs or boot failure.
int AstHostRun(int argc, char **argv);
// Same initialization, optionally permitting an explicit offline opening
// preview. A non-NULL output is required for preview, and becomes true only
// after successful native boot. The caller owns presentation and lifetime.
int AstHostPrepare(int argc, char **argv, bool *opening_preview);
// Explicit programme selection is independent of ROM and packet provenance.
typedef struct AstHostProgramme {
  const char *path, *kind, *map;
  int32 offset_ms;
  unsigned episode;
} AstHostProgramme;
const AstHostProgramme *AstHostGetProgramme(void);
// Desktop preview: validate and initialize through the first NMI boundary;
// the host advances startup only after the real renderer/audio are ready.
// Diagnostics retain the synchronous AstHostPrepare contract.
int AstHostPrepareDesktop(int argc, char **argv, bool *opening_preview);
bool AstHostAdvanceDesktopFrame(uint16 input);
bool AstHostDesktopNeedsWorldAudio(void);
// One independent native NMI/main pair. The host owns audio submission; no recorder,
// synthetic gameplay state, audio queue or disk persistence side effects.
bool AstHostAdvanceOpeningFrame(uint16 input);
// Offline host model of the low byte of the horizontal PPU counter.
// Input is elapsed monotonic ticks and frequency, not emulated CPU cycles.
// Reject zero or unrepresentable frequencies before installing a source.
bool AstHostCounterFrequencySupported(uint64 frequency);
uint8 AstHostHorizontalCounter(uint64 ticks, uint64 frequency);
// Optional explicit SRAM output; no-op in the default read-only preview.
// Call after successful native frames and on clean exit. False is terminal.
bool AstHostFlushSave(bool final);
#endif
