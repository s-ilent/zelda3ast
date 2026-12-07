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
