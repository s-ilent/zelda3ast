#include "ast_broadcast.h"
#include <assert.h>
#include "sprite.h"
#include "ancilla.h"
#include "player.h"
#include <string.h>
#include "variables.h"
#include "load_gfx.h"
#include "hud.h"
#include "zelda_rtl.h"
#include "misc.h"

static uint16_t ReadWord(const uint8_t *p) {
  return p[0] | (uint16_t)p[1] << 8;
}

static void WriteWord(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}

static void ReadPacket(uint8_t *ram, const AstBroadcastIo *io) {
  if (io->read(io->context, 0x2193) & 12)
    return;
  for (unsigned i = 0; i < 5; i++)
    io->read(io->context, 0x2192);
  if (io->read(io->context, 0x2192) != 1 ||
      io->read(io->context, 0x2192) != 1)
    return;
  // These three bytes are ORed, not checked with short circuiting.
  uint8_t reserved = io->read(io->context, 0x2192);
  reserved |= io->read(io->context, 0x2192);
  reserved |= io->read(io->context, 0x2192);
  if (reserved)
    return;
  io->read(io->context, 0x2192);
  uint8_t minute = io->read(io->context, 0x2192);
  if (minute != ram[0x1ffff])
    WriteWord(ram + 0x1fffa, 3660);
  ram[0x1ffff] = minute;
  ram[0x1fff9] = io->read(io->context, 0x2192);
  io->read(io->context, 0x2192);
  ram[0x1fff2] = io->read(io->context, 0x2192);
  ram[0x1fff1] = io->read(io->context, 0x2192);
  io->read(io->context, 0x2192);
  ram[0x1fff0] = io->read(io->context, 0x2192);
  if (!ram[0x1fffc]) {
    WriteWord(ram + 0x1fffa, 3660);
    ram[0x1fffc] = 1;
  }
}

void AstBroadcast_PollClock(uint8_t *ram, const AstBroadcastIo *io) {
  assert(ram && (!io || (io->read && io->write)));
  if (io && io->read(io->context, 0x2190)) {
    uint16_t transmission = io->read(io->context, 0x218e);
    transmission |= (uint16_t)io->read(io->context, 0x218f) << 8;
    if (transmission == ReadWord(ram + 0x1fff7)) {
      ReadPacket(ram, io);
      // The original acknowledges a matching transmission even if rejected.
      io->write(io->context, 0x2191, 1);
      io->write(io->context, 0x2192, 1);
    }
  }
  uint16_t ticks = ReadWord(ram + 0x1fffa) - 1;
  if (!ticks) {
    // 65816 long word access at $7F:FFFF crosses to $80:0000,
    // the low WRAM mirror, not past the native 128 KiB array.
    uint16_t minute = (ram[0x1ffff] | (uint16_t)ram[0] << 8) + 1;
    ram[0x1ffff] = (uint8_t)minute;
    ram[0] = (uint8_t)(minute >> 8);
    WriteWord(ram + 0x1fffc, 0);
    ticks = 3600;
  }
  WriteWord(ram + 0x1fffa, ticks);
}

