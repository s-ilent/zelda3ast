#ifndef ZELDA3_AST_BROADCAST_H_
#define ZELDA3_AST_BROADCAST_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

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
// Relocated original thresholds, extracted from the actual handler operands.
// The host must separately authenticate the ROM revision.
typedef struct AstEventTables {
  uint16_t stage[4], weather_start[2], weather_end[2];
  uint8_t bombos[256];
  uint16_t selection_mask[4], selection_value[10];
} AstEventTables;
bool AstBroadcast_ExtractEventTables(const uint8_t *rom, size_t size, AstEventTables *out);
// The SRAM view uses the existing AST layout ($12:5000 -> offset $2000).
// A NULL io means no attached receiver; otherwise both callbacks are required.
// Neither the scheduler nor its context owns save or radio playback state.
typedef struct AstEventContext {
  const AstEventTables *tables;
  const uint8_t *sram;
  size_t sram_size;
  const AstBroadcastIo *io;
} AstEventContext;
// Context is an AstEventContext pointer. Episode is read from WRAM $02B2.
// False denotes an unavailable dependency or invalid episode/bit.
bool AstBroadcast_NativeEvent(uint8_t *ram, unsigned bit, bool activation, void *context);

// Original per-episode item award helper. The caller owns item acquisition
// eligibility (including the original room exclusions), not this arithmetic.
typedef struct AstScoreTables {
  uint16_t awards[0x51];
  uint16_t slot[4], bank_word[4];
} AstScoreTables;
bool AstBroadcast_ExtractScoreTables(const uint8_t *rom, size_t size, AstScoreTables *out);
bool AstBroadcast_AddEpisodeScore(uint8_t *ram, const AstScoreTables *tables, uint16_t award);
bool AstBroadcast_AwardItemScore(uint8_t *ram, const AstScoreTables *tables, unsigned item);

// Verified transition bodies of original wire module $17. Operates on shared
// g_ram and palette buffers. Does NOT run the sprite/OAM postamble at $9C:CADE;
// the ending dispatcher must separately supply that verified consumer.
// False leaves state unchanged for an unimplemented submodule.
bool AstBroadcast_EndingTransitionStep(void);

#endif
