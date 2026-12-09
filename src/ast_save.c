#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#else
// Include Windows first so types.h can undefine its incompatible HIBYTE macro.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "ast_save.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static unsigned Read16(const uint8 *p) { return p[0] | (unsigned)p[1] << 8; }

AstSaveResult AstSaveValidate(const uint8 *data, size_t size) {
  if (!data || size != kAstSaveSize) return kAstSaveInvalid;
  // Original checksum covers the first three banks, including the stored
  // complementary words (whose byte sums total $1FE). Fourth bank is
  // preserved verbatim, but is not authenticated by the original format.
  unsigned sum = 0;
  for (unsigned i = 0; i < 0x3000; i++) sum += data[i];
  unsigned stored = Read16(data + 4), episode = Read16(data + 0x240e);
  if ((sum & 0xffff) != stored || Read16(data + 2) != (stored ^ 0xffff) ||
      Read16(data + 0x23e3) != 0x55aa || episode > 6 || (episode & 1) ||
      Read16(data + 0x2416) < 1 || Read16(data + 0x2416) > 7 || data[0x1c] > 1)
    return kAstSaveInvalid;
  return kAstSaveOk;
}

AstSaveResult AstSaveRead(const char *path, uint8 out[kAstSaveSize]) {
  if (!path || !*path || !out) return kAstSaveInvalid;
#ifdef _WIN32
  DWORD attr = GetFileAttributesA(path);
  if (attr == INVALID_FILE_ATTRIBUTES) {
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? kAstSaveMissing : kAstSaveIoError;
  }
  if (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) return kAstSaveIoError;
#else
  struct stat st;
  if (lstat(path, &st)) return errno == ENOENT ? kAstSaveMissing : kAstSaveIoError;
  if (!S_ISREG(st.st_mode)) return kAstSaveIoError;
#endif
  FILE *f = fopen(path, "rb");
  if (!f) return kAstSaveIoError;
  uint8 image[kAstSaveSize];
  size_t n = fread(image, 1, sizeof(image), f);
  int extra = fgetc(f);
  bool error = ferror(f) != 0;
  if (fclose(f)) error = true;
  if (error) return kAstSaveIoError;
  if (n != sizeof(image) || extra != EOF || AstSaveValidate(image, n) != kAstSaveOk)
    return kAstSaveInvalid;
  memcpy(out, image, sizeof(image));
  return kAstSaveOk;
}

AstSaveResult AstSaveWrite(const char *path, const uint8 *data, size_t size) {
  if (!path || !*path || AstSaveValidate(data, size) != kAstSaveOk) return kAstSaveInvalid;
  uint8 old[kAstSaveSize];
  AstSaveResult status = AstSaveRead(path, old);
  if (status != kAstSaveOk && status != kAstSaveMissing) return status;
  size_t len = strlen(path);
  if (len > SIZE_MAX - 64) return kAstSaveInvalid;
  char *tmp = malloc(len + 64);
  if (!tmp) return kAstSaveIoError;
  status = kAstSaveIoError;
#ifdef _WIN32
  static volatile LONG counter;
  HANDLE f = INVALID_HANDLE_VALUE;
  for (unsigned tries = 0; tries < 32; tries++) {
    snprintf(tmp, len + 64, "%s.tmp.%lu.%lu", path, (unsigned long)GetCurrentProcessId(),
             (unsigned long)InterlockedIncrement(&counter));
    f = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE || GetLastError() != ERROR_FILE_EXISTS) break;
  }
  if (f != INVALID_HANDLE_VALUE) {
    DWORD n = 0;
    bool ok = WriteFile(f, data, (DWORD)size, &n, NULL) && n == size && FlushFileBuffers(f);
    if (!CloseHandle(f)) ok = false;
    if (ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) status = kAstSaveOk;
    else DeleteFileA(tmp);
  }
