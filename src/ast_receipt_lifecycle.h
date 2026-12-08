#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Original $88:C20D receipt update, before drawing or an external operation.
// The caller owns the actual consumers; these boundaries are not permission
// to skip dialogue, score, movement, audio, or completion operations.
enum AstReceiptNext {
  kAstReceiptInvalid, kAstReceiptAnimate, kAstReceiptShowMessage,
  kAstReceiptMoveY, kAstReceiptFinalCredit, kAstReceiptMidCredit,
  kAstReceiptFinish, kAstReceiptShowMessageDirect,
};
typedef struct AstReceiptLifecycle {
  uint16_t messages[80], heart_messages[4], pendant_messages[2];
  uint8_t gifts[5];
} AstReceiptLifecycle;

static inline unsigned AstLifecycleWord(const uint8_t *p) {
  return p[0] | (unsigned)p[1] << 8;
}
static inline bool AstReceiptLifecycle_Init(AstReceiptLifecycle *out, const uint8_t *rom, size_t size) {
  if (!out || !rom || size != 0x100000) return false;
  const uint8_t *bank = rom + 8 * 0x8000;
  // Resolve the $22 dispatch and the three actual message-table operands.
  if (bank[0x383] != 0xb9 || AstLifecycleWord(bank + 0x384) != 0x838c ||
      AstLifecycleWord(bank + 0x38b + 2 * 0x21) != 0xc20d ||
      bank[0x420d] != 0xad || AstLifecycleWord(bank + 0x420e) != 0x02e4) return false;
  const unsigned ops[] = {0x443d, 0x4427, 0x4407}, counts[] = {80, 4, 2};
  AstReceiptLifecycle t;
  uint16_t *dst[] = {t.messages, t.heart_messages, t.pendant_messages};
  for (unsigned i = 0; i < 3; ++i) {
    const uint8_t *op = bank + ops[i];
    unsigned addr = AstLifecycleWord(op + 1);
    if (op[0] != 0xb9 || addr < 0x8000 || addr > 0x10000 - counts[i] * 2) return false;
    for (unsigned j = 0; j < counts[i]; ++j) dst[i][j] = AstLifecycleWord(bank + addr - 0x8000 + j * 2);
  }
  const uint8_t *b9 = rom + 9 * 0x8000, *gift = b9 + 0x2fd1;
  unsigned addr = AstLifecycleWord(gift + 1);
  if (gift[0] != 0xb9 || addr < 0x8000 || addr > 0xfffb) return false;
  for (unsigned i = 0; i < 5; ++i) t.gifts[i] = b9[addr - 0x8000 + i];
  *out = t;
  return true;
}

static inline enum AstReceiptNext AstReceiptMovePrefix(uint8_t *ram, unsigned k) {
  if (ram[0x3b1+k] < 24) return kAstReceiptAnimate;
  uint8_t vel = ram[0xc22+k] - 1;
  if (vel >= 0xf8) ram[0xc22+k] = vel;
  return kAstReceiptMoveY;
}

static inline enum AstReceiptNext AstReceiptMessagePrefix(const AstReceiptLifecycle *t, uint8_t *ram, unsigned k) {
  unsigned item = ram[0xc5e + k], room = AstLifecycleWord(ram + 0xa0);
  if (ram[0x1b] && (room == 0xff || room == 0x10f || room == 0x110 || room == 0x112 || room == 0x11f))
    return AstReceiptMovePrefix(ram, k);
  unsigned msg;
  if ((item == 0x38 || item == 0x39) && (ram[0xf376] & 7) == 7) {
    msg = t->pendant_messages[item-0x38];
  } else {
    if (item != 0x38 && item != 0x39 && ram[0xc54+k] == 2) return AstReceiptMovePrefix(ram, k);
    msg = item == 0x17 ? t->heart_messages[ram[0xf36d]] : t->messages[item];
    if (msg == 0xffff) return AstReceiptMovePrefix(ram, k);
  }
  ram[0x1cf0] = (uint8_t)msg;
  ram[0x1cf1] = msg >> 8;
  if (item == 0x17 || ((item == 0x38 || item == 0x39) && (ram[0xf376] & 7) == 7))
    return kAstReceiptShowMessageDirect;
  if (msg == 0xd1) ram[0x12d] = 9;
  return kAstReceiptShowMessage;
}

// The shared dispatcher has already updated ancilla_timer, as in the original.
// apu_busy is the observed APUIO0 value, not a host wall-clock approximation.
static inline enum AstReceiptNext AstReceiptAdvance(const AstReceiptLifecycle *t, uint8_t *ram, unsigned k, bool apu_busy) {
  if (!t || !ram || k >= 5 || ram[0xc5e + k] >= 80 || ram[0xc54+k] > 3 ||
      (ram[0xc5e + k] == 0x17 && ram[0xf36d] >= 4)) return kAstReceiptInvalid;
  if (ram[0x2e4] == 2) return kAstReceiptAnimate;
  unsigned sub = ram[0x11], item = ram[0xc5e + k], method = ram[0xc54+k];
  if (sub && sub != 0x2b && sub != 9) {
    if (sub == 2) ram[0xc68+k] = 16;
    return kAstReceiptAnimate;
  }
  ++ram[0xfc1];
  if (method == 0 || method == 3) {
    // AST waits for the shovel's primary timer, not ALTTP's sword ceremony.
    if (item == 0x13) {
      if (ram[0xc68+k]) return kAstReceiptAnimate;
    } else {
      unsigned timer = --ram[0x3b1+k];
      if (timer) {
        if (timer != 1) return kAstReceiptAnimate;
        if (item >= 0x37 && item <= 0x39 && apu_busy) {
          ++ram[0x3b1+k];
          return kAstReceiptAnimate;
        }
        return AstReceiptMessagePrefix(t, ram, k);
      }
    }
    ram[0x5d] = ram[0x345] ? 4 : 0;
    ram[0x2d8] = ram[0x2da] = ram[0x37b] = 0;
    return kAstReceiptFinalCredit;
  }
  unsigned timer = --ram[0x3b1+k];
  if (timer & 0x80) return kAstReceiptFinish;
  if (!timer) return AstReceiptMessagePrefix(t, ram, k);
  if (timer == 40 && method != 2) return kAstReceiptMidCredit;
  return AstReceiptMovePrefix(ram, k);
}

