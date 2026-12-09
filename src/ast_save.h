#ifndef ZELDA3_AST_SAVE_H_
#define ZELDA3_AST_SAVE_H_
#include "types.h"

// Original cartridge SRAM, not an ALTTP save state. Paths are supplied by
// the caller; no implicit save directory, episode naming or carry policy.
enum { kAstSaveSize = 0x4000 };
typedef enum AstSaveResult {
  kAstSaveOk,
  kAstSaveMissing,
  kAstSaveInvalid,
  kAstSaveIoError,
  // Replacement succeeded, but directory durability could not be confirmed.
  // The caller must not treat this as an unchanged destination.
  kAstSaveDurabilityUncertain,
} AstSaveResult;
AstSaveResult AstSaveValidate(const uint8 *data, size_t size);
// Output is unchanged on failure, including a missing path.
AstSaveResult AstSaveRead(const char *path, uint8 out[kAstSaveSize]);
// Single writer per path. Validate the new and existing images, flush a
// unique same-directory temporary file, then atomically replace. Does not
// create directories or overwrite an invalid existing save.
AstSaveResult AstSaveWrite(const char *path, const uint8 *data, size_t size);
#endif
