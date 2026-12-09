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

// Explicit native packet replay, not a dump of Satellaview hardware state.
// The source is immutable, borrowed for the session lifetime, and advanced only
// by actual clock polls. Source kinds deliberately exclude an original capture:
// no authenticated raw SoundLink packet recordings are currently available.
enum { kAstBroadcastReplayHeader = 12, kAstBroadcastReplayRecord = 25,
       kAstBroadcastReplayMaxRecords = 1048576 };
typedef enum AstBroadcastSourceKind {
  kAstBroadcastSynthetic = 1, kAstBroadcastReconstruction = 2,
} AstBroadcastSourceKind;
typedef struct AstBroadcastReplay {
  const uint8_t *data;
  size_t count, next;
  uint64_t polls;
  uint64_t offered, acknowledged, superseded;
  uint16_t channel, transmission;
  uint8_t kind, episode, status, cursor, radio_control;
  uint8_t packet[18];
  bool pending, ack_started;
} AstBroadcastReplay;
// Parse an immutable, versioned private input. Invalid input leaves out unchanged.
bool AstBroadcastReplay_Init(AstBroadcastReplay *out, const uint8_t *bytes, size_t size);
// One poll delivers any record scheduled for this ordinal, then runs the original
// decoder and countdown. A new arrival replaces a still-unacknowledged record;
// this is explicit replay policy, not a claim about physical receiver buffering.
void AstBroadcastReplay_Poll(AstBroadcastReplay *replay, uint8_t *ram);
// The same receiver's radio-control byte can be used by future event/audio hosts.
AstBroadcastIo AstBroadcastReplay_Io(AstBroadcastReplay *replay);

// Original $80:F836, including the common countdown tail. WRAM is 128 KiB.
// This is not the restored poll or the main-loop event dispatcher.
void AstBroadcast_PollClock(uint8_t *ram, const AstBroadcastIo *io);
// Original pre-frame tail $80:8ADD. Temporary item and sword expiry,
// including busy-action deferral and shared HUD/graphics consumers.
void AstBroadcast_TickTemporaryPowers(void);

// Original rental-shop bookkeeping and buried-prize reservation/claim.
// Payment, item receipt, digging and collision are separate caller operations.
bool AstRental_Configure(const uint8_t *rom, size_t size, unsigned week);
bool AstRental_CheckShovelShop(unsigned k);
void AstRental_ReserveShovelTreasure(unsigned k, bool carry);
void AstRental_BeginSword(void);
void AstRental_SpawnDigPrize(int source_slot, bool carry);
bool AstRental_ClaimShovelTreasure(void);
bool AstRental_TryPay(uint16_t price);
typedef enum AstRentalPurchaseResult {
  kAstRentalPurchased, kAstRentalInsufficient, kAstRentalAlreadyOwned,
} AstRentalPurchaseResult;
// Execute accepted-offer transaction; the NPC caller owns availability,
// successful shovel dialogue and rejection feedback.
AstRentalPurchaseResult AstRental_Purchase(unsigned k, unsigned item);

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

// Original scene selectors and timed dialogue/actor cue schedules.
typedef struct AstEndingSpawn {
  uint16_t x, y, arg;
  uint8_t source, type;
} AstEndingSpawn;
typedef struct AstEndingTables {
  uint16_t room[16], ticks[16];
  uint8_t direction[16], gfx[16], palette[16];
  uint16_t long_hide[7], long_show[7], long_message[7];
  uint16_t short_show[2][3], short_hide[2][3], short_message[6], actor_time[10];
  uint8_t spawn_count[16], effect_pflags;
  AstEndingSpawn spawn[16][3];
} AstEndingTables;
bool AstBroadcast_ExtractEndingTables(const uint8_t *rom, size_t size, AstEndingTables *out);
// Isolated selection bodies; not the world loader or actor setup.
bool AstBroadcast_EndingSceneSelect(uint8_t *ram, const AstEndingTables *tables);
bool AstBroadcast_EndingSceneGraphics(uint8_t *ram, const AstEndingTables *tables, uint8_t *palette);
typedef enum AstEndingAction {
  kAstEndingUnsupported, kAstEndingNone, kAstEndingRender, kAstEndingInitialize,
  kAstEndingActor76First, kAstEndingActor16First, kAstEndingActor76Second, kAstEndingActor16Second,
  kAstEndingActorEffect, kAstEndingActorPair, kAstEndingActor62,
} AstEndingAction;
// At original $9C:CF13 after world loading. The shared actor pool is not
// reset here; the original caller owns that operation.
bool AstBroadcast_EndingSpawnSceneActors(const AstEndingTables *tables);
// After the original common loader returns, restore its caller's submodule.
// If loading completed, initialize actors and the transition tail.
bool AstBroadcast_EndingSceneAfterLoad(const AstEndingTables *tables, uint8_t saved_submodule);
// Consume verified actor cues; false for dialogue or unavailable dependencies.
bool AstBroadcast_EndingApplyActorCue(const AstEndingTables *tables, AstEndingAction action);
// Only the timed submodules. Non-None actions require the actual renderer
// or actor consumer before continuing. No live dispatcher integration yet.
AstEndingAction AstBroadcast_EndingTimedStep(uint8_t *ram, const AstEndingTables *tables, const AstBroadcastIo *io);

// Shared original save data effects. Caller supplies the existing 12 KiB
// BS-X SRAM view and 128 KiB WRAM. Returns the wrapping checksum.
uint16_t AstBroadcast_CommitWorkingSave(uint8_t *ram, uint8_t *sram);
typedef struct AstEndingExitProgram { uint8_t code[64]; } AstEndingExitProgram;
bool AstBroadcast_ExtractEndingExit(const uint8_t *rom, size_t size, AstEndingExitProgram *out);
// Terminal submodule $24 only. Requires an explicit register-write sink;
// success means the host must stop gameplay and persist the working save.
// Stops at the original WRAM jump, before the BS-X mapper/BIOS continuation.
bool AstBroadcast_EndingCommit(uint8_t *ram, uint8_t *sram, size_t sram_size,
                               const AstEndingExitProgram *program, const AstBroadcastIo *io);

#endif
