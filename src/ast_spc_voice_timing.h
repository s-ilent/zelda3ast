#ifndef AST_SPC_VOICE_TIMING_H
#define AST_SPC_VOICE_TIMING_H
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
// All offsets are instruction-start relative to the routine entry; include RTS.
typedef struct AstSpcVoiceTiming { unsigned cycles, writes[4], count; } AstSpcVoiceTiming;
static inline AstSpcVoiceTiming AstSpcTiming_Volume(uint8_t phase, bool masked) {
  unsigned left = 2 * !!(phase & 0x80), right = 2 * !!(phase & 0x40);
  AstSpcVoiceTiming t = {300 + left + right - 16 * masked, {120 + left, 262 + left + right}, masked ? 0 : 2};
  return t;
}
static inline AstSpcVoiceTiming AstSpcTiming_Pitch(uint16_t pitch, bool masked) {
  unsigned note = pitch >> 8, extra = 0;
  if (note >= 0x34) { pitch += note - 0x34; extra = 1; }
  else if (note < 0x13) { pitch += (uint8_t)((note - 0x13) * 2) - 256; extra = 12; }
  unsigned shifts = (uint8_t)(6 - ((pitch >> 8) & 0x7f) / 12);
  unsigned cost = 335 + extra + 14 * shifts;
  AstSpcVoiceTiming t = {cost - 16 * masked, {cost - 46, cost - 10}, masked ? 0 : 2};
  return t;
}
static inline void AstSpcTiming_AppendVoice(AstSpcVoiceTiming *r, AstSpcVoiceTiming t) {
  for (unsigned i = 0; i < t.count; ++i) { assert(r->count < 4); r->writes[r->count++] = r->cycles + t.writes[i]; }
  r->cycles += t.cycles;
}
// Requires SpcPlayer/Channel definitions from spc_player.h. Tremolo is not
// implemented in the current native pan/sweep path; refuse that workload.
static inline AstSpcVoiceTiming AstSpcTiming_PanSweep(const SpcPlayer *p, const Channel *c) {
  assert(!c->tremolo_depth);
  bool masked = !!(p->cur_chan_bit & p->is_chan_on);
  AstSpcVoiceTiming r = {44, {0}, 0};
  if (c->pan_num_ticks) {
    r.cycles += 133 + 26 * !!(c->pan_add_per_tick & 0x8000);
    AstSpcTiming_AppendVoice(&r, AstSpcTiming_Volume(c->pan_flag_with_phase_invert, masked));
  }
  r.cycles += 61;
  uint16_t pitch = c->pitch;
  bool write_pitch = false;
  if (c->pitch_slide_length) {
    if (c->pitch_slide_delay_left) r.cycles += 6;
    else {
      r.cycles += 133 + 26 * !!(c->pitch_add_per_tick & 0x8000);
      pitch += p->main_tempo_accum * (int16_t)c->pitch_add_per_tick / 256;
      write_pitch = true;
    }
  }
  if (c->vib_depth) {
    if (c->vibrato_delay_ticks != c->vibrato_hold_count) r.cycles += 11;
    else {
      uint8_t wave = (p->main_tempo_accum * c->vibrato_rate >> 8) + c->vibrato_count;
      int t = wave << 2;
      t ^= (t & 0x100) ? 0xff : 0;
      int add = c->vib_depth >= 0xf1 ? (uint8_t)t * (c->vib_depth & 15) : (uint8_t)t * c->vib_depth >> 8;
      r.cycles += 111 + 13 * !!(wave & 0x80);
      pitch += wave & 0x80 ? -add : add;
      write_pitch = true;
    }
  }
  if (write_pitch) AstSpcTiming_AppendVoice(&r, AstSpcTiming_Pitch(pitch, masked));
  return r;
}
#endif
