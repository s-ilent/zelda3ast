#include "assets.h"
#include "util.h"
#include <string.h>
#include <stdio.h>

const uint8 *g_asset_ptrs[kNumberOfAssets];
uint32 g_asset_sizes[kNumberOfAssets];

bool ZeldaInstallAssetPack(uint8 *data, size_t length) {
  static const uint8 kAssetsSig[] = { kAssets_Sig };
  if (!data || length < 88 + kNumberOfAssets * 4 ||
      memcmp(data, kAssetsSig, sizeof(kAssetsSig)) != 0 ||
      DWORD(data[80]) != kNumberOfAssets) return false;
  uint64 offset = 88 + kNumberOfAssets * 4 + (uint64)DWORD(data[84]);
  // Validate all entries before publishing any pointers.
  for (size_t i = 0; i < kNumberOfAssets; i++) {
    offset = (offset + 3) & ~(uint64)3;
    offset += DWORD(data[88 + i * 4]);
    if (offset > length) return false;
  }
  offset = 88 + kNumberOfAssets * 4 + (uint64)DWORD(data[84]);
  for (size_t i = 0; i < kNumberOfAssets; i++) {
    offset = (offset + 3) & ~(uint64)3;
    g_asset_sizes[i] = DWORD(data[88 + i * 4]);
    g_asset_ptrs[i] = data + offset;
    offset += g_asset_sizes[i];
  }
  return true;
}

void NORETURN ZeldaMissingAsset(unsigned asset) {
  fprintf(stderr, "Unsupported base asset access: entry %u (no installed asset pack or invalid index).\n", asset);
  Die("Required base asset unavailable");
  abort();
}

MemBlk FindInAssetArray(int asset, int idx) {
  const uint8 *p = ZeldaAssetPtr((unsigned)asset);
  return FindIndexInMemblk((MemBlk) { p, g_asset_sizes[asset] }, idx);
}
