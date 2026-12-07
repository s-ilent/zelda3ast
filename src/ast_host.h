#ifndef ZELDA3_AST_HOST_H_
#define ZELDA3_AST_HOST_H_
#include "types.h"

// Explicit opt-in, before normal config/chdir/ALTTP initialization.
// argc/argv exclude the executable name. No AST option changes legacy calls.
bool AstHostRequested(int argc, char **argv);
// Terminal, read-only diagnostic. Returns 0 only at the verified pre-SPC
// boundary, 2 for invalid arguments, 1 for invalid inputs or boot failure.
// Does not create a window, audio device, save file or playable frame loop.
int AstHostRun(int argc, char **argv);
#endif