static uint32_t ReplayReadPoll(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// A clock-shaped payload can reach the decoder only on the selected channel.
static bool ReplayInvalidClock(uint8_t status, const uint8_t *p) {
  return !(status & 12) && p[5] == 1 && p[6] == 1 && !(p[7] | p[8] | p[9]) &&
         (p[11] >= 60 || p[12] >= 24);
}

bool AstBroadcastReplay_Init(AstBroadcastReplay *out, const uint8_t *bytes, size_t size) {
  if (!out || !bytes || size < kAstBroadcastReplayHeader ||
      memcmp(bytes, "ASTPKT1\n", 8) ||
      (bytes[8] != kAstBroadcastSynthetic && bytes[8] != kAstBroadcastReconstruction) ||
      bytes[9] < 1 || bytes[9] > 4 ||
      (size - kAstBroadcastReplayHeader) % kAstBroadcastReplayRecord) return false;
  size_t count = (size - kAstBroadcastReplayHeader) / kAstBroadcastReplayRecord;
  if (count > kAstBroadcastReplayMaxRecords) return false;
  uint32_t last = 0;
  for (size_t i = 0; i < count; i++) {
    const uint8_t *r = bytes + kAstBroadcastReplayHeader + i * kAstBroadcastReplayRecord;
    uint32_t poll = ReplayReadPoll(r);
    if (i && poll <= last) return false;
    last = poll;
    const uint8_t *p = r + 7;
    // The original accepts arbitrary time bytes. A playable replay must not
    // supply an out-of-range minute to the 60-entry native schedule. Rejected
    // packets remain legal fixtures, including arbitrary rejected payloads.
    // Foreign transmissions are opaque to this receiver. Preserve all bytes.
    if (ReadWord(r + 4) == ReadWord(bytes + 10) && ReplayInvalidClock(r[6], p)) return false;
  }
  AstBroadcastReplay result = {0};
  result.data = bytes + kAstBroadcastReplayHeader;
  result.count = count;
  result.kind = bytes[8]; result.episode = bytes[9];
  result.channel = ReadWord(bytes + 10);
  *out = result;
  return true;
}

static uint8_t ReplayRead(void *context, uint16_t address) {
  AstBroadcastReplay *r = context;
  switch (address) {
  case 0x2190: return r->pending ? 0x80 : 0;
  case 0x218e: return (uint8_t)r->transmission;
  case 0x218f: return (uint8_t)(r->transmission >> 8);
  case 0x2193: return r->status;
  case 0x2192:
    assert(r->pending && r->cursor < sizeof(r->packet));
    return r->packet[r->cursor++];
  case 0x2197: return r->radio_control;
  default: abort();
  }
}

static void ReplayWrite(void *context, uint16_t address, uint8_t value) {
  AstBroadcastReplay *r = context;
  switch (address) {
  case 0x2191:
    assert(value == 1 && r->pending && !r->ack_started);
    r->ack_started = true;
    break;
  case 0x2192:
    assert(value == 1 && r->pending && r->ack_started);
    r->ack_started = r->pending = false;
    r->acknowledged++;
    break;
  case 0x2197: r->radio_control = value; break;
  default: abort();
  }
}

AstBroadcastIo AstBroadcastReplay_Io(AstBroadcastReplay *replay) {
  assert(replay && replay->data);
  AstBroadcastIo io = {replay, ReplayRead, ReplayWrite};
  return io;
}

void AstBroadcastReplay_Poll(AstBroadcastReplay *r, uint8_t *ram) {
  assert(r && r->data && ram && !r->ack_started);
  if (r->next < r->count) {
    const uint8_t *p = r->data + r->next * kAstBroadcastReplayRecord;
    assert(ReplayReadPoll(p) >= r->polls);
    if (ReplayReadPoll(p) == r->polls) {
      if (r->pending) r->superseded++;
      r->transmission = ReadWord(p + 4);
      r->status = p[6]; r->cursor = 0;
      memcpy(r->packet, p + 7, sizeof(r->packet));
      r->pending = true;
      r->next++; r->offered++;
    }
  }
  // Explicit replay is configured for a selected channel at boot. If a caller
  // retunes the WRAM receiver outside that contract, never feed a formerly
  // foreign out-of-domain clock value into the native schedule.
  if (r->pending && r->transmission == ReadWord(ram + 0x1fff7) &&
      ReplayInvalidClock(r->status, r->packet)) abort();
  AstBroadcastIo io = AstBroadcastReplay_Io(r);
  AstBroadcast_PollClock(ram, &io);
  r->polls++;
}

void AstBroadcast_TickTemporaryPowers(void) {
  assert(ZeldaAstOriginalCampaign());
  for (unsigned off = 0x1e72; off <= 0x1e74; off += 2) {
    uint16_t ticks = ReadWord(g_ram + off);
    if (ticks) WriteWord(g_ram + off, ticks - 1);
  }
  if (ReadWord(g_ram + 0x1e72) == 1) {
    // While an item action owns the original $037A word, retry next frame.
    WriteWord(g_ram + 0x1e72, 2);
    if (ReadWord(g_ram + 0x37a) != 1) {
      WriteWord(g_ram + 0x1e72, 0);
      g_ram[0xf404] &= ~1;
      g_ram[0xf349] = 0;
      WriteWord(g_ram + 0x1e70, 0);
      WriteWord(g_ram + 0x2b9, 0);
      Hud_AstTemporaryItemExpired();
    }
  }
  if (ReadWord(g_ram + 0x1e74) == 1) {
    // The original leaves one tick here and clears the saved byte only.
    // Decompression and palette reload occur before gameplay dispatch.
    g_ram[0xf359] = g_ram[0xf422];
    g_ram[0xf422] = 0;
    ZeldaAstRestoreSwordGraphics();
  }
}

// Rental records are indexed by the original room/treasure selector, not
// ALTTP's digging-game state. All four rooms share this original mechanic.
static struct {
  bool ready;
  uint8_t shop_room[4], shop_mask[4], screen[16], screen_mask[16];
  uint16_t position[16], dig_jump[8];
  uint8_t dig_item[2], dig_xvel[2], dig_xoffset[2];
} ast_rental;

static const uint8_t *RentalBank(const uint8_t *rom, unsigned address, unsigned size) {
  if (address < 0x8000 || address > 0x10000 - size) return NULL;
  return rom + 31 * 32768u + address - 0x8000;
}

bool AstRental_Configure(const uint8_t *rom, size_t size, unsigned week) {
  ast_rental.ready = false;
  if (!rom || size != 0x100000 || week < 1 || week > 4) return false;
  static const unsigned check[] = {0xc311, 0xc8bf, 0xd003, 0xcab7};
  const uint8_t *p = RentalBank(rom, check[week - 1], 0x6f);
  const uint8_t *claim = RentalBank(rom, check[week - 1] - 0x51, 0x4d);
  if (!p || !claim || memcmp(p, "\x8b\x4b\xab\x9e\x90\x0d\xa0\x00\xa5\xa0\xd9", 11) ||
      memcmp(p + 0x16, "\xaf\xd5\xf2\x7e\x39", 5) ||
      memcmp(claim, "\x8b\x4b\xab\xa0\x1e\xad\x8a\x00\xd9", 9) ||
      memcmp(claim + 0x1c, "\x19", 1) || claim[0x1f] != 0x9f ||
      claim[0x2a] != 0xb9 || ReadWord(claim + 0x2b) != ReadWord(p + 0x1b)) return false;
  const uint8_t *rooms = RentalBank(rom, ReadWord(p + 11), 4);
  const uint8_t *masks = RentalBank(rom, ReadWord(p + 0x1b), 4);
  const uint8_t *screens = RentalBank(rom, ReadWord(claim + 9), 32);
  const uint8_t *screen_masks = RentalBank(rom, ReadWord(claim + 0x1d), 32);
  const uint8_t *dig = RentalBank(rom, check[week - 1] - 0x10b, 0xb6);
  if (!dig || memcmp(dig, "\xc2\x20\xad\x70\x1e\xf0\x24\x3a\x0a\xa8", 10) ||
      dig[0x10] != 0xd9 || ReadWord(dig + 0x11) != ReadWord(claim + 9) ||
      dig[0x18] != 0xd9 || dig[0x26] != 0x39 || ReadWord(dig + 0x27) != ReadWord(claim + 0x1d) ||
      memcmp(dig + 0x2d, "\x22\xd7\xb9\x8d\x29\x07\xa8\x22\x01\x88\x80", 11) ||
      dig[0x50] != 0xad || dig[0x55] != 0xad || dig[0x6c] != 0xbd || dig[0x89] != 0x7d) return false;
  const uint8_t *positions = RentalBank(rom, ReadWord(dig + 0x19), 32);
  const uint8_t *item0 = RentalBank(rom, ReadWord(dig + 0x51), 1);
  const uint8_t *item1 = RentalBank(rom, ReadWord(dig + 0x56), 1);
  const uint8_t *vel = RentalBank(rom, ReadWord(dig + 0x6d), 2);
  const uint8_t *xoff = RentalBank(rom, ReadWord(dig + 0x8a), 2);
  if (!rooms || !masks || !screens || !screen_masks || !positions || !item0 || !item1 || !vel || !xoff) return false;
  for (unsigned i = 0; i < 8; i++) ast_rental.dig_jump[i] = ReadWord(dig + 0x38 + 2*i);
  ast_rental.dig_item[0] = *item0; ast_rental.dig_item[1] = *item1;
  memcpy(ast_rental.dig_xvel, vel, 2); memcpy(ast_rental.dig_xoffset, xoff, 2);
  for (unsigned i = 0; i < 4; i++) {
    if (!masks[i] || (masks[i] & (masks[i] - 1))) return false;
    ast_rental.shop_room[i] = rooms[i];
    ast_rental.shop_mask[i] = masks[i];
  }
  for (unsigned i = 0; i < 16; i++) {
    if (screens[2*i+1] || screen_masks[2*i+1]) return false;
    ast_rental.position[i] = ReadWord(positions + 2*i);
    ast_rental.screen[i] = screens[2*i];
    ast_rental.screen_mask[i] = screen_masks[2*i];
  }
  ast_rental.ready = true;
  return true;
}

// Original W1 $9F:C311. Carry is eligibility, and the selected shop number
// is also written to the sprite's A field. The purchase caller owns fees.
bool AstRental_CheckShovelShop(unsigned k) {
  assert(ZeldaAstOriginalCampaign() && ast_rental.ready && k < 16);
  sprite_A[k] = 0;
  for (unsigned i = 0; i < 4; i++) {
    if (BYTE(dungeon_room_index) != ast_rental.shop_room[i]) continue;
    if (g_ram[0xf2d5] & ast_rental.shop_mask[i]) return false;
    sprite_A[k] = i + 1;
    return true;
  }
  return false;
}

// Original W1 $9F:C33B: reserve one of four locations for the selected
// shop. The item's receipt and rental timer are set by the purchase caller.
void AstRental_ReserveShovelTreasure(unsigned k, bool carry) {
  assert(ZeldaAstOriginalCampaign() && ast_rental.ready && k < 16 &&
         sprite_A[k] >= 1 && sprite_A[k] <= 4 && Sprite_AstHasCounterSource());
  g_ram[0xf404] |= 1;
  unsigned choice = Sprite_AstRandom(&carry) & 3;
  g_ram[0] = choice;
  unsigned index = (sprite_A[k] - 1) * 4 + choice;
  g_ram[0x2b9] = index;
  g_ram[0x1e70] = index + 1;
  sprite_A[k] = 1;
}

// Original W1 $9F:C368. Preserve the old sword before the normal item
// receipt changes it. This does not charge rupees or grant the new sword.
void AstRental_BeginSword(void) {
  assert(ZeldaAstOriginalCampaign());
  WriteWord(g_ram + 0x1e74, 36000);
  WriteWord(g_ram + 0x1e88, 1);
  g_ram[0xf422] = g_ram[0xf359];
}

// Original $86:F233. The high *byte* determines whether the 16-bit
// low word is sufficient; debit carries/borrows through the full high word.
// Reusable by every original shop, not the ALTTP 16-bit rupee helper.
bool AstRental_TryPay(uint16_t price) {
  assert(ZeldaAstOriginalCampaign());
  WriteWord(g_ram, price);
  unsigned low = ReadWord(g_ram + 0xf360);
  if (!g_ram[0xf362] && low < price) return false;
  WriteWord(g_ram + 0x2b4, price);
  WriteWord(g_ram + 0xf360, low - price);
  WriteWord(g_ram + 0xf362, ReadWord(g_ram + 0xf362) - (low < price));
  return true;
}

// Accepted offers only: the rental NPC owns offer availability, dialogue
// and rejected-offer feedback. Execute the original purchase transaction
// and the existing item receipt, rather than changing equipment directly.
AstRentalPurchaseResult AstRental_Purchase(unsigned k, unsigned item) {
  assert(ZeldaAstOriginalCampaign() && ast_rental.ready && k < 16 &&
         ((item >= 1 && item <= 3) || item == 0x13));
  if (item == 0x13 && g_ram[0xf349] == 1) return kAstRentalAlreadyOwned;
  if (!AstRental_TryPay(100)) return kAstRentalInsufficient;
  if (item == 0x13) AstRental_CheckShovelShop(k);
  else AstRental_BeginSword();
  item_receipt_method = 0;
  ZeldaAstReceiveItem(item, 0);
  if (item == 0x13) {
    // Original receive-item returns with CLC; the following LDA leaves
    // carry untouched before the reservation's RNG reads it.
    if (sprite_A[k]) AstRental_ReserveShovelTreasure(k, false);
    WriteWord(g_ram + 0x1e72, 36000);
  }
  sprite_state[k] = 0;
  return kAstRentalPurchased;
}

// Original W1 $9F:C19E -> $9F:C206. The shovel dirt allocator leaves
// its slot in X and carry set on allocation failure. Compare the actual
// selected site and persistent screen bit before consuming the original RNG.
void AstRental_SpawnDigPrize(int source_slot, bool carry) {
  assert(ZeldaAstOriginalCampaign() && ast_rental.ready);
  unsigned selected = ReadWord(g_ram + 0x1e70);
  uint8_t item = 0;
  if (selected) {
    if (selected > 16) Die("Invalid original AST dig selector");
    unsigned i = selected - 1, screen = BYTE(overworld_screen_index);
    carry = screen >= ast_rental.screen[i];
    if (screen == ast_rental.screen[i]) {
      carry = word_7E04B2 >= ast_rental.position[i];
      if (word_7E04B2 == ast_rental.position[i] &&
          !(ReadWord(g_ram + 0xf2c0 + overworld_screen_index) & ast_rental.screen_mask[i]))
        item = 0xeb;
    }
  }
  if (!item) {
    unsigned choice = Sprite_AstRandom(&carry) & 7;
    WriteWord(g_ram, ast_rental.dig_jump[choice]);
    g_ram[2] = 0x9f; g_ram[3] = choice;
    if (choice >= 4) return;
    item = ast_rental.dig_item[choice != 0];
  }
  // The ROM does not check its failed sprite allocator result and writes
  // outside the logical sprite arrays. Do not perform an unchecked write.
  if (source_slot < 0 || source_slot >= 5) Die("Original AST dig prize source slot unavailable");
  int j = Sprite_AstSpawnScripted(source_slot, item);
  if (j < 0) Die("Original AST dig prize sprite allocation failed");
  unsigned dir = link_direction_facing != 4;
  sprite_x_vel[j] = ast_rental.dig_xvel[dir];
  sprite_y_vel[j] = 0;
  sprite_z_vel[j] = 24;
  sprite_stunned[j] = 255;
  sprite_delay_aux4[j] = 48;
  Sprite_SetX(j, (link_x_coord + ast_rental.dig_xoffset[dir]) & ~15);
  Sprite_SetY(j, (link_y_coord + 22) & ~15);
  sprite_floor[j] = 0;
  if (!sound_effect_2) g_ram[0xd] = 0x30;
  SpriteSfx_QueueSfx3WithPan(j, 0x30);
}

// Original W1 $9F:C2C0. Invoked when a buried prize is actually collected;
// the caller owns that collision/award check. Search backwards as on ROM.
bool AstRental_ClaimShovelTreasure(void) {
  assert(ZeldaAstOriginalCampaign() && ast_rental.ready);
  unsigned screen = BYTE(overworld_screen_index);
  for (int i = 15; i >= 0; i--) {
    if (screen != ast_rental.screen[i]) continue;
    unsigned selected = g_ram[0x1e70];
    if (!selected || selected > 16) Die("Invalid AST rental treasure selector");
    g_ram[0xf2c0 + screen] |= ast_rental.screen_mask[i];
    g_ram[0] = ast_rental.shop_mask[(selected - 1) / 4];
    g_ram[0xf2d5] |= g_ram[0];
    g_ram[0xf404] &= ~1;
    g_ram[0x2b9] = g_ram[0x1e70] = 0;
    return true;
  }
  return false;
}

static unsigned EventSlot(unsigned bit) {
  return 2 * (15 - bit);
}

bool AstBroadcast_ActivateEvents(uint8_t *ram, uint16_t mask, uint16_t delay,
                                 AstEventHandler *handler, void *context) {
  WriteWord(ram + 0x4d7, mask);
  WriteWord(ram + 0x4d9, delay);
  for (unsigned bit = 0; bit < 16; bit++) {
    unsigned x = EventSlot(bit);
    bool set = ReadWord(ram + 0x4d7) & 1;
    WriteWord(ram + 0x4d7, ReadWord(ram + 0x4d7) >> 1);
    if (!set) {
      if (!ReadWord(ram + 0x1e20 + x)) {
        WriteWord(ram + 0x1e40 + x, 0);
        WriteWord(ram + 0x1e00 + x, 0);
        WriteWord(ram + 0x1e20 + x, 0);
      }
    } else if (!ReadWord(ram + 0x1e40 + x)) {
      if (!handler(ram, bit, true, context)) return false;
    }
  }
  return true;
}

bool AstBroadcast_UpdateEvents(uint8_t *ram, AstEventHandler *handler, void *context) {
  for (unsigned bit = 0; bit < 16; bit++) {
    unsigned x = EventSlot(bit);
    if (!ReadWord(ram + 0x1e40 + x)) continue;
    uint16_t countdown = ReadWord(ram + 0x1e20 + x);
    if (countdown) WriteWord(ram + 0x1e20 + x, countdown - 1);
    if (!handler(ram, bit, false, context)) return false;
  }
  return true;
}

// Resolve relocated tables from actual original handler operands.
static const uint8_t *Bank8c(const uint8_t *rom, unsigned address, unsigned length) {
  if (address < 0x8000 || address > 0x10000 - length) return NULL;
  return rom + 12 * 32768u + address - 0x8000;
}

bool AstBroadcast_ExtractEventTables(const uint8_t *rom, size_t size, AstEventTables *out) {
  if (!rom || (size != 0x100000 && size != 0x200000 && size != 0x400000) ||
      !out || rom[0xaac] != 0x22 || rom[0xaaf] != 0x8c) return false;
  // The supplied restored mapper relocates the same cartridge byte from
  // $12:5412 to $70:2412. Only full restored images may use that operand;
  // original input checks remain strict. This does not enable restored boot.
  const char *selection_sram = size == 0x100000 ? "\x12\x54\x12" : "\x12\x24\x70";
  const uint8_t *root = Bank8c(rom, ReadWord(rom + 0xaad), 0x57);
  if (!root || root[0x4c] != 0xb9) return false;
  const uint8_t *directory = Bank8c(rom, ReadWord(root + 0x4d), 8);
  if (!directory) return false;
  AstEventTables result = {0};
  // Shared Bombos constructor's indexed byte table is relocated in AST.
  const uint8_t *operand = rom + 8 * 32768u + 0x3140;
  if (operand[0] != 0xb9) return false;
  unsigned bombos = ReadWord(operand + 1);
  if (bombos < 0x8000 || bombos > 0xff00) return false;
  memcpy(result.bombos, rom + 8 * 32768u + bombos - 0x8000, 256);
  unsigned selection_handler = 0;
  for (unsigned ep = 0; ep < 4; ep++) {
    const uint8_t *table = Bank8c(rom, ReadWord(directory + 2 * ep), 64);
    if (!table) return false;
    unsigned selection = ReadWord(table + EventSlot(13));
    if (!ep) {
      selection_handler = selection;
      const uint8_t *handler = Bank8c(rom, selection, 0x43);
      if (!handler || handler[0] != 0xac || ReadWord(handler + 1) != 0x2b2 ||
          handler[3] != 0xb9 || handler[0x10] != 0xaf ||
          memcmp(handler + 0x11, selection_sram, 3) ||
          handler[0x24] != 0xb9) return false;
      const uint8_t *mask = Bank8c(rom, ReadWord(handler + 4), 8);
      const uint8_t *value = Bank8c(rom, ReadWord(handler + 0x25), 20);
      if (!mask || !value) return false;
      for (unsigned i = 0; i < 4; i++) result.selection_mask[i] = ReadWord(mask + 2 * i);
      for (unsigned i = 0; i < 10; i++) result.selection_value[i] = ReadWord(value + 2 * i);
    } else if (selection != selection_handler) return false;
    const uint8_t *stage = Bank8c(rom, ReadWord(table + 32 + EventSlot(7)), 0x1e);
    if (!stage || stage[0] != 0xac || ReadWord(stage + 1) != 0x2b2 ||
        stage[3] != 0xaf || stage[7] != 0xd9) return false;
    const uint8_t *threshold = Bank8c(rom, ReadWord(stage + 8), 8);
    if (!threshold) return false;
    result.stage[ep] = ReadWord(threshold + 2 * ep);
    if (ep < 2) {
      const uint8_t *weather = Bank8c(rom, ReadWord(table + 32 + EventSlot(2)), 0xbd);
      if (!weather || weather[0] != 0x64 || weather[1] != 0 ||
          weather[0x76] != 0xd9 || weather[0x7b] != 0xd9) return false;
      const uint8_t *lo = Bank8c(rom, ReadWord(weather + 0x77), 4);
      const uint8_t *hi = Bank8c(rom, ReadWord(weather + 0x7c), 4);
      if (!lo || !hi) return false;
      result.weather_start[ep] = ReadWord(lo + 2 * ep);
      result.weather_end[ep] = ReadWord(hi + 2 * ep);
      if (result.weather_start[ep] >= result.weather_end[ep] || result.weather_end[ep] > 60)
        return false;
    }
    if (result.stage[ep] >= 60) return false;
  }
  *out = result;
  return true;
}

// Original weather transition uses raw wire module identities. The downstream
// wire $16 module remains a separate, unsupported dispatcher path.
static void UpdateWeather(uint8_t *ram, uint8_t *active, const AstEventTables *tables, unsigned ep) {
  WriteWord(ram, 0);
  unsigned module = ram[0x10], sub = ram[0x11];
  bool enter = false, sound = false;
  if (module == 0x0c || module == 4) return;
  if (module == 5 || module == 7) {
    if (sub) return;
    enter = true;
  } else if (module == 0x0a) {
    if (sub == 7) sound = true;
    else if (sub == 0x0a) {
      unsigned state = ReadWord(ram + 0x200);
      if (state == 7 || state == 8 || state == 9) return;
      sound = true;
    } else if (ram[0x10c] == 5 || ram[0x10c] == 7) enter = true;
  }
  if (enter) {
    WriteWord(ram + 0x4dd, ReadWord(ram + 0x10));
    WriteWord(ram + 0x4df, ReadWord(ram + 0x11));
    WriteWord(ram + 0x10, 0x16);
    sound = true;
  }
  if (sound) WriteWord(ram, 1);
  unsigned minute = ram[0x1ffff];
  uint16_t weather = ReadWord(ram + 0x4db);
  WriteWord(active, 0);
  if (minute >= tables->weather_start[ep] && minute < tables->weather_end[ep]) {
    weather++;
    if (weather == 2 && sound) ram[0x12d] = 1;
  } else {
    if (weather == 2 && sound) ram[0x12d] = 5;
    weather--;
    if (weather & 0x8000) weather = 0;
  }
  WriteWord(ram + 0x4db, weather);
}

bool AstBroadcast_NativeEvent(uint8_t *ram, unsigned bit, bool activation, void *context) {
  const AstEventContext *event = context;
  const AstEventTables *tables = event ? event->tables : NULL;
  unsigned episode = ReadWord(ram + 0x2b2);
  if (episode > 6 || (episode & 1) || bit >= 16) return false;
  episode >>= 1;
  unsigned x = EventSlot(bit), b = 1u << bit;
  // Handler identity, not schedule data. The same four episode dispatch tables
  // occur in each original ROM; the differential probe checks actual targets.
  static const uint16_t generic[] = {0xde11, 0x5650, 0xdc05, 0x5a15};
  static const uint16_t noop[] = {0x0040, 0x8901, 0x0350, 0x8540};
  uint8_t *latch = ram + 0x1e00 + x, *count = ram + 0x1e20 + x, *active = ram + 0x1e40 + x;
  if (activation) {
    if (noop[episode] & b) return true;
    if (bit == 13) {
      if (!tables) return false;
      uint16_t mask = tables->selection_mask[episode];
      bool selected = (ReadWord(ram + 0xf2db) & mask) != 0;
      if (!selected && (!event->sram || event->sram_size < 0x2414)) return false;
      WriteWord(ram + 2, mask);
      if (!selected) {
        // $12:5412 is BS-X battery-backed save memory, not random/open bus.
        unsigned value = tables->selection_value[event->sram[0x2412] % 10] << 5;
        WriteWord(ram, value);
        WriteWord(ram + 0xf2e5, ReadWord(ram + 0xf2e5) | value);
        WriteWord(ram + 0xf2db, ReadWord(ram + 0xf2db) | mask);
      }
      return true;
    }
    if (bit == 1) {
      WriteWord(latch, 1);
      WriteWord(active, ReadWord(active) + 1);
      return true;
    }
    if (bit == 3 || bit == 7) {
      WriteWord(active, 1);
      WriteWord(count, ReadWord(ram + 0x4d9));
      return true;
    }
    if ((generic[episode] & b) || bit == 5 || (bit == 2 && episode < 2) ||
        (bit == 8 && episode == 0)) {
      WriteWord(count, ReadWord(ram + 0x4d9));
      WriteWord(active, ReadWord(active) + 1);
      return true;
    }
    return false;
  }
  if ((noop[episode] & b) || bit == 13) return true;
  if (bit == 1) {
    unsigned module = ram[0x10];
    if (module < 2) return true;
    if (module != 0x17) {
      bool mute = episode == 3 && !(ram[0xf0b5] & 8);
      const AstBroadcastIo *io = event ? event->io : NULL;
      if (mute && io && (!io->read || !io->write)) return false;
      ram[0x1e86] = module;
      ram[0x1e87] = ram[0x11];
      ram[0x10] = 0x17;
      ram[0x11] = 0;
      if (mute && io) io->write(io->context, 0x2197, io->read(io->context, 0x2197) | 0x80);
    }
    WriteWord(active, 0);
    return true;
  }
  if (generic[episode] & b) {
    if (ReadWord(latch) || !ReadWord(count)) {
      WriteWord(latch, 1);
      WriteWord(active, 0);
      WriteWord(count, 0);
    }
    return true;
  }
  if (bit == 3) {
    if (ReadWord(count)) return true;
    unsigned module = ram[0x10];
    if (module != 3 && module != 5 && module != 7) return true;
    if (ram != g_ram || !Sprite_IsAstConfigured()) return false;
    if (Sprite_AstSpawnBroadcastFairy(x) < 0) return true;
    WriteWord(count, 300);
    if (++active[0] == 3) {
      count[0] = 0; // preserve the original high countdown byte
      WriteWord(active, 0);
    }
    return true;
  }
  if (bit == 5) {
    if (ReadWord(count)) return true;
    unsigned state = ram[0x5d];
    if (state == 4 ? !ram[0xf356] :
        (state != 0 && state != 0x11 && state != 0x17 && state != 0x12)) return true;
    if (ram[0x301] & 0xd3) return true;
    unsigned module = ReadWord(ram + 0x10);
    if (module != 7 && !(module == 5 && ram[0x8a] != 0x18) &&
        !(module == 3 && ram[0x40c] != 0xff)) return true;
    bool found = false;
    for (unsigned i = 0; i < 16; i++)
      if (ram[0xdd0+i] && ram[0xe20+i] != 0x6c) { found = true; break; }
    if (!found) return true;
    if (!tables || ram != g_ram) return false;
    ram[0x3a] &= 0x80;
    ram[0x37a] = ram[0x300] = ram[0x30d] = ram[0x5e] = 0;
    // The original cancellation uses an 8-bit STZ at $032B, while
    // the shared native helper clears the full ALTTP word.
    uint8_t swim_high = ram[0x32c];
    Link_CancelDash();
    ram[0x32c] = swim_high;
    ram[0x1e85] = 0;
    if (state == 4) { ram[0x1e85] = 4; ram[0x2e] = 0; }
    bool ether = ram[0x1a] & 1;
    if (ether) ram[0x31d] = 1;
    Ancilla_AstBroadcastSpell(ether, tables->bombos);
    ram[0x5d] = ether ? 8 : 9;
    ram[0x4d] = ram[0x46] = 0;
    WriteWord(active, 0);
    return true;
  }
  if (bit == 7) {
    if (!tables) return false;
    // Unlike weather, this original comparison reads the full cross-bank word.
    uint16_t minute = ram[0x1ffff] | (uint16_t)ram[0] << 8;
    if (minute >= tables->stage[episode] || !ReadWord(count)) {
      WriteWord(ram + 0x1e10, 1);
      WriteWord(count, 2);
    }
    return true;
  }
  if (bit == 2 && episode < 2) {
    if (!tables) return false;
    UpdateWeather(ram, active, tables, episode);
    return true;
  }
  if (episode == 0 && bit == 8) {
    if (ReadWord(count)) return true;
    WriteWord(active, 0);
    unsigned minute = ram[0x1ffff];
    if (minute >= 48 && minute < 53 && !ram[0xf420]) {
      ram[0xf420] = 1;
      ram[0xf421] = ram[0xf36e];
      ram[0xf36e] = 0xa0;
      ram[0xf374] = 0xa0 - ram[0xf36f];
    } else if (minute >= 53 && ram[0xf420]) {
      ram[0xf36e] = ram[0xf421];
      ram[0xf420] = ram[0xf421] = 0;
      if (ram[0xf36f] > ram[0xf36e]) ram[0xf36f] = ram[0xf36e];
    }
    return true;
  }
  return false;
}

// Resolve original item award and episode score pointers from the operands
// of the actual receipt routine, not from the restored ROM layout.
bool AstBroadcast_ExtractScoreTables(const uint8_t *rom, size_t size, AstScoreTables *out) {
  if (!rom || size != 0x100000 || !out) return false;
  const uint8_t *caller = rom + 9 * 32768u + 0x67a;
  if (caller[0] != 0xc2 || caller[1] != 0x20 || caller[2] != 0xbf || caller[5] != 0x8a ||
      caller[6] != 0x22 || caller[9] != 0x8a || caller[10] != 0x22 || caller[13] != 0x8a)
    return false;
  unsigned awards = ReadWord(caller + 3), add = ReadWord(caller + 7), bonus = ReadWord(caller + 11);
  if (awards < 0x8000 || awards > 0x10000 - 0xa2 || add < 0x8000 || add > 0xff9a || awards + 0xa2 + 9 != add || bonus != add + 0x30)
    return false;
  const uint8_t *bank = rom + 10 * 32768u - 0x8000;
  const uint8_t *routine = bank + add;
  if (memcmp(routine, "\x8b\x4b\xab\x5a\x8d\xb4\x02\xad\xb2\x02\x4a\x18\x6d\xb2\x02\xa8\xb9", 17) ||
      routine[19] != 0x85 || routine[20] != 0x0c || routine[21] != 0xb9 ||
      routine[24] != 0x85 || routine[25] != 0x0e || bank[bonus] != 0xe0 || bank[bonus + 1] != 0x6e)
    return false;
  unsigned ptr = ReadWord(routine + 17);
  if (ptr < 0x8000 || ptr > 0xfff3 || ReadWord(routine + 22) != ptr + 2) return false;
  AstScoreTables result = {0};
  for (unsigned i = 0; i < 4; i++) {
    result.slot[i] = ReadWord(bank + ptr + i * 3);
    result.bank_word[i] = ReadWord(bank + ptr + i * 3 + 2);
    if (result.slot[i] != 0xf3f5 + i * 3 || (result.bank_word[i] & 255) != 0x7e) return false;
  }
  for (unsigned i = 0; i < 0x51; i++) result.awards[i] = ReadWord(bank + awards + i * 2);
  *out = result;
  return true;
}

static void AddScoreWord(uint8_t *p, uint16_t award) {
  unsigned sum = ReadWord(p) + (unsigned)award;
  WriteWord(p, sum);
  WriteWord(p + 2, ReadWord(p + 2) + (sum >> 16));
}

bool AstBroadcast_AddEpisodeScore(uint8_t *ram, const AstScoreTables *tables, uint16_t award) {
  if (!ram || !tables) return false;
  unsigned episode = ReadWord(ram + 0x2b2);
  if (episode > 6 || (episode & 1)) return false;
  episode >>= 1;
  WriteWord(ram + 0x2b4, award);
  WriteWord(ram + 0x0c, tables->slot[episode]);
  WriteWord(ram + 0x0e, tables->bank_word[episode]);
  // Original stores 3-byte slots but adds through a 4-byte window.
  AddScoreWord(ram + tables->slot[episode], award);
  return true;
}

bool AstBroadcast_AwardItemScore(uint8_t *ram, const AstScoreTables *tables, unsigned item) {
  if (!tables || item >= 0x51 || !AstBroadcast_AddEpisodeScore(ram, tables, tables->awards[item])) return false;
  if (item == 0x37) {
    // Original 8-bit X loop is do/while, including malformed clock bytes.
    // The scratch word $00 is saved/restored by the original bonus helper.
    uint8_t x = 59 - ram[0x1ffff];
    do { AddScoreWord(ram + ReadWord(ram + 0x0c), 50); } while (!(--x & 0x80));
  }
  return true;
}

bool AstBroadcast_EndingTransitionStep(void) {
  uint8_t *ram = g_ram;
  if (ram[0x10] != 0x17) return false;
  unsigned sub = ram[0x11];
  switch (sub) {
  case 0: // $9C:CAEF: prepare black target and transition counters.
    ram[0x11] += 2;
    WriteWord(ram + 0xc007, 0);
    WriteWord(ram + 0xc009, 0);
    memset(ram + 0xc300, 0, 0x200);
    WriteWord(ram + 0x1e81, 0);
    ram[0xb0] = 0;
    return true;
  case 2: { // $9C:CB59: subtract towards the target for 31 calls.
    unsigned episode = ReadWord(ram + 0x2b2);
    if (episode > 6 || (episode & 1)) return false;
    // The existing shared palette helper implements the exact component
    // subtraction, including wrap. Publish original last-colour scratch.
    unsigned c = ReadWord(ram + 0xc6fe);
    WriteWord(ram + 8, c & 0x1f);
    WriteWord(ram + 0xa, c & 0x3e0);
    WriteWord(ram + 0xc, c & 0x7c00);
    WriteWord(ram + 0xe, 0x200);
    PaletteFilter_RestoreSubtractive(0, 0x200);
    uint16_t count = ReadWord(ram + 0xc007) + 1;
    WriteWord(ram + 0xc007, count);
    if (count == 31) {
      WriteWord(ram + 0xc009, ReadWord(ram + 0xc009) ^ 2);
      WriteWord(ram + 0x11, ReadWord(ram + 0x11) + 2);
      static const uint16_t clear[] = {0x1e86,0x1e87,0x4b,0x28,0x27,0x5d,0xee,0xabd,0x36b,
                                       0xf3ce,0x98,0x1e,0x1f,0x95};
      for (unsigned i = 0; i < sizeof(clear)/sizeof(*clear); i++) ram[clear[i]] = 0;
      memset(ram + 0xdd0, 0, 16); // original $9C:D17B
      memset(ram + 0xc4a, 0, 10); // original $9C:D184
      if (episode == 6) {
        ram[0x11] = 0x26;
        if (ram[0xf0b5] & 8) {
          ram[0x1e8c] = 0;
          ram[0x1e81]++;
          ram[0x11] = 0x30;
        }
      }
    }
    ram[0x15]++;
    return true;
  }
  // Shared INIDISP steps $9C:CC42 and $9C:CC54, not per-scene code.
  case 6: case 0xe: case 0x16: case 0x1e: case 0x28: case 0x32: case 0x3a: case 0x42:
    if (!(ram[0x1a] & 1) && ++ram[0x13] == 15) ram[0x11] += 2;
    return true;
  case 0xa: case 0x12: case 0x1a: case 0x22: case 0x36: case 0x3e:
    if (!(ram[0x1a] & 1) && --ram[0x13] == 0) ram[0x11] += 2;
    return true;
  default:
    return false;
  }
}

// Original ending scene and dialogue schedules. Resolve every data table
// from the actual operand; the caller authenticates the ROM revision.
static const uint8_t *EndingTable(const uint8_t *rom, unsigned bank, unsigned address, unsigned size) {
  if (address < 0x8000 || address > 0x10000 - size) return NULL;
  return rom + (bank & 127) * 32768u + address - 0x8000;
}

static const uint8_t *EndingActorTable(const uint8_t *rom, unsigned operand, unsigned size) {
  const uint8_t *p=EndingTable(rom,0x9c,operand,3);
  return p && p[0]==0xbd ? EndingTable(rom,0x9c,ReadWord(p+1),size) : NULL;
}

static void EndingAddSpawn(AstEndingTables *tables, unsigned scene, unsigned source,
                           unsigned type, uint16_t x, uint16_t y, uint16_t arg) {
  unsigned n=tables->spawn_count[scene]++;
  tables->spawn[scene][n]=(AstEndingSpawn){x,y,arg,source,type};
}

static bool ExtractEndingActors(const uint8_t *rom, AstEndingTables *tables) {
  for(unsigned ep=0;ep<2;ep++) {
    const uint8_t *x=EndingActorTable(rom,ep?0xcfa4:0xcf2e,4);
    const uint8_t *y=EndingActorTable(rom,ep?0xcfaa:0xcf34,4);
    const uint8_t *a=EndingActorTable(rom,ep?0xcfb3:0xcf3d,3);
    if(!x||!y||!a)return false;
    for(unsigned stage=0;stage<2;stage++) {
      EndingAddSpawn(tables,ep*4+stage,stage,0x16,ReadWord(x+stage*2),ReadWord(y+stage*2),ReadWord(a+stage));
      if(!stage) EndingAddSpawn(tables,ep*4,stage,0x76,ep?0x7f8:0x888,ep?0x730:0x77a,1);
    }
    EndingAddSpawn(tables,ep*4+2,ep*2,0x36,0xcf0,0x548,2);
  }
  const uint8_t *x=EndingActorTable(rom,0xd009,6), *y=EndingActorTable(rom,0xd00f,6), *a=EndingActorTable(rom,0xd015,6);
  const uint8_t *x2=EndingActorTable(rom,0xd029,6), *y2=EndingActorTable(rom,0xd02f,6);
  if(!x||!y||!a||!x2||!y2)return false;
  for(unsigned stage=0;stage<3;stage++) {
    unsigned i=stage*2;
    EndingAddSpawn(tables,8+stage,i,0x16,ReadWord(x+i),ReadWord(y+i),ReadWord(a+i));
    if(stage) EndingAddSpawn(tables,8+stage,i,0x73,ReadWord(x2+i),ReadWord(y2+i),9);
    if(stage==1) EndingAddSpawn(tables,9,i,0x76,0x7f8,0x7b0,1);
  }
  EndingAddSpawn(tables,11,4,0x36,0xcf0,0x548,2);
  EndingAddSpawn(tables,12,6,0x36,0xcf0,0x548,2);
  x=EndingActorTable(rom,0xd096,6); y=EndingActorTable(rom,0xd09c,6); a=EndingActorTable(rom,0xd0a2,6);
  x2=EndingActorTable(rom,0xd0b0,6); y2=EndingActorTable(rom,0xd0b6,6);
  const uint8_t *a2=EndingActorTable(rom,0xd0bc,6);
  if(!x||!y||!a||!x2||!y2||!a2)return false;
  for(unsigned stage=1;stage<=3;stage++) {
    unsigned i=(stage-1)*2;
    EndingAddSpawn(tables,12+stage,i,0x16,ReadWord(x+i),ReadWord(y+i),ReadWord(a+i));
    EndingAddSpawn(tables,12+stage,i,0x76,ReadWord(x2+i),ReadWord(y2+i),ReadWord(a2+i));
  }
  return true;
}

bool AstBroadcast_ExtractEndingTables(const uint8_t *rom, size_t size, AstEndingTables *out) {
  if (!rom || size != 0x100000 || !out) return false;
  const uint8_t *p = EndingTable(rom, 0x82, 0x8647, 17);
  const uint8_t *q = EndingTable(rom, 0x82, 0x869b, 21);
  const uint8_t *r = EndingTable(rom, 0x9c, 0xccdf, 16);
  const uint8_t *s = EndingTable(rom, 0x9c, 0xcd77, 14);
  const uint8_t *t = EndingTable(rom, 0x9c, 0xcdc8, 14);
  const uint8_t *u = EndingTable(rom, 0x9c, 0xce3b, 9);
  const uint8_t *v = EndingTable(rom, 0x9c, 0xcd0c, 7);
  const uint8_t *w = EndingTable(rom, 0x9c, 0xcda2, 7);
  if (p[0] != 0xbf || p[3] != 0x82 || memcmp(p+4,"\x8d\x83\x1e\xbf",4) || p[10] != 0x82 ||
      q[0] != 0xbf || q[3] != 0x82 || q[6] != 0xbf || q[9] != 0x82 || q[13] != 0xbf || q[16] != 0x82 ||
      r[0] != 0xdd || r[5] != 0xdd || s[0] != 0xdd || s[5] != 0xdd || t[0] != 0xdd || t[5] != 0xdd ||
      u[0] != 0xd9 || v[0] != 0xb9 || w[0] != 0xb9) return false;
  const uint8_t *rooms = EndingTable(rom, 0x82, ReadWord(p+8), 32);
  const uint8_t *ticks = EndingTable(rom, 0x82, ReadWord(p+1), 32);
  const uint8_t *direction = EndingTable(rom, 0x82, ReadWord(q+1), 16);
  const uint8_t *gfx = EndingTable(rom, 0x82, ReadWord(q+7), 16);
  const uint8_t *palette = EndingTable(rom, 0x82, ReadWord(q+14), 16);
  const uint8_t *hide = EndingTable(rom, 0x9c, ReadWord(r+1), 14);
  const uint8_t *show = EndingTable(rom, 0x9c, ReadWord(r+6), 14);
  const uint8_t *long_msg = EndingTable(rom, 0x9c, ReadWord(v+1), 14);
  const uint8_t *short_msg = EndingTable(rom, 0x9c, ReadWord(w+1), 12);
  const uint8_t *actor = EndingTable(rom, 0x9c, ReadWord(u+1), 20);
  if (!rooms || !ticks || !direction || !gfx || !palette || !hide || !show || !long_msg || !short_msg || !actor) return false;
  AstEndingTables result = {0};
  for (unsigned i=0;i<16;i++) { result.room[i]=ReadWord(rooms+2*i); result.ticks[i]=ReadWord(ticks+2*i); }
  memcpy(result.direction,direction,16); memcpy(result.gfx,gfx,16); memcpy(result.palette,palette,16);
  for (unsigned i=0;i<7;i++) { result.long_hide[i]=ReadWord(hide+2*i); result.long_show[i]=ReadWord(show+2*i); result.long_message[i]=ReadWord(long_msg+2*i); }
  for (unsigned i=0;i<6;i++) result.short_message[i]=ReadWord(short_msg+2*i);
  for (unsigned j=0;j<2;j++) {
    const uint8_t *a = j ? t : s;
    const uint8_t *start = EndingTable(rom,0x9c,ReadWord(a+1),6);
    const uint8_t *stop = EndingTable(rom,0x9c,ReadWord(a+6),6);
    if (!start || !stop) return false;
    for(unsigned i=0;i<3;i++) { result.short_show[j][i]=ReadWord(start+2*i); result.short_hide[j][i]=ReadWord(stop+2*i); }
  }
  for(unsigned i=0;i<10;i++) result.actor_time[i]=ReadWord(actor+2*i);
  const uint8_t *effect=EndingTable(rom,0x89,0x9f8c,4);
  if(effect[0]!=0xbf || effect[3]!=0x88) return false;
  const uint8_t *pflags=EndingTable(rom,0x88,ReadWord(effect+1),0x49);
  if(!pflags || !ExtractEndingActors(rom,&result)) return false;
  result.effect_pflags=pflags[0x48];
  *out = result;
  return true;
}

static int EndingSceneIndex(const uint8_t *ram) {
  unsigned episode=ram[0x2b2], scene=ram[0x1e81];
  if (episode>6 || (episode&1) || scene>3) return -1;
  return episode*2+scene;
}

bool AstBroadcast_EndingSceneSelect(uint8_t *ram, const AstEndingTables *tables) {
  int i=EndingSceneIndex(ram);
  if (!tables || i<0) return false;
  // $82:8632–8656, after the common reset, before loading the scene.
  ram[0x99]=0x82;
  ram[0]=ram[0x1e81]*2;
  WriteWord(ram+0x1e83,tables->ticks[i]);
  WriteWord(ram+0xa0,tables->room[i]);
  return true;
}

bool AstBroadcast_EndingSceneGraphics(uint8_t *ram, const AstEndingTables *tables, uint8_t *palette) {
  int i=EndingSceneIndex(ram);
  if (!tables || !palette || i<0) return false;
  // $82:868B–86AC, after the common overworld setup.
  ram[0]=ram[0x1e81]*2;
  ram[0x2f]=tables->direction[i];
  ram[0xaa3]=tables->gfx[i];
  *palette=tables->palette[i];
  return true;
}

// Timed ending dialogue orchestration. Return the exact required consumer
// instead of pretending the original renderer or scripted actors ran.
// The caller must complete that action before dispatching another frame.
AstEndingAction AstBroadcast_EndingTimedStep(uint8_t *ram, const AstEndingTables *tables, const AstBroadcastIo *io) {
  if (!tables || ram[0x10]!=0x17) return kAstEndingUnsupported;
  unsigned sub=ram[0x11], stage=ram[0x1e81];
  uint16_t count=ReadWord(ram+0x1e83)-1;
  AstEndingAction action=kAstEndingNone;
  if (sub==8 || sub==0x10 || sub==0x18 || sub==0x20) {
    if (count&0x8000) {
      ram[0x11]=(sub==0x18 && ReadWord(ram+0x2b2)!=4)?0x22:sub+2;
      WriteWord(ram+0x1e81,ReadWord(ram+0x1e81)+1);
      count=0;
    } else if (stage==(ram[0x2b2]==4?3:2)) action=kAstEndingRender;
  } else if (sub==0x2e) {
    if (!count) ram[0x11]=0x22;
    else if (count==0x5b2) {
      if (io && (!io->read || !io->write)) return kAstEndingUnsupported;
      WriteWord(ram+0x1e83,count);
      ram[0x12c]=0xf1;
      if (io) io->write(io->context,0x2197,io->read(io->context,0x2197)&0x7f);
      return kAstEndingNone;
    } else {
      action=kAstEndingRender;
      for (int i=6;i>=0;i--) {
        if (count==tables->long_hide[i]) { ram[0x1cd4]=5; break; }
        if (count==tables->long_show[i]) { action=kAstEndingInitialize; break; }
      }
      if (action==kAstEndingInitialize) {
        unsigned index=ReadWord(ram+0x1e8c);
        if (index>=7) return kAstEndingUnsupported;
        ram[0x1cd4]=0; WriteWord(ram+0x1cf0,tables->long_message[index]); ram[0x1e8c]++;
      }
    }
  } else if (sub==0x34 || sub==0x3c || sub==0x44) {
    if (count&0x8000) {
      ram[0x11]+=2; WriteWord(ram+0x1e81,ReadWord(ram+0x1e81)+1); count=0;
    } else if (stage==1 || stage==2) {
      unsigned j=stage-1;
      for (int i=2;i>=0;i--) {
        if (count==tables->short_show[j][i]) { action=kAstEndingInitialize; break; }
        if (count==tables->short_hide[j][i]) { ram[0x1cd4]=5; action=kAstEndingRender; break; }
      }
      if (action==kAstEndingInitialize) {
        unsigned index=ReadWord(ram+0x1e8c);
        if (index>=6) return kAstEndingUnsupported;
        ram[0x1cd4]=0; WriteWord(ram+0x1cf0,tables->short_message[index]); ram[0x1e8c]++;
      } else if (count<tables->short_show[j][0]) action=kAstEndingRender;
    } else if (stage==3) {
      int cue=-1;
      for(int i=9;i>=0;i--) if(count==tables->actor_time[i]) {cue=i;break;}
      if(cue<0) cue=(count>=0xc5c && count<0xc6c)?10:(count>=0xcb0 && count<0xcc0)?11:count<0x68f?12:-1;
      switch(cue) {
      case 0: ram[0x11]=0x22; break;
      case 1: WriteWord(ram+0x1cf0,0x160); ram[0x1cd4]=0; action=kAstEndingInitialize; break;
      case 2: action=kAstEndingActor76First; break;
      case 3: action=kAstEndingActor76Second; break;
      case 4: action=kAstEndingActor16First; break;
      case 5: action=kAstEndingActor16Second; break;
      case 6: action=kAstEndingActorEffect; break;
      case 7: action=kAstEndingActorPair; break;
      case 8: ram[0x376]=0; break;
      case 9: action=kAstEndingActor62; break;
      case 10: ram[0x20]--; break;
      case 11: ram[0x20]++; break;
      case 12: action=kAstEndingRender; break;
      }
    } else return kAstEndingUnsupported;
  } else return kAstEndingUnsupported;
  WriteWord(ram+0x1e83,count);
  return action;
}

// Preserve the original Y=$FF alias writes on unguarded failed allocations.
// The shared allocator itself reports failure normally and leaves scratch.
static void EndingSpawn(AstEndingSpawn s) {
  uint8_t *ram=g_ram;
  if(s.type!=0x36 && s.type!=0x62) {
    WriteWord(ram+0x1e62,s.x); WriteWord(ram+0x1e64,s.y); WriteWord(ram+0x1e66,s.arg);
  }
  unsigned j=(uint8_t)Sprite_AstSpawnScripted(s.source,s.type);
  ram[0xd10+j]=s.x; ram[0xd30+j]=s.x>>8;
  ram[0xd00+j]=s.y; ram[0xd20+j]=s.y>>8;
  switch(s.type) {
  case 0x16: ram[0xdb0+j]=s.arg; ram[0xe80+j]=0x14; ram[0xf20+j]=ram[0xe90+j]=0; break;
  case 0x76: ram[0xde0+j]=s.arg; ram[0xd80+j]=0x0b; ram[0xf20+j]=ram[0xdb0+j]=0; break;
  case 0x73: ram[0xde0+j]=s.arg; ram[0xf50+j]=7; ram[0xf20+j]=0; ram[0xd80+j]=8; break;
  case 0x36: ram[0xd80+j]=0; ram[0xde0+j]=2; ram[0xf20+j]=0; break;
  case 0xe8: ram[0xd90+j]=s.arg; ram[0xd80+j]=ram[0xda0+j]=0; ram[0xe80+j]=1; break;
  case 0x62: break;
  }
}

bool AstBroadcast_EndingSpawnSceneActors(const AstEndingTables *tables) {
  int i=EndingSceneIndex(g_ram);
  if(!tables || i<0 || !tables->spawn_count[i] || !Sprite_IsAstConfigured()) return false;
  for(unsigned j=0;j<tables->spawn_count[i];j++) EndingSpawn(tables->spawn[i][j]);
  return true;
}

bool AstBroadcast_EndingSceneAfterLoad(const AstEndingTables *tables, uint8_t saved_submodule) {
  uint8_t *ram=g_ram;
  if(ram[0x10]!=0x17) return false;
  if(!ram[0xb0]) {
    int i=EndingSceneIndex(ram);
    if(!tables || i<0 || !tables->spawn_count[i] || !Sprite_IsAstConfigured())return false;
  }
  // $9C:CBD6 through RTS. The common loader itself is a separate owner.
  ram[0x11]=saved_submodule;
  if(ram[0xb0])return true;
  ram[0x11]+=2;
  memset(ram+0xdd0,0,16);
  if(!AstBroadcast_EndingSpawnSceneActors(tables))return false;
  ram[0x13]=0; ram[0x1c]=0x16; ram[0x1d]=0;
  WriteWord(ram+0xe4,0); WriteWord(ram+0xea,0);
  return true;
}

static unsigned EndingFindActor(unsigned type) {
  for(int j=15;j>=0;j--) if(g_ram[0xdd0+j] && g_ram[0xe20+j]==type) return j;
  return 255;
}

bool AstBroadcast_EndingApplyActorCue(const AstEndingTables *tables, AstEndingAction action) {
  uint8_t *ram=g_ram;
  unsigned j;
  switch(action) {
  case kAstEndingActor76First: j=EndingFindActor(0x76); if(j!=255)ram[0xd80+j]=0x13; break;
  case kAstEndingActor16First: j=EndingFindActor(0x16); if(j!=255)ram[0xe80+j]=0x15; break;
  case kAstEndingActor76Second: ram[0xde0+EndingFindActor(0x76)]=1; break;
  case kAstEndingActor16Second: ram[0xdb0+EndingFindActor(0x16)]=2; break;
  case kAstEndingActorEffect:
    if(!tables)return false;
    Ancilla_AstEndingEffect(tables->effect_pflags); break;
  case kAstEndingActorPair:
    if(!Sprite_IsAstConfigured())return false;
    EndingSpawn((AstEndingSpawn){0x70,0x72,0,14,0xe8});
    ram[0xde0+EndingFindActor(0x76)]=2;
    ram[0xdb0+EndingFindActor(0x16)]=8;
    break;
  case kAstEndingActor62:
    if(!Sprite_IsAstConfigured())return false;
    EndingSpawn((AstEndingSpawn){0x76,0x86,0,18,0x62});
    ram[0x376]=1; ram[0xf35a]=0;
    break;
  default:return false;
  }
  return true;
}

// Original $80:8996 data effects, shared by normal and terminal saves.
// The ordinary native caller does not publish CPU scratch; the ending
// boundary does, because no subsequent game operation overwrites it.
uint16_t AstBroadcast_CommitWorkingSave(uint8_t *ram, uint8_t *sram) {
  if (ram[0x40c] != 0xff) ram[0xf37e + (ram[0x40c] >> 1)] = ram[0xf371];
  memcpy(sram + 0x2000, ram + 0xf000, 0x500);
  WriteWord(sram + 4, 0); WriteWord(sram + 2, 0xffff);
  uint16_t checksum = 0;
  for (unsigned i = 0; i < 0x3000; i++) checksum += sram[i];
  WriteWord(sram + 4, checksum); WriteWord(sram + 2, checksum ^ 0xffff);
  return checksum;
}

bool AstBroadcast_ExtractEndingExit(const uint8_t *rom, size_t size, AstEndingExitProgram *out) {
  if (!rom || size != 0x100000 || !out) return false;
  const uint8_t *p = EndingTable(rom, 0x9c, 0xd18d, 0x74);
  // Validate the original copy loop and its source/destination/length.
  if (memcmp(p + 0x19, "\xa2\x3f\xbf", 3) || p[0x1e] != 0x9c ||
      memcmp(p + 0x1f, "\x9f\x00\xc0\x7f\xca\x10\xf5", 7)) return false;
  const uint8_t *code = EndingTable(rom, 0x9c, ReadWord(p + 0x1c), 64);
  if (!code || code[0] != 0xa9 || code[1] || code[34] != 0xa9 || code[35] != 0x80 ||
      memcmp(code + 60, "\x5c\x40\xff\x00", 4)) return false;
  // Verify all fourteen original mapping writes. Native never executes
  // this program; copy it only to preserve the original WRAM boundary.
  unsigned seen = 0;
  for (unsigned i = 0; i < 14; i++) {
    const uint8_t *s = code + 2 + i * 4 + (i >= 8 ? 2 : 0);
    if (s[0] != 0x8f || s[1] || s[2] != 0x50 || s[3] < 1 || s[3] > 14 || (seen & (1u << s[3]))) return false;
    seen |= 1u << s[3];
  }
  memcpy(out->code, code, sizeof(out->code));
  return true;
}

bool AstBroadcast_EndingCommit(uint8_t *ram, uint8_t *sram, size_t sram_size,
                               const AstEndingExitProgram *program, const AstBroadcastIo *io) {
  if (!ram || !sram || sram_size < 0x3000 || !program || !io || !io->write ||
      ram[0x10] != 0x17 || ram[0x11] != 0x24) return false;
  // $9C:D18D through the jump into WRAM. The host must stop frame/NMI
  // dispatch after success, persist the committed save and own the handoff.
  // CPU interrupt state and physical bank remapping have no native analogue.
  io->write(io->context, 0x4200, 0);
  ram[0x1f00] = 0x80;
  io->write(io->context, 0x2100, 0x80);
  ram[0x1f23] = 0;
  io->write(io->context, 0x420c, 0);
  io->write(io->context, 0x420b, 0);
  uint16_t checksum = AstBroadcast_CommitWorkingSave(ram, sram);
  WriteWord(ram, sram[0x2000]);
  WriteWord(ram + 2, checksum);
  memcpy(ram + 0x1c000, program->code, sizeof(program->code));
  ram[0x37] = 0x13;
  ram[0x35] = 0;
  return true;
}
