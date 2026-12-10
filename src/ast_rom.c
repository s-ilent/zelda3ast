#include "ast_rom.h"
#include <string.h>

// FIPS 180-4 SHA-256. No external crypto library or host-specific dependency.
static const uint32 kShaRound[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2,
};
static uint32 Rotr(uint32 x, unsigned n) { return (x >> n) | (x << (32 - n)); }
static void ShaBlock(uint32 state[8], const uint8 block[64]) {
  uint32 w[64];
  for (unsigned i = 0; i < 16; i++)
    w[i] = (uint32)block[4*i] << 24 | (uint32)block[4*i+1] << 16 | (uint32)block[4*i+2] << 8 | block[4*i+3];
  for (unsigned i = 16; i < 64; i++) {
    uint32 x = w[i-15], y = w[i-2];
    w[i] = w[i-16] + (Rotr(x,7)^Rotr(x,18)^(x>>3)) + w[i-7] + (Rotr(y,17)^Rotr(y,19)^(y>>10));
  }
  uint32 a=state[0], b=state[1], c=state[2], d=state[3], e=state[4], f=state[5], g=state[6], h=state[7];
  for (unsigned i = 0; i < 64; i++) {
    uint32 t1 = h + (Rotr(e,6)^Rotr(e,11)^Rotr(e,25)) + ((e&f)^(~e&g)) + kShaRound[i] + w[i];
    uint32 t2 = (Rotr(a,2)^Rotr(a,13)^Rotr(a,22)) + ((a&b)^(a&c)^(b&c));
    h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
  }
  state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
  state[4]+=e; state[5]+=f; state[6]+=g; state[7]+=h;
}
static void ShaFinish(uint32 state[8], const uint8 *data, size_t size, uint64 bits, uint8 digest[32]) {
  uint8 tail[64] = {0};
  if (size) memcpy(tail, data, size);
  tail[size] = 0x80;
  if (size >= 56) { ShaBlock(state, tail); memset(tail, 0, sizeof(tail)); }
  for (unsigned i = 0; i < 8; i++) tail[63-i] = (uint8)(bits >> (8*i));
  ShaBlock(state, tail);
  for (unsigned i = 0; i < 32; i++) digest[i] = (uint8)(state[i/4] >> (24-8*(i%4)));
}
void AstSha256(const uint8 *data, size_t size, uint8 digest[32]) {
  uint32 state[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  uint64 bits = (uint64)size * 8;
  while (size >= 64) { ShaBlock(state, data); data += 64; size -= 64; }
  ShaFinish(state, data, size, bits, digest);
}
bool AstSha256File(FILE *file, uint8 digest[32]) {
  uint32 state[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  uint8 buffer[16384];
  uint64 total = 0;
  if (!file || fseek(file, 0, SEEK_SET)) return false;
  for (;;) {
    size_t n = fread(buffer, 1, sizeof(buffer), file);
    if (ferror(file) || total > UINT64_MAX / 8 - n) return false;
    total += n;
    size_t i = 0;
    for (; n - i >= 64; i += 64) ShaBlock(state, buffer + i);
    if (n != sizeof(buffer)) {
      if (!feof(file)) return false;
      ShaFinish(state, buffer + i, n - i, total * 8, digest);
      return true;
    }
  }
}

// Same revisions as tests/ast/input-hashes.json. The private test verifies
// every accepted pair against that independent manifest and rejects all
// cross-episode combinations. Only hashes, never ROM content, live here.
static const char *const kOriginalHashes[4] = {
  "927407d87cd9efef21979b3027bfce26689db7505d03f6611b953507ac4c63b4",
  "a11e285413b57169ccf93a2bd3faea8ee69d39aac4c880ff5f78d3f862f4e02e",
  "bca6044eee447db3ca966732502283b02910adef5a47e000ee266e4e19ee3470",
  "4ea3aaf5c441728f949e6e1f15ff6602bad73249fcfffb782059eef904dd252c",
};
static const char *const kSupplementHashes[4] = {
  "be363d89952c379d82752097f48b125f423595ffbaf277ccfaecf55f6466b46a",
  "4959f75840b4793409d5b6f166e81fe3840db49cff426173aab42522b59d654f",
  "d704d9f9634048a22598f093a8845f28804ec735ff2268fc16461949047c41aa",
  "987a0f4416914808da09d2b0c13d8b1e8369a5264777abd4994d71d1edaf04b6",
};
// Known restoration payloads are recognized for diagnostics, not accepted by
// the original boot path. Both supplied revision families have copier headers
// in the archives; identify the payload rather than the archival wrapper.
static const char *const kRestorationHashes[2][4] = {
  {
    "3b22f0f40794beb41d12290bde6c89f918db1f7fc8fc5ad6241865020571084a",
    "23e3a32da0c9df370fa849f6a5fbc6745540c3114e6d64498dc6c75c709c0d51",
    "9de0556f00e7cd1b833753ea8047cdf50e359c8ef3659d059a34c2662f3bd446",
    "1a5134dd7b5446c556d33962cbb2d81bcbb449e2a4bfdde8efa5aad65a7e6ce5",
  }, {
    "c5fc8024efb74d43666cd49088f656806f4c1f3b835ab8b9671113382b393ed0",
    "80e9cd4049d4d67314f27bce11f3ff87cd93f2beb576f1e92248c8ec062f8e72",
    "f2b8e8bbd2edcea35f6c24c182e41fe0409d25572f575f1df721ff3dbcd650b7",
    "37dab49359cc1cc12e663d6577cefde2edcb458c8b709cfc847195528b300a69",
  },
};
static bool MatchDigest(const uint8 digest[32], const char *expected) {
  static const char hex[] = "0123456789abcdef";
  for (unsigned i = 0; i < 32; i++)
    if (hex[digest[i] >> 4] != expected[2*i] || hex[digest[i] & 15] != expected[2*i+1]) return false;
  return true;
}
static bool MatchHash(const uint8 *data, size_t size, const char *expected) {
  uint8 digest[32];
  AstSha256(data, size, digest);
  return MatchDigest(digest, expected);
}
AstRomKind AstIdentifyRom(const uint8 *data, size_t size, unsigned *week) {
  if (week) *week = 0;
  if (!data || !week) return kAstRomUnknown;
  if (size == 0x100200 || size == 0x200200 || size == 0x400200) {
    data += 512;
    size -= 512;
  }
  const char *const *hashes;
  AstRomKind kind;
  switch (size) {
    case 0x100000: hashes = kOriginalHashes; kind = kAstRomOriginal; break;
    case 0x200000: hashes = kSupplementHashes; kind = kAstRomReconstruction; break;
    case 0x400000: hashes = kRestorationHashes[0]; kind = kAstRomRestoration; break;
    default: return kAstRomUnknown;
  }
  uint8 digest[32];
  AstSha256(data, size, digest);
  for (unsigned i = 0; i < 4; i++) {
    if (MatchDigest(digest, hashes[i]) ||
        (kind == kAstRomRestoration && MatchDigest(digest, kRestorationHashes[1][i]))) {
      *week = i + 1;
      return kind;
    }
  }
  return kAstRomUnknown;
}
AstRomResult AstAuthenticateRoms(const uint8 *original, size_t original_size,
                                 const uint8 *supplement, size_t supplement_size,
                                 unsigned week) {
  if (!original || !supplement || original_size != 0x100000 || supplement_size != 0x200000 || week < 1 || week > 4)
    return kAstRomInvalidInput;
  if (!MatchHash(original, original_size, kOriginalHashes[week-1])) return kAstRomOriginalMismatch;
  if (!MatchHash(supplement, supplement_size, kSupplementHashes[week-1])) return kAstRomSupplementMismatch;
  return kAstRomOk;
}

bool AstAuthenticateBaseAssets(const uint8 *data, size_t size) {
  return data && size == kAstBaseAssetSize && MatchHash(data, size,
      "0fe2e4bd75d70f06fb9a74cd3a9cb336c838149b831b56e8792114a89292c793");
}
