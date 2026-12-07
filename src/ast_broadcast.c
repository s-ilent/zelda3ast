#include "ast_broadcast.h"
#include <assert.h>
#include "sprite.h"
#include "ancilla.h"
#include "player.h"
#include <string.h>
#include "variables.h"
#include "load_gfx.h"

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
  if (!rom || size != 0x100000 || !out || rom[0xaac] != 0x22 || rom[0xaaf] != 0x8c)
    return false;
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
          handler[0x11] != 0x12 || handler[0x12] != 0x54 || handler[0x13] != 0x12 ||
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
        // The original reads a word, but uses only its low byte modulo ten.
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
      // Final week: read-modify-write the SoundLink mute bit. No receiver
      // means no external radio to mute. Wire $17 is still a separate module.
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
