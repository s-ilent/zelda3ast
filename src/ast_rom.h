#ifndef ZELDA3_AST_ROM_H_
#define ZELDA3_AST_ROM_H_
#include "types.h"
#include <stdio.h>
#include <stdint.h>

// One-shot SHA-256, used only for authenticating startup inputs.
void AstSha256(const uint8 *data, size_t size, uint8 digest[32]);
// Hash an open seekable file with bounded memory. Leaves position at EOF.
bool AstSha256File(FILE *file, uint8 digest[32]);

typedef enum AstRomResult {
  kAstRomOk,
  kAstRomInvalidInput,
  kAstRomOriginalMismatch,
  kAstRomSupplementMismatch,
} AstRomResult;
// Only headerless, exact original and supplemental revisions are supported.
// The supplemental image is data-only; authentication does not make it an
// original broadcast dump. No engine state is changed.
AstRomResult AstAuthenticateRoms(const uint8 *original, size_t original_size,
                                 const uint8 *supplement, size_t supplement_size,
                                 unsigned week);
// Classify known payload revisions without enabling an unsupported launch.
// A copier header is excluded from the identity of the payload only here;
// the original boot authentication below the host remains headerless.
typedef enum AstRomKind {
  kAstRomUnknown,
  kAstRomOriginal,
  kAstRomReconstruction,
  kAstRomRestoration,
} AstRomKind;
AstRomKind AstIdentifyRom(const uint8 *data, size_t size, unsigned *week);
// Default unmodified asset pack generated from the verified US ALTTP ROM.
enum { kAstBaseAssetSize = 683888 };
bool AstAuthenticateBaseAssets(const uint8 *data, size_t size);
#endif