#else
  snprintf(tmp, len + 64, "%s.tmp.XXXXXX", path);
  // Open the containing directory before touching the destination. A rename
  // is atomic on the same filesystem, but only a directory fsync makes that
  // rename durable on filesystems supporting it.
  const char *slash = strrchr(path, '/');
  size_t dir_len = slash ? (size_t)(slash - path) : 1;
  if (!dir_len) dir_len = 1;
  char *dir = malloc(dir_len + 1);
  if (!dir) { free(tmp); return status; }
  memcpy(dir, slash ? path : ".", dir_len);
  dir[dir_len] = 0;
  int dfd = open(dir, O_RDONLY);
  free(dir);
  if (dfd >= 0) {
    int fd = mkstemp(tmp);
    if (fd >= 0) {
      size_t done = 0;
      while (done < size) {
        ssize_t n = write(fd, data + done, size - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += (size_t)n;
      }
      bool ok = done == size && fsync(fd) == 0;
      if (close(fd)) ok = false;
      if (ok && rename(tmp, path) == 0)
        status = fsync(dfd) == 0 ? kAstSaveOk : kAstSaveDurabilityUncertain;
      else unlink(tmp);
    }
    close(dfd);
  }
#endif
  free(tmp);
  return status;
}

static bool SaveIdentityMatches(const uint8 *data, unsigned identity, unsigned avatar) {
  return Read16(data + 0x2416) == identity && data[0x1c] == avatar;
}

AstSaveResult AstSaveSessionBegin(AstSaveSession *session, const char *path,
                                  const uint8 *expected, unsigned week,
                                  unsigned identity, unsigned avatar) {
  if (!session || session->path || !path || !*path || week < 1 || week > 4 ||
      identity < 1 || identity > 7 || avatar > 1 ||
      (expected && (AstSaveValidate(expected, kAstSaveSize) != kAstSaveOk ||
                    !SaveIdentityMatches(expected, identity, avatar))))
    return kAstSaveInvalid;
  uint8 actual[kAstSaveSize];
  AstSaveResult status = AstSaveRead(path, actual);
  if (status != kAstSaveOk && status != kAstSaveMissing) return status;
  if (expected ? status != kAstSaveOk || memcmp(actual, expected, sizeof(actual)) : status != kAstSaveMissing)
    return kAstSaveConflict;
  session->path = path;
  session->exists = expected != NULL;
  session->week = week;
  session->identity = identity;
  session->avatar = avatar;
  if (expected) memcpy(session->last, expected, sizeof(session->last));
  return kAstSaveOk;
}

static AstSaveResult SaveSessionCheckpoint(AstSaveSession *session, const uint8 *data, size_t size,
                                           bool verify_unchanged) {
  if (!session || !session->path || AstSaveValidate(data, size) != kAstSaveOk ||
      Read16(data + 0x240e) != 2 * (session->week - 1) ||
      !SaveIdentityMatches(data, session->identity, session->avatar))
    return kAstSaveInvalid;
  bool unchanged = session->exists && !memcmp(session->last, data, size);
  if (unchanged && !verify_unchanged) return kAstSaveOk;
  uint8 actual[kAstSaveSize];
  AstSaveResult status = AstSaveRead(session->path, actual);
  if (status == kAstSaveInvalid) return kAstSaveConflict;
  if (status != kAstSaveOk && status != kAstSaveMissing) return status;
  if (session->exists ? status != kAstSaveOk || memcmp(actual, session->last, size) : status != kAstSaveMissing)
    return kAstSaveConflict;
  if (unchanged) return kAstSaveOk; // verified existing image, no replacement needed
  status = AstSaveWrite(session->path, data, size);
  if (status == kAstSaveOk || status == kAstSaveDurabilityUncertain) {
    memcpy(session->last, data, size);
    session->exists = true;
  }
  return status;
}

AstSaveResult AstSaveSessionCheckpoint(AstSaveSession *session, const uint8 *data, size_t size) {
  return SaveSessionCheckpoint(session, data, size, false);
}

AstSaveResult AstSaveSessionFinish(AstSaveSession *session, const uint8 *data, size_t size) {
  return SaveSessionCheckpoint(session, data, size, true);
}
