#ifndef AST_SPC_COMMAND_TIMING_H
#define AST_SPC_COMMAND_TIMING_H

#include <stdbool.h>
#include <stdint.h>
#include <assert.h>

// Include spc_player.h first. Original AST routine-entry to RTS cycles,
// DSP writes at reference instruction starts. No production timing policy.
// 32 writes cover the finite original command chains in the tested banks.
// Unsupported/unbounded chains return false, never an estimated cost.
typedef struct AstSpcCommandTiming {
  unsigned cycles, count;
  unsigned writes[32];
} AstSpcCommandTiming;

static inline bool AstSpcCommand_Write(AstSpcCommandTiming *t, unsigned offset) {
  if (t->count == 32) return false;
  t->writes[t->count++] = t->cycles + offset;
  return true;
}

// $130E through RTS. The optional second voice is selected from the
// original bank's chaining table, not from a list of known sound IDs.
static inline void AstSpcTiming_Port1Play(const SpcPlayer *p, uint8_t cmd, AstSpcCommandTiming *t) {
  assert(cmd && cmd < 128 && t->count <= 30);
  AstSpcCommand_Write(t, 56);
  if (p->ram[0x1800 + cmd - 1]) {
    AstSpcCommand_Write(t, 134);
    t->cycles += 187;
  } else t->cycles += 89;
}

static inline AstSpcCommandTiming AstSpcTiming_Port1Command(const SpcPlayer *p) {
  AstSpcCommandTiming t = {0};
  uint8_t cmd = p->new_value_from_snes[1];
  if (!cmd) t.cycles = 12;
  else if (cmd & 128) t.cycles = p->port1_active ? 29 : 24;
  else if (cmd == 5 && !p->port1_active) t.cycles = 28;
  else {
    t.cycles = cmd == 5 ? 25 : 19;
    AstSpcTiming_Port1Play(p, cmd, &t);
  }
  return t;
}

// $144C with no active scan, or the terminal fade step (which returns
// directly after restarting ambience). Nonterminal active scans are not
// yet modeled by this component.
static inline bool AstSpcTiming_Port1IdleScan(const SpcPlayer *p, AstSpcCommandTiming *t) {
  *t = (AstSpcCommandTiming){0};
  if (p->port1_counter == 1) {
    t->cycles = 34;
    AstSpcTiming_Port1Play(p, 5, t);
    t->cycles += 11;
    return true;
  }
  if (p->port1_active) return false;
  if (!p->port1_counter) t->cycles = 26;
  else {
    for (unsigned i = 0; i < 4; ++i) AstSpcCommand_Write(t, 44 + i * 29);
    t->cycles = 162;
  }
  return true;
}

// $13BA / $13C1. The two ports share the same allocation/command costs.
// Track the small semantic allocation state across chained commands.
// Duplicate voice search precedes the first-free scan, each with its own
// branch cost. Echo disabling depends on the music flag and live masks.
static inline bool AstSpcTiming_PortCommand(const SpcPlayer *p, unsigned port, AstSpcCommandTiming *t) {
  assert(port == 2 || port == 3);
  *t = (AstSpcCommandTiming){0};
  uint8_t cmd = p->new_value_from_snes[port];
  if (!(cmd & 63)) { t->cycles = 12; return true; }
  uint8_t owned = port == 2 ? p->port2_active : p->port3_active;
  uint8_t occupied = p->is_chan_on, echo = p->reg_EON, echo_mask = p->sfx_channels_echo_mask2;
  uint8_t ids[8];
  for (unsigned i = 0; i < 8; ++i) ids[i] = p->channel[i].sfx_which_sound + p->channel[i].sfx_pan;
  t->cycles = 9;
  for (unsigned chain = 0; chain < 32; ++chain) {
    if (occupied == 255) { t->cycles += 16; return true; }
    t->cycles += 17 + 26; // full-mask test, CALL, allocator setup
    int voice;
    for (voice = 7; voice >= 0; --voice) {
      unsigned bit = 1u << voice;
      if ((owned & bit) && ids[voice] == cmd) { t->cycles += 38; break; }
      t->cycles += 25 + ((owned & bit) ? 15 : 0) - (voice == 0 ? 2 : 0);
    }
    if (voice < 0) {
      t->cycles += 4 + 13; // jump to free-voice scan and initialize it
      for (voice = 7; voice >= 0 && (occupied & (1u << voice)); --voice) t->cycles += 20;
      assert(voice >= 0);
      t->cycles += 7;
    }
    unsigned bit = 1u << voice;
    occupied |= bit;
    unsigned sound = cmd & 63;
    unsigned flag = p->ram[(port == 2 ? 0x18dc : 0x19d8) + sound];
    t->cycles += 34;
    if (flag) { echo_mask |= occupied; t->cycles += 7; }
    // $12C6 through RTS, including optional DSP EON write.
    if (!(p->port_to_snes[0] & 16)) t->cycles += 10;
    else if (echo_mask & bit) t->cycles += 18;
    else { t->cycles += 25; goto allocated; }
    if (echo & bit) {
      if (!AstSpcCommand_Write(t, 37)) return false;
      echo ^= bit;
      t->cycles += 36;
    }
    t->cycles += 16;
allocated:
    // Remaining command body writes KOF then follows the bank chain.
    if (!AstSpcCommand_Write(t, 74)) return false;
    t->cycles += 100;
    owned |= bit;
    ids[voice] = cmd;
    cmd = p->ram[(port == 2 ? 0x189d : 0x1999) + sound];
    if (!cmd) { t->cycles += 7; return true; }
    t->cycles += 4;
  }
  return false;
}

#endif
