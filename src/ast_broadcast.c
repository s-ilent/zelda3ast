#include "ast_broadcast.h"
#include <assert.h>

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

bool AstBroadcast_NativeEvent(uint8_t *ram, unsigned bit, bool activation, void *context) {
  (void)context;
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
  if (generic[episode] & b) {
    if (ReadWord(latch) || !ReadWord(count)) {
      WriteWord(latch, 1);
      WriteWord(active, 0);
      WriteWord(count, 0);
    }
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
