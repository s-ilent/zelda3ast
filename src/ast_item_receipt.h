#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Original AST chest substitution and first inventory-store operation.
// The remaining receipt (score, special mutations, graphics, animation) is separate.
enum { kAstReceiptItems = 80 };
typedef struct AstReceiptTables {
  uint16_t address[kAstReceiptItems];
  uint8_t value[kAstReceiptItems], alternate[kAstReceiptItems];
} AstReceiptTables;

static inline unsigned AstReceiptWord(const uint8_t *p) {
  return p[0] | (unsigned)p[1] << 8;
}

static inline bool AstReceiptTables_Init(AstReceiptTables *out, const uint8_t *rom, size_t size) {
  if (!out || !rom || size != 0x100000) return false;
  const uint8_t *b7 = rom + 7 * 0x8000, *b9 = rom + 9 * 0x8000;
  const uint8_t *s = b7 + 0x3590;
  if (s[0] != 0xb9 || s[3] != 0x85 || s[4] != 3) s = b7 + 0x358b;
  if (s[0] != 0xb9 || s[3] != 0x85 || s[4] != 3 || s[5] != 0xc9 || s[6] != 0xff ||
      s[12] != 0xbf || s[15] != 0x89 || s[18] != 0xbf || s[21] != 0x89) return false;
  const uint8_t *w = b9 + 0x643;
  if (w[0] != 0xbd || w[3] != 0x85 || w[4] != 0 || w[5] != 0xbd ||
      w[8] != 0x85 || w[9] != 1 || w[14] != 0xb9 || w[17] != 0x30 ||
      w[19] != 0x87 || w[20] != 0) return false;
  unsigned alt = AstReceiptWord(s + 1), addr = AstReceiptWord(w + 1), value = AstReceiptWord(w + 15);
  if (alt < 0x8000 || alt > 0x10000 - kAstReceiptItems || addr < 0x8000 ||
      value != addr + 2 * kAstReceiptItems || value > 0x10000 - kAstReceiptItems ||
      AstReceiptWord(w + 6) != addr + 1 || AstReceiptWord(s + 13) != addr ||
      AstReceiptWord(s + 19) != addr + 1) return false;
  AstReceiptTables t;
  for (unsigned i = 0; i < kAstReceiptItems; ++i) {
    t.address[i] = AstReceiptWord(b9 + addr - 0x8000 + 2 * i);
    t.value[i] = b9[value - 0x8000 + i];
    t.alternate[i] = b7[alt - 0x8000 + i];
    if (t.address[i] < 0xf340 || t.address[i] > 0xf37c ||
        (t.alternate[i] != 0xff && t.alternate[i] >= kAstReceiptItems)) return false;
  }
  *out = t;
  return true;
}

static inline void AstReceiptPointer(uint8_t *ram, uint16_t addr) {
  ram[0] = (uint8_t)addr;
  ram[1] = (uint8_t)(addr >> 8);
  ram[2] = 0x7e;
}

// $87:B590 (W3/4 B58B) through the call to Link_ReceiveItem.
static inline bool AstReceiptResolveChest(const AstReceiptTables *t, uint8_t *ram, uint8_t item, uint8_t *result) {
  if (item >= kAstReceiptItems) return false;
  uint8_t alt = ram[3] = t->alternate[item];
  if (alt != 0xff) {
    AstReceiptPointer(ram, t->address[item]);
    if (ram[t->address[item]]) item = alt;
  }
  *result = item;
  return true;
}

// $89:8640 through $89:8658, before item-specific effects and score.
static inline bool AstReceiptWriteBase(const AstReceiptTables *t, uint8_t *ram, uint8_t item) {
  if (item >= kAstReceiptItems) return false;
  AstReceiptPointer(ram, t->address[item]);
  if (!(t->value[item] & 0x80)) ram[t->address[item]] = t->value[item];
  return true;
}
