#ifndef AST_SPC_TIMING_H
#define AST_SPC_TIMING_H

#include <assert.h>
#include <stdint.h>

// Native timing components for the original AST driver. Times refer to the
// reference APU's instruction-start convention, not physical SPC bus edges.
// No host scheduling policy is selected here. In particular, the variable
// music/SFX body costs must be modeled before replacing the 64-sample cadence.
enum { kAstSpcTimerPeriod = 2048, kAstSpcWaitPollCycles = 8 };

typedef struct AstSpcTimerRead {
  uint64_t elapsed; // cycles from the previous successful $0873 read
  uint16_t phase;   // cycles until the next timer increment (0..2047)
  uint8_t count;    // nonzero four-bit counter at the next successful read
} AstSpcTimerRead;

// At the instruction-start read the counter is cleared, then the timer is
// advanced. phase=0 means an increment occurs in the same cycle AFTER the
// read. body_cycles ends at the first return to $0873. A wrapped zero counter
// must wait as well; it is not equivalent to a saturated counter of 15.
static inline AstSpcTimerRead AstSpcTiming_NextRead(uint16_t phase, uint32_t body_cycles) {
  assert(phase < kAstSpcTimerPeriod && body_cycles >= 6);
  uint64_t elapsed = body_cycles;
  uint64_t ticks = (elapsed + kAstSpcTimerPeriod - 1 - phase) / kAstSpcTimerPeriod;
  if (!(ticks & 15)) {
    uint64_t until = phase + ticks * kAstSpcTimerPeriod - elapsed + 1;
    elapsed += (until + kAstSpcWaitPollCycles - 1) / kAstSpcWaitPollCycles * kAstSpcWaitPollCycles;
    ++ticks;
  }
  AstSpcTimerRead r = {elapsed, (uint16_t)(phase + ticks * kAstSpcTimerPeriod - elapsed), (uint8_t)(ticks & 15)};
  assert(r.phase < kAstSpcTimerPeriod && r.count);
  return r;
}

typedef struct AstSpcFooterTiming {
  uint16_t cycles;    // $0844 through return to $0873
  uint16_t writes[10]; // relative instruction-start offsets of DSP writes
  uint8_t count;
} AstSpcFooterTiming;

// Original $0844-$0872: five unconditional writes, optional FLG, then
// four echo writes only when the echo delay is stable. A valid EDL is 0..15.
// The loop scans all ten slots even when skipping a write; include the
// final shorter DBNZ and the key-mask clear / feedback-register instructions.
// Write order is the same as native Spc_Loop_Part1.
static inline AstSpcFooterTiming AstSpcTiming_Footer(uint8_t stored, uint8_t edl) {
  assert(edl < 16);
  AstSpcFooterTiming r = {0, {0}, 0};
  unsigned at = 2; // MOV Y,#10
  for (unsigned i = 0; i < 5; ++i) {
    r.writes[r.count++] = at + 28;
    at += 39;
  }
  if (stored & 0x80) {
    at += 19;
  } else {
    r.writes[r.count++] = at + 31;
    at += 42;
  }
  for (unsigned i = 0; i < 4; ++i) {
    if (stored == edl) {
      r.writes[r.count++] = at + 39;
      at += 50;
    } else {
      at += 22;
    }
  }
  r.cycles = at - 2 + 29;
  return r;
}

// Exact dispatch overhead outside the variable native handlers. A true
// branch enters the corresponding handler at $0883/$08C2; false skips it.
static inline unsigned AstSpcTiming_SfxPrefix(uint8_t accum, uint8_t ticks) {
  return 34 - 2 * (accum + (uint8_t)(ticks * 0x38) >= 256);
}
static inline unsigned AstSpcTiming_MusicPrefix(uint8_t accum, uint8_t tempo, uint8_t ticks) {
  return 29 - 2 * (accum + (uint8_t)(ticks * tempo) >= 256);
}
// $08E6-$0901, including RTS but not the caller's CALL. Assumes a
// stable input across the two consecutive hardware reads, as in the
// current native input snapshot. A changing external port can retry.
static inline unsigned AstSpcTiming_ReadPort(uint8_t input) {
  return 53 + 2 * (input != 0);
}
// $0883-$08B7, excluding the nine called routine bodies but including
// all CALLs, X loads, current-channel clear and echo maintenance. The
// echo fraction is its value before the increment in this phase.
static inline unsigned AstSpcTiming_SfxDispatch(uint8_t stored, uint8_t edl, uint8_t fraction) {
  return stored == edl ? 93 : ((fraction + 1) & 1) ? 106 : 108;
}
// $08C2-$0844, excluding music and port-read routine bodies.
enum { kAstSpcMusicDispatch = 21 };
// $08CD-$0844 when a song is active and no music tick occurs, excluding
// each called pan/sweep body. Includes eight channel tests, branches,
// the final shorter branch, and the jump to the footer.
static inline unsigned AstSpcTiming_PanDispatch(unsigned active_channels) {
  assert(active_channels <= 8);
  return 173 + 6 * active_channels;
}
// The non-music branch with no current song ($08CD-$08E3).
enum { kAstSpcIdleMusicTail = 10 };

#endif