// Completion is split at real calls, so a caller cannot silently substitute
// an ordinary cleanup for a nested receipt, palette, boss-exit or save action.
enum AstReceiptCompletion {
  kAstCompletionInvalid, kAstCompletionDone, kAstCompletionHeartContainer,
  kAstCompletionHealthSound, kAstCompletionArmorPalette,
  kAstCompletionBossExit, kAstCompletionSave,
};
static inline void AstLifecycleStoreWord(uint8_t *p, unsigned value) {
  p[0] = (uint8_t)value; p[1] = (uint8_t)(value >> 8);
}
static inline enum AstReceiptCompletion AstReceiptAfterBossExit(uint8_t *ram, unsigned k) {
  if (ram[0xc54+k] != 2) ram[0x2e4] = 0;
  return ram[0xc5e + k] == 0x3e ? kAstCompletionDone : kAstCompletionSave;
}
static inline enum AstReceiptCompletion AstReceiptCleanup(uint8_t *ram, unsigned k) {
  ram[0xc4a+k] = ram[0xfc1] = 0;
  unsigned item = ram[0xc5e + k];
  if (ram[0xc54+k] == 3 && item != 0x10 && item != 0x0f && item != 0x26 && item != 0x20)
    return kAstCompletionBossExit;
  return AstReceiptAfterBossExit(ram, k);
}
// Original $88:C28C, following either the last credit or the chest timer
// underflow. Health capacity follows the original temporary equipment override.
static inline enum AstReceiptCompletion AstReceiptComplete(uint8_t *ram, unsigned k) {
  if (!ram || k >= 5 || ram[0xc5e + k] >= 80 || ram[0xc54+k] > 3) return kAstCompletionInvalid;
  unsigned item = ram[0xc5e + k];
  ram[0x2e9] = 0;
  if (item == 0x17 && !ram[0xf36d]) return kAstCompletionHeartContainer;
  unsigned addr = AstLifecycleWord(ram+0xf420) ? 0xf421 : 0xf36e;
  AstLifecycleStoreWord(ram, addr);
  AstLifecycleStoreWord(ram+2, 0x7e);
  if (item == 0x3e) {
    ram[0x2e4] = 0;
    if (ram[addr] != 0xa0) {
      ram[addr] += 8;
      ram[0xf374] += 8;
      return kAstCompletionHealthSound;
    }
  } else if (item == 0x26 || item == 0x3f) {
    ram[4] = ram[0xf36f];
    if (ram[addr] != 0xa0) {
      ram[addr] += 8;
      ram[4] = ram[addr] - ram[4];
      ram[0xf374] += ram[4];
      return kAstCompletionHealthSound;
    }
  } else if (item == 0x42) {
    ram[0xf374] += 8;
  } else if (item == 0x45) {
    ram[0xf375] += 16;
  } else if (item == 0x22 || item == 0x23) {
    return kAstCompletionArmorPalette;
  }
  return AstReceiptCleanup(ram, k);
}

// Original $8A:EAAC (W3/4 $EAAA). This is the rupee/goal score, not
// the separate episode-item award. The original high addition is a word,
// including carry into the byte following the nominal 24-bit goal.
static inline void AstRupeeGoalCredit(uint8_t *ram, uint16_t amount) {
  AstLifecycleStoreWord(ram + 0x2b4, amount);
  unsigned sum = AstLifecycleWord(ram + 0xf360) + amount;
  AstLifecycleStoreWord(ram + 0xf360, sum);
  AstLifecycleStoreWord(ram + 0xf362, AstLifecycleWord(ram + 0xf362) + (sum >> 16));
}

// Original $89:AF8E, returns the original carry polarity (true = credited).
static inline bool AstReceiptCredit(const AstReceiptLifecycle *t, uint8_t *ram, unsigned k) {
  if (!t || !ram || k >= 5) return false;
  unsigned item = ram[0xc5e + k], amount;
  if (item >= 0x34 && item <= 0x36) amount = t->gifts[item - 0x34];
  else if (item == 0x40 || item == 0x41) amount = t->gifts[item - 0x40 + 3];
  else if (item == 0x46 || item == 0x4e) amount = 300;
  else if (item == 0x47) amount = t->gifts[2];
  else return false;
  AstLifecycleStoreWord(ram, amount);
  AstRupeeGoalCredit(ram, amount);
  return true;
}
