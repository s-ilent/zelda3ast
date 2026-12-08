#ifndef ZELDA3_AST_BROADCAST_H_
#define ZELDA3_AST_BROADCAST_H_

#include <stdint.h>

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

#endif
