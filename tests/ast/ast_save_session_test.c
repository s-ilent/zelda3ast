#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "src/ast_save.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// Wrap only the host filesystem calls, never the save implementation.
static unsigned renames, fsync_calls, fail_fsync_at;
int __real_rename(const char *, const char *);
int __real_fsync(int);
int __wrap_rename(const char *a, const char *b) {
  renames++;
  return __real_rename(a, b);
}
int __wrap_fsync(int fd) {
  if (++fsync_calls == fail_fsync_at) { errno = EIO; return -1; }
  return __real_fsync(fd);
}

// Independent fixture constructor: the native cartridge checksum includes
// the two complementary words, whose four byte sum is always 510.
static void Put16(uint8 *p, unsigned value) { p[0] = value; p[1] = value >> 8; }
static void MakeSave(uint8 *data, unsigned week, unsigned identity, unsigned avatar, unsigned score) {
  memset(data, 0, kAstSaveSize);
  Put16(data + 0x23e3, 0x55aa);
  Put16(data + 0x240e, 2 * (week - 1));
  Put16(data + 0x2416, identity);
  data[0x1c] = avatar;
  Put16(data + 0x23e5, score);
  data[0x3fff] = 0xa5;
  unsigned sum = 510;
  for (unsigned i = 0; i < 0x3000; i++) sum += data[i];
  Put16(data + 4, sum);
  Put16(data + 2, (sum & 0xffff) ^ 0xffff);
  assert(AstSaveValidate(data, kAstSaveSize) == kAstSaveOk);
}

static void CheckDisk(const char *path, const uint8 *expected) {
  uint8 actual[kAstSaveSize];
  assert(AstSaveRead(path, actual) == kAstSaveOk);
  assert(!memcmp(actual, expected, sizeof(actual)));
}

