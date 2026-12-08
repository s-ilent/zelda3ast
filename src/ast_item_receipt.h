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
  uint8_t x[kAstReceiptItems], y[kAstReceiptItems], size[kAstReceiptItems], pan[3];
  uint8_t tablet_mask[9], graphics[kAstReceiptItems];
  uint16_t dungeon_mask[14], tablet_progress[4][5];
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
  const uint8_t *yo = b9 + 0x887d - 0x8000, *xo = b9 + 0x888b - 0x8000;
  const uint8_t *so = b9 + 0x88d0 - 0x8000, *po = rom + 13 * 0x8000 + 0xbb28 - 0x8000;
  if (yo[0] != 0xb9 || xo[0] != 0xb9 || so[0] != 0xb9 || po[0] != 0xbf || po[3] != 0x8d) return false;
  unsigned y = AstReceiptWord(yo + 1), x = AstReceiptWord(xo + 1), sz = AstReceiptWord(so + 1), pan = AstReceiptWord(po + 1);
  if (y < 0x8000 || y > 0x10000 - kAstReceiptItems || x < 0x8000 || x > 0x10000 - kAstReceiptItems ||
      sz < 0x8000 || sz > 0x10000 - kAstReceiptItems || pan < 0x8000 || pan > 0xfffd) return false;
  // Original tablet progress and dungeon-item bit masks, indexed by palace.
  const uint8_t *tm = b9 + 0x6bc, *dm = b9 + 0x6e9;
  if (tm[0] != 0xbf || tm[3] != 0x81 || dm[0] != 0xbd) return false;
  unsigned tablet = AstReceiptWord(tm + 1), dungeon = AstReceiptWord(dm + 1);
  if (tablet < 0x8000 || tablet > 0xfff7 || dungeon < 0x8000 || dungeon > 0xffe4) return false;
  AstReceiptTables t = {0};
  for (unsigned i = 0; i < 9; ++i) t.tablet_mask[i] = rom[0x8000 + tablet - 0x8000 + i];
  for (unsigned i = 0; i < 14; ++i) t.dungeon_mask[i] = AstReceiptWord(b9 + dungeon - 0x8000 + i * 2);
  static const unsigned progress_ops[] = {0x9cf, 0x9d9, 0x9e0, 0x9e6, 0x9ed};
  for (unsigned j = 0; j < 5; ++j) {
    const uint8_t *op = b9 + progress_ops[j];
    unsigned addr = AstReceiptWord(op + 1), stride = j ? 4 : 2;
    if (op[0] != (j == 2 ? 0xbd : 0xbf) || (j != 2 && op[3] != 0x89) ||
        addr < 0x8000 || addr > 0x10000 - (3 * stride + 2)) return false;
    for (unsigned i = 0; i < 4; ++i) t.tablet_progress[i][j] = AstReceiptWord(b9 + addr - 0x8000 + i * stride);
  }
  for (unsigned i = 0; i < 3; ++i) t.pan[i] = rom[13 * 0x8000 + pan - 0x8000 + i];
  const uint8_t *go = b9 + 0x7a8;
  unsigned gfx = AstReceiptWord(go + 1);
  if (go[0] != 0xb9 || go[3] != 0x85 || go[4] != 0x72 ||
      gfx < 0x8000 || gfx > 0x10000 - kAstReceiptItems) return false;
  for (unsigned i = 0; i < kAstReceiptItems; ++i) {
    t.graphics[i] = b9[gfx - 0x8000 + i];
    if (t.graphics[i] >= 57 && t.graphics[i] != 0xff) return false;
    t.address[i] = AstReceiptWord(b9 + addr - 0x8000 + 2 * i);
    t.value[i] = b9[value - 0x8000 + i];
    t.alternate[i] = b7[alt - 0x8000 + i];
    t.x[i] = b9[x - 0x8000 + i];
    t.y[i] = b9[y - 0x8000 + i];
    t.size[i] = b9[sz - 0x8000 + i];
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

static inline void AstReceiptStoreWord(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}

// Original $89:87F3 through the shared coordinate store at $89:AF28.
// The caller must already have allocated the slot, applied inventory/score
// effects and decoded graphics. Method 1 receives the saved chest coordinate.
// The original method 0 does not start ALTTP's master-sword cutscene.
static inline bool AstReceiptInitVisual(const AstReceiptTables *t, uint8_t *ram, unsigned slot, uint16_t chest) {
  unsigned item = ram[0x2d8], method = ram[0x2e9];
  if (item >= kAstReceiptItems || slot >= 5 || method > 3) return false;
  bool milestone = item == 0x20 || item == 0x37 || item == 0x38 || item == 0x39;
  ram[0xc5e + slot] = item;
  ram[0x3a4 + slot] = 0;
  ram[0x39f + slot] = item == 1 && method != 2 ? 2 : 9;
  ram[0xbf0 + slot] = 5;
  ram[0xc54 + slot] = method;
  ram[0x3b1 + slot] = milestone ? 0x68 : item == 0x26 ? 2 : method ? 0x38 : 0x60;
  uint16_t x, y;
  if (method == 1) {
    AstReceiptStoreWord(ram + 0x72, chest);
    x = ((chest & 0x7e) << 2) + (ram[0x62d] << 8) + t->x[item];
    y = ((chest & 0x1f80) >> 4) + (ram[0x62f] << 8) + (0xff00 | t->y[item]);
  } else {
    if (item != 0x3e && item != 0x17) {
      uint16_t p = AstReceiptWord(ram + 0x22) - AstReceiptWord(ram + 0xe2) - 80;
      unsigned index = p < 80 ? 0 : p & 0x8000 ? 1 : 2;
      ram[milestone ? 0x12c : 0x12f] = t->pan[index] | (milestone ? 0x13 : 0x0f);
    }
    unsigned placement = method == 3 ? 0 : method;
    AstReceiptStoreWord(ram + 4, placement);
    AstReceiptStoreWord(ram + 8, placement == 2 ? 0xfff8 : 0);
    x = AstReceiptWord(ram + 0x22) + (placement ? t->x[item] : !t->size[item] ? 10 : item == 0x20 ? 0 : 6);
    y = AstReceiptWord(ram + 0x20) + (placement ? (0xff00 | t->y[item]) : 0xfff2) + AstReceiptWord(ram + 8);
  }
  AstReceiptStoreWord(ram, y);
  AstReceiptStoreWord(ram + 2, x);
  ram[0xbfa + slot] = (uint8_t)y;
  ram[0xc0e + slot] = y >> 8;
  ram[0xc04 + slot] = (uint8_t)x;
  ram[0xc18 + slot] = x >> 8;
  return true;
}
