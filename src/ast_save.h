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
  // Output exists unexpectedly, was removed, or differs from its loaded image.
  kAstSaveConflict,
} AstSaveResult;
AstSaveResult AstSaveValidate(const uint8 *data, size_t size);
// Output is unchanged on failure, including a missing path.
AstSaveResult AstSaveRead(const char *path, uint8 out[kAstSaveSize]);
// Single writer per path. Validate the new and existing images, flush a
// unique same-directory temporary file, then atomically replace. Does not
// create directories or overwrite an invalid existing save.
AstSaveResult AstSaveWrite(const char *path, const uint8 *data, size_t size);
// Explicit output session, single writer. The borrowed path must remain valid.
// A NULL expected image reserves a missing output; a non-NULL image permits
// updating only that exact existing save. Begin never creates a file.
typedef struct AstSaveSession {
  const char *path;
  bool exists;
  unsigned week, identity, avatar;
  uint8 last[kAstSaveSize];
} AstSaveSession;
AstSaveResult AstSaveSessionBegin(AstSaveSession *session, const char *path,
                                  const uint8 *expected, unsigned week,
                                  unsigned identity, unsigned avatar);
// Persist only valid, changed, current-episode images. Detect sequential
// external edits; this is not an interprocess lock or concurrent-writer API.
// A durability-uncertain replacement advances the baseline (the new file
// exists), but the caller must report the error rather than retry blindly.
AstSaveResult AstSaveSessionCheckpoint(AstSaveSession *session, const uint8 *data, size_t size);
// Final clean-exit checkpoint also verifies the on-disk image when unchanged.
// Never rewrites an unchanged image or recreates a deleted output.
AstSaveResult AstSaveSessionFinish(AstSaveSession *session, const uint8 *data, size_t size);
#endif
