#ifndef ZELDA3_AST_BROADCAST_H_
#define ZELDA3_AST_BROADCAST_H_

#include <stdint.h>
#include <stdbool.h>

// One original BS-X poll. The source owns stream position, availability and
// acknowledgement; it must not advance logical time from a host audio clock.
// NULL models an absent broadcast. Non-NULL requires both callbacks.
typedef struct AstBroadcastIo {
  void *context;
  uint8_t (*read)(void *context, uint16_t address);
  void (*write)(void *context, uint16_t address, uint8_t value);
} AstBroadcastIo;

// Original $80:F836, including the common countdown tail. WRAM is 128 KiB.
// This is not the restored poll or the main-loop event dispatcher.
void AstBroadcast_PollClock(uint8_t *ram, const AstBroadcastIo *io);

// Activation and update are separate original calls. The callback observes the
// already-shifted mask / decremented countdown. False stops at an unsupported
// handler boundary; callers must fail closed, not continue gameplay.
typedef bool AstEventHandler(uint8_t *ram, unsigned bit, bool activation, void *context);
bool AstBroadcast_ActivateEvents(uint8_t *ram, uint16_t mask, uint16_t delay,
                                 AstEventHandler *handler, void *context);
bool AstBroadcast_UpdateEvents(uint8_t *ram, AstEventHandler *handler, void *context);
// Verified original shared handlers and Week 1 health window. Episode is read
// from WRAM $02B2. Unsupported handlers return false without executing a body.
bool AstBroadcast_NativeEvent(uint8_t *ram, unsigned bit, bool activation, void *context);

#endif
