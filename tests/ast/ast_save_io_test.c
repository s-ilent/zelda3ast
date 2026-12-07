// POSIX fault injection at the file-system boundary, not game-state mutation.
#define _POSIX_C_SOURCE 200809L
#include "src/ast_save.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>

static int fault, sync_count;
ssize_t __real_write(int, const void *, size_t);
int __real_fsync(int);
int __real_rename(const char *, const char *);
ssize_t __wrap_write(int fd, const void *p, size_t n) {
  if (fault == 1) { errno = ENOSPC; return -1; }
  if (fault == 5 && n > 1) n /= 2; // short writes must be retried
  return __real_write(fd,p,n);
}
int __wrap_fsync(int fd) {
  sync_count++;
  if (fault == 2 || (fault == 4 && sync_count == 2)) { errno = EIO; return -1; }
  return __real_fsync(fd);
}
int __wrap_rename(const char *a, const char *b) {
  if (fault == 3) { errno = EIO; return -1; }
  return __real_rename(a,b);
}
static void RawWrite(const char *p, const uint8 *data, size_t n, bool extra) {
  FILE *f = fopen(p,"wb"); assert(f);
  assert(fwrite(data,1,n,f)==n);
  if(extra) assert(fputc(1,f)!=EOF);
  assert(!fclose(f));
}
static void CheckRaw(const char *p, const uint8 *data, size_t n, bool extra) {
  uint8 b[kAstSaveSize]; FILE *f = fopen(p,"rb"); assert(f);
  assert(fread(b,1,n,f)==n && !memcmp(b,data,n));
  if(extra) assert(fgetc(f)==1);
  assert(fgetc(f)==EOF && !fclose(f));
}
static void NoTemps(const char *dir) {
  DIR *d=opendir(dir); assert(d); struct dirent *e;
  while((e=readdir(d))) assert(!strstr(e->d_name,".tmp."));
  closedir(d);
}
int main(int argc, char **argv) {
  assert(argc==4);
  uint8 a[kAstSaveSize], b[kAstSaveSize], out[kAstSaveSize], sentinel[kAstSaveSize];
  assert(AstSaveRead(argv[1],a)==kAstSaveOk && AstSaveRead(argv[2],b)==kAstSaveOk);
  assert(memcmp(a,b,sizeof(a))); // two independently generated saves
  char path[4096], bad[4096], missing[4096], symlink_path[4096];
  assert(snprintf(path,sizeof(path),"%s/save.dat",argv[3]) < (int)sizeof(path));
  assert(snprintf(bad,sizeof(bad),"%s/bad.dat",argv[3]) < (int)sizeof(bad));
  assert(snprintf(missing,sizeof(missing),"%s/missing/save.dat",argv[3]) < (int)sizeof(missing));
  assert(snprintf(symlink_path,sizeof(symlink_path),"%s/link.dat",argv[3]) < (int)sizeof(symlink_path));
  memset(sentinel,0xa5,sizeof(sentinel)); memcpy(out,sentinel,sizeof(out));
  assert(AstSaveRead(path,out)==kAstSaveMissing && !memcmp(out,sentinel,sizeof(out)));
  assert(AstSaveWrite(missing,a,sizeof(a))==kAstSaveIoError);
  assert(AstSaveRead(argv[3],out)==kAstSaveIoError && !memcmp(out,sentinel,sizeof(out)));
  assert(AstSaveWrite(path,a,sizeof(a))==kAstSaveOk); CheckRaw(path,a,sizeof(a),false);
  assert(AstSaveWrite(path,b,sizeof(b))==kAstSaveOk); CheckRaw(path,b,sizeof(b),false);
  for(fault=1;fault<=3;fault++) {
    sync_count=0;
    assert(AstSaveWrite(path,a,sizeof(a))==kAstSaveIoError);
    CheckRaw(path,b,sizeof(b),false); NoTemps(argv[3]);
  }
  fault=4; sync_count=0;
  assert(AstSaveWrite(path,a,sizeof(a))==kAstSaveDurabilityUncertain);
  CheckRaw(path,a,sizeof(a),false); NoTemps(argv[3]);
  fault=5; sync_count=0;
  assert(AstSaveWrite(path,b,sizeof(b))==kAstSaveOk); CheckRaw(path,b,sizeof(b),false);
  fault=0;
  for(unsigned i=0;i<3;i++) {
    size_t len=i==0?0x2000:i==1?0x3fff:sizeof(a);
    bool extra=i==2;
    RawWrite(bad,a,len,extra);
    assert(AstSaveRead(bad,out)==kAstSaveInvalid && !memcmp(out,sentinel,sizeof(out)));
    assert(AstSaveWrite(bad,b,sizeof(b))==kAstSaveInvalid); CheckRaw(bad,a,len,extra);
  }
  a[0x2000]^=1; RawWrite(bad,a,sizeof(a),false);
  assert(AstSaveRead(bad,out)==kAstSaveInvalid && !memcmp(out,sentinel,sizeof(out)));
  assert(AstSaveWrite(bad,b,sizeof(b))==kAstSaveInvalid); CheckRaw(bad,a,sizeof(a),false);
  assert(AstSaveWrite(path,a,sizeof(a))==kAstSaveInvalid); CheckRaw(path,b,sizeof(b),false);
  a[0x2000]^=1;
  // The fourth bank isn't covered by the original checksum but is preserved.
  a[0x3fff]^=0x80;
  assert(AstSaveWrite(path,a,sizeof(a))==kAstSaveOk); CheckRaw(path,a,sizeof(a),false);
  assert(AstSaveRead(path,out)==kAstSaveOk && !memcmp(out,a,sizeof(a)));
  assert(!symlink(path,symlink_path));
  assert(AstSaveWrite(symlink_path,b,sizeof(b))==kAstSaveIoError); CheckRaw(path,a,sizeof(a),false);
  NoTemps(argv[3]);
  puts("save I/O fault and validation checks passed");
}