int main(int argc, char **argv) {
  assert(argc == 2);
  char path[1024];
  assert(snprintf(path, sizeof(path), "%s/session.sram", argv[1]) < (int)sizeof(path));
  uint8 a[kAstSaveSize], b[kAstSaveSize], c[kAstSaveSize];
  for (unsigned week = 1; week <= 4; week++) for (unsigned id = 1; id <= 7; id++) for (unsigned av = 0; av <= 1; av++) {
    AstSaveSession session = {0};
    MakeSave(a, week, id, av, 1);
    MakeSave(b, week, id, av, 2);
    MakeSave(c, week, id, av, 3);
    assert(AstSaveSessionBegin(&session, path, NULL, week, id, av) == kAstSaveOk);
    assert(AstSaveRead(path, c) == kAstSaveMissing);
    assert(AstSaveSessionCheckpoint(&session, a, sizeof(a)) == kAstSaveOk);
    CheckDisk(path, a);
    unsigned before = renames;
    assert(AstSaveSessionCheckpoint(&session, a, sizeof(a)) == kAstSaveOk);
    assert(renames == before);
    assert(AstSaveSessionFinish(&session, a, sizeof(a)) == kAstSaveOk);
    assert(renames == before);
    assert(AstSaveSessionCheckpoint(&session, b, sizeof(b)) == kAstSaveOk);
    assert(renames == before + 1);
    CheckDisk(path, b);
    assert(AstSaveSessionCheckpoint(&session, a, sizeof(a) - 1) == kAstSaveInvalid);
    MakeSave(c, week == 4 ? 1 : week + 1, id, av, 3);
    assert(AstSaveSessionCheckpoint(&session, c, sizeof(c)) == kAstSaveInvalid);
    MakeSave(c, week, id == 7 ? 1 : id + 1, av, 3);
    assert(AstSaveSessionCheckpoint(&session, c, sizeof(c)) == kAstSaveInvalid);
    MakeSave(c, week, id, av ^ 1, 3);
    assert(AstSaveSessionCheckpoint(&session, c, sizeof(c)) == kAstSaveInvalid);
    CheckDisk(path, b);
    AstSaveSession other = {0};
    assert(AstSaveSessionBegin(&other, path, NULL, week, id, av) == kAstSaveConflict);
    assert(!other.path);
    assert(AstSaveSessionBegin(&other, path, a, week, id, av) == kAstSaveConflict);
    assert(!other.path);
    assert(AstSaveSessionBegin(&other, path, b, week, id, av) == kAstSaveOk);
    MakeSave(c, week, id, av, 3);
    assert(AstSaveSessionCheckpoint(&other, c, sizeof(c)) == kAstSaveOk);
    assert(AstSaveSessionCheckpoint(&session, a, sizeof(a)) == kAstSaveConflict);
    CheckDisk(path, c);
    before = renames;
    assert(AstSaveSessionFinish(&session, b, sizeof(b)) == kAstSaveConflict);
    assert(renames == before);
    assert(!unlink(path));
    assert(AstSaveSessionFinish(&other, c, sizeof(c)) == kAstSaveConflict);
    assert(renames == before);
    assert(AstSaveSessionCheckpoint(&other, a, sizeof(a)) == kAstSaveConflict);
    assert(AstSaveRead(path, a) == kAstSaveMissing);
  }
  // Carry is explicitly selected: accept the exact loaded prior episode,
  // but refuse to flush it until original startup commits the new episode.
  AstSaveSession carry = {0};
  MakeSave(a, 1, 7, 1, 10);
  MakeSave(b, 2, 7, 1, 11);
  assert(AstSaveWrite(path, a, sizeof(a)) == kAstSaveOk);
  assert(AstSaveSessionBegin(&carry, path, a, 2, 7, 1) == kAstSaveOk);
  assert(AstSaveSessionCheckpoint(&carry, a, sizeof(a)) == kAstSaveInvalid);
  assert(AstSaveSessionCheckpoint(&carry, b, sizeof(b)) == kAstSaveOk);
  CheckDisk(path, b);
  assert(!unlink(path));
  // A newly appeared output must not be overwritten, even if valid.
  AstSaveSession fresh = {0};
  assert(AstSaveSessionBegin(&fresh, path, NULL, 2, 7, 1) == kAstSaveOk);
  assert(AstSaveWrite(path, a, sizeof(a)) == kAstSaveOk);
  assert(AstSaveSessionCheckpoint(&fresh, b, sizeof(b)) == kAstSaveConflict);
  CheckDisk(path, a);
  assert(!unlink(path));
  // An invalid existing file must remain byte-identical.
  FILE *bad = fopen(path, "wb");
  assert(bad && fputs("invalid", bad) >= 0 && !fclose(bad));
  AstSaveSession invalid = {0};
  assert(AstSaveSessionBegin(&invalid, path, NULL, 2, 7, 1) == kAstSaveInvalid);
  assert(!invalid.path);
  char bytes[8] = {0};
  bad = fopen(path, "rb");
  assert(bad && fread(bytes, 1, sizeof(bytes), bad) == 7 && !fclose(bad));
  assert(!strcmp(bytes, "invalid") && !unlink(path));
  // A corrupt replacement must never be mistaken for our committed image.
  AstSaveSession corrupt = {0};
  assert(AstSaveSessionBegin(&corrupt, path, NULL, 2, 7, 1) == kAstSaveOk);
  assert(AstSaveSessionCheckpoint(&corrupt, b, sizeof(b)) == kAstSaveOk);
  bad = fopen(path, "wb");
  assert(bad && fputs("invalid", bad) >= 0 && !fclose(bad));
  unsigned before = renames;
  assert(AstSaveSessionFinish(&corrupt, b, sizeof(b)) == kAstSaveConflict);
  assert(renames == before);
  memset(bytes, 0, sizeof(bytes));
  bad = fopen(path, "rb");
  assert(bad && fread(bytes, 1, sizeof(bytes), bad) == 7 && !fclose(bad));
  assert(!strcmp(bytes, "invalid") && !unlink(path));
  // Pre-rename fsync failure preserves the old baseline. Post-rename
  // directory fsync failure advances it but returns an explicit warning.
  AstSaveSession durable = {0};
  MakeSave(a, 2, 7, 1, 20);
  MakeSave(b, 2, 7, 1, 21);
  MakeSave(c, 2, 7, 1, 22);
  assert(AstSaveSessionBegin(&durable, path, NULL, 2, 7, 1) == kAstSaveOk);
  assert(AstSaveSessionCheckpoint(&durable, a, sizeof(a)) == kAstSaveOk);
  fail_fsync_at = fsync_calls + 1;
  assert(AstSaveSessionCheckpoint(&durable, b, sizeof(b)) == kAstSaveIoError);
  CheckDisk(path, a);
  assert(!memcmp(durable.last, a, sizeof(a)));
  fail_fsync_at = fsync_calls + 2;
  assert(AstSaveSessionCheckpoint(&durable, b, sizeof(b)) == kAstSaveDurabilityUncertain);
  CheckDisk(path, b);
  assert(!memcmp(durable.last, b, sizeof(b)));
  fail_fsync_at = 0;
  assert(AstSaveSessionCheckpoint(&durable, c, sizeof(c)) == kAstSaveOk);
  CheckDisk(path, c);
  assert(!unlink(path));
  puts("56 episode/identity/avatar save sessions, carry, external modification and fsync fault checks passed");
  return 0;
}
