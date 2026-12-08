#pragma once
#include "ast_receipt_lifecycle.h"
#include "ast_receipt_render.h"

// Consumers are actual native engine operations, not optional no-op hooks.
// A false return from the composed handler is a fatal unsupported context;
// never retry the partially advanced receipt or resume gameplay after it.
typedef struct AstReceiptConsumers {
  void *context;
  bool (*move_y)(void *context, unsigned slot);
  bool (*decode_coin)(void *context, unsigned frame);
  bool (*receive_heart)(void *context);
  bool (*armor_palette)(void *context);
  bool (*boss_exit)(void *context);
  bool (*commit_save)(void *context, uint16_t *checksum);
} AstReceiptConsumers;

// Original $88:800E calls the Link-coordinate panner, not the object's
// coordinate panner. Publish the original sound argument at $0CF8.
static inline void AstReceiptSound(uint8_t *ram, uint8_t sound) {
  uint16_t delta = AstLifecycleWord(ram + 0x22) - AstLifecycleWord(ram + 0xe2) - 0x50;
  unsigned pan = delta < 0x50 ? 0 : (delta & 0x8000) ? 0x80 : 0x40;
  ram[0xcf8] = sound;
  ram[0x12f] = sound | pan;
}

// Original $80:8996 leaves the checksum and final summed byte in DP.
// The shared save consumer owns all SRAM writes, not this receipt routine.
static inline bool AstReceiptSave(const AstReceiptConsumers *ops, uint8_t *ram, uint8_t *sram) {
  uint16_t checksum;
  if (!ops->commit_save || !ops->commit_save(ops->context, &checksum)) return false;
  AstLifecycleStoreWord(ram, sram[0x2000]);
  AstLifecycleStoreWord(ram + 2, checksum);
  return true;
}

static inline bool AstReceiptFinishTick(const AstReceiptConsumers *ops, uint8_t *ram, uint8_t *sram, unsigned k) {
  enum AstReceiptCompletion next = AstReceiptComplete(ram, k);
  if (next == kAstCompletionHeartContainer) {
    if (!ops->receive_heart || !ops->receive_heart(ops->context)) return false;
    // Nested receipt can allocate another slot; clear only the original one.
    ram[0xc4a + k] = ram[0xfc1] = 0;
    return AstReceiptSave(ops, ram, sram);
  }
  if (next == kAstCompletionHealthSound) {
    AstReceiptSound(ram, 0xd);
    next = AstReceiptCleanup(ram, k);
  } else if (next == kAstCompletionArmorPalette) {
    if (!ops->armor_palette || !ops->armor_palette(ops->context)) return false;
    next = AstReceiptCleanup(ram, k);
  }
  if (next == kAstCompletionBossExit) {
    // The original preserves the receipt method across the boss operation.
    unsigned method = ram[0xc54 + k];
    if (!ops->boss_exit || !ops->boss_exit(ops->context)) return false;
    if (method != 2) ram[0x2e4] = 0;
    next = ram[0xc5e + k] == 0x3e ? kAstCompletionDone : kAstCompletionSave;
  }
  if (next == kAstCompletionSave) return AstReceiptSave(ops, ram, sram);
  return next == kAstCompletionDone;
}

// Complete original $88:C20D through RTS. The shared ancilla dispatcher
// supplies the already-ticked timer and allocated OAM pointer. The message
// module is subsequently advanced by the shared engine, not this handler.
static inline bool AstReceiptTick(const AstReceiptLifecycle *life, const AstReceiptRender *render,
                                 const AstReceiptConsumers *ops, uint8_t *ram, uint8_t *sram,
                                 unsigned k, bool apu_busy) {
  if (!life || !render || !ops || !ram || !sram || k >= 5 || ram[0xc4a + k] != 0x22) return false;
  enum AstReceiptNext next = AstReceiptAdvance(life, ram, k, apu_busy);
  switch (next) {
  case kAstReceiptInvalid: return false;
  case kAstReceiptFinalCredit:
    AstReceiptCredit(life, ram, k);
    return AstReceiptFinishTick(ops, ram, sram, k);
  case kAstReceiptFinish:
    return AstReceiptFinishTick(ops, ram, sram, k);
  case kAstReceiptMidCredit:
    if (AstReceiptCredit(life, ram, k) || ram[0xc5e + k] != 0x17) AstReceiptSound(ram, 0xf);
    next = AstReceiptMovePrefix(ram, k);
    if (next == kAstReceiptMoveY && (!ops->move_y || !ops->move_y(ops->context, k))) return false;
    break;
  case kAstReceiptMoveY:
    if ((!ops->move_y || !ops->move_y(ops->context, k))) return false;
    break;
  case kAstReceiptShowMessage:
  case kAstReceiptShowMessageDirect:
    if (!AstReceiptOpenMessage(render, ram, next == kAstReceiptShowMessageDirect)) return false;
    break;
  case kAstReceiptAnimate:
    break;
  }
  int frame = AstReceiptCoinFrame(render, ram, k);
  if (frame < -1) return false;
  if (frame >= 0 && (!ops->decode_coin || !ops->decode_coin(ops->context, frame))) return false;
  return AstReceiptDraw(render, ram, k);
}
