// Optional original-ROM differential replay of the Week 1 basement route.
// Adapted from the established room54 combat warm-entrance fixture.
// All equipment/clock fixture writes occur before the controller replay.
#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
// Test-only mapping of the documented original broadcast save window.
// Never maps other broadcast devices or claims full hardware emulation.
static bool original_map;
static const uint8 *supplement;
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (supplement && bank >= 0x4a && bank <= 0x4f && addr >= 0x8000) return supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) return c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000];
  return __real_cart_read(c, bank, addr);
}
void __wrap_cart_write(Cart *c, uint8_t bank, uint16_t addr, uint8_t v) {
  if (original_map && bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) { c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000] = v; return; }
  __real_cart_write(c, bank, addr, v);
}
#include "src/ending.h"
#include "src/misc.h"
#include "src/dungeon.h"
#include "src/load_gfx.h"
#include "src/nmi.h"
#include "src/messaging.h"
#include "src/overworld.h"
#include "src/player.h"
#if defined(AST_ARMOS_CLEAR_PROGRESSION) && defined(AST_FIRST_TABLET_PROGRESSION)
#error Select one first-dungeon route
#endif
#ifdef AST_ARMOS_CLEAR_PROGRESSION
#include "snes/apu.h"
#include "snes/spc.h"
#ifndef AST_BOW_APPROACH_PROGRESSION
#error Armos clear requires the bow approach replay
#endif
#endif
static unsigned native_samples, reference_samples;
static uint8 CounterSample(unsigned i) { return i < 2 ? 255 : (uint8)(i * 73 + 29); }
static uint8 SampleCounter(void *unused) { return CounterSample(native_samples++); }
uint8_t __real_ppu_read(Ppu *, uint8_t);
uint8_t __wrap_ppu_read(Ppu *p, uint8_t adr) {
  return adr == 0x3c ? CounterSample(reference_samples++) : __real_ppu_read(p, adr);
}
// Frozen controller input, run length encoded. No readback from either engine
// is used to select the next input. Ends when room $51 is controllable.
static const struct { uint16 count, input; } kReplay[] = {
  {18,0x0000}, {41,0x0010}, {85,0x0040}, {50,0x0010}, {1,0x0100}, {34,0x0000},
  {1,0x0100}, {29,0x0000}, {5,0x0040}, {205,0x0010}, {3,0x0001}, {87,0x0000},
  {18,0x0010}, {8,0x0040}, {20,0x0080}, {14,0x0010}, {24,0x0040}, {12,0x0000},
  {55,0x0020}, {60,0x0080}, {30,0x0020}, {1,0x0100}, {35,0x0000}, {1,0x0100},
  {29,0x0000}, {34,0x0020}, {48,0x0040}, {152,0x0020}, {10,0x0040}, {49,0x0020},
  {160,0x0080}, {131,0x0010}, {22,0x0020}, {16,0x0080}, {162,0x0010}, {1,0x0100},
  {34,0x0000}, {1,0x0100}, {33,0x0000}, {17,0x0080}, {214,0x0010}, {1,0x0100},
  {34,0x0000}, {1,0x0100}, {33,0x0000}, {18,0x0010}, {11,0x0040}, {451,0x0010},
  {58,0x0040}, {49,0x0010}, {2,0x0000}, {1,0x0002}, {8,0x0000}, {32,0x0080},
  {210,0x0000}, {110,0x0040}, {100,0x0000}, {340,0x0040}, {40,0x0000}, {40,0x0020},
  {10,0x0000}, {20,0x0040}, {10,0x0000}, {20,0x0010}, {2,0x0000}, {1,0x0100},
  {197,0x0000}, {1,0x0100}, {99,0x0000}, {34,0x0020}, {6,0x0000}, {10,0x0080},
  {10,0x0000}, {20,0x0010}, {2,0x0000}, {1,0x0100}, {217,0x0000}, {1,0x0100},
  {109,0x0000}, {16,0x0020}, {4,0x0000}, {30,0x0040}, {10,0x0000}, {65,0x0010},
  {5,0x0000}, {30,0x0080}, {10,0x0000}, {290,0x0010}, {40,0x0000}, {43,0x0040},
  {7,0x0000}, {17,0x0020}, {8,0x0000}, {1,0x0010}, {1,0x0000}, {1,0x0100},
  {212,0x0000}, {1,0x0100}, {50,0x0000}, {14,0x0080}, {1,0x0000}, {1,0x0001},
  {33,0x0000}, {14,0x0080}, {1,0x0000}, {1,0x0001}, {44,0x0000}, {1,0x0001},
  {39,0x0000}, {1,0x0001}, {39,0x0000}, {1,0x0001}, {310,0x0000}, {12,0x0040},
  {5,0x0020}, {2,0x0040}, {2,0x0020}, {1,0x0000}, {2,0x0040}, {2,0x0020},
  {1,0x0000}, {2,0x0040}, {2,0x0020}, {1,0x0000}, {2,0x0040}, {2,0x0020},
  {1,0x0000}, {2,0x0040}, {13,0x0020}, {1,0x0000}, {1,0x0020}, {5,0x0000},
  {1,0x0001}, {1,0x0020}, {3,0x0000}, {7,0x0040}, {629,0x0000}, {14,0x0020},
  {125,0x0040}, {161,0x0000}, {2,0x0020}, {2,0x0000}, {195,0x0040}, {101,0x0000},
  {239,0x0080}, {161,0x0000}, {125,0x0080}, {4,0x0000}, {170,0x0010}, {101,0x0000},
  {26,0x0080}, {3,0x0000}, {70,0x0010}, {201,0x0000}, {123,0x0080}, {56,0x0020},
  {100,0x0080}, {221,0x0000}, {12,0x0020}, {137,0x0080}, {151,0x0000}, {29,0x0080},
  {7,0x0000}, {2,0x0020}, {1,0x0000}, {1,0x0001}, {6,0x0000}, {1,0x0020},
  {11,0x0080}, {1,0x0000}, {1,0x0001}, {7,0x0000}, {17,0x0080}, {15,0x0000},
  {1,0x0001}, {6,0x0000}, {1,0x0080}, {22,0x0020}, {10,0x0000}, {1,0x0001},
  {11,0x0000}, {1,0x0020}, {23,0x0080}, {4,0x0000}, {1,0x0001}, {5,0x0000},
  {4,0x0080}, {28,0x0020}, {2,0x0000}, {1,0x0001}, {5,0x0000}, {5,0x0020},
  {42,0x0080}, {16,0x0000}, {1112,0x0080}, {32,0x0010}, {167,0x0080}, {201,0x0000},
  {38,0x0020}, {1,0x0000}, {1,0x0100}, {34,0x0000}, {1,0x0100}, {44,0x0000},
  {30,0x0020}, {201,0x0000}, {89,0x0010}, {15,0x0080}, {5,0x0000}, {1,0x0001},
  {5,0x0000}, {74,0x0080}, {1,0x0001}, {7,0x0000}, {1,0x0080}, {152,0x0000},
  {20,0x0040}, {59,0x0000}, {320,0x0020}, {101,0x0000}, {22,0x0040}, {57,0x0000},
  {149,0x0020}, {91,0x0000}, {240,0x0040}, {200,0x0010}, {41,0x0000}, {55,0x0020},
  {64,0x0000}, {60,0x0040}, {100,0x0000}, {1,0x0010}, {2,0x0020}, {1,0x0000},
  {2,0x0040}, {2,0x0020}, {1,0x0000}, {2,0x0040}, {2,0x0020}, {1,0x0000},
  {2,0x0040}, {5,0x0020}, {6,0x0000}, {1,0x0040}, {9,0x0080}, {3,0x0000},
  {1,0x0001}, {6,0x0000}, {4,0x0080}, {18,0x0040}, {2,0x0020}, {1,0x0000},
  {2,0x0040}, {2,0x0020}, {1,0x0000}, {2,0x0040}, {2,0x0020}, {1,0x0000},
  {2,0x0040}, {2,0x0020}, {1,0x0000}, {2,0x0040}, {1,0x0020}, {7,0x0000},
  {28,0x0040}, {4,0x0000}, {2,0x0040}, {6,0x0000}, {2,0x0040}, {1,0x0000},
  {1,0x0001}, {4,0x0000}, {8,0x0040}, {1468,0x0000}, {12,0x0080}, {57,0x0000},
  {130,0x0010}, {60,0x0080}, {1,0x0000}, {1,0x0100}, {48,0x0000}, {1,0x0100},
  {39,0x0000}, {30,0x0080}, {421,0x0000}, {7,0x0020}, {22,0x0000}, {10,0x0080},
  {1,0x0000}, {1,0x0100}, {58,0x0000}, {1,0x0100}, {49,0x0000}, {60,0x0080},
  {491,0x0000}, {8,0x0010}, {151,0x0000}, {130,0x0040}, {50,0x0020}, {261,0x0000},
  {12,0x0040}, {27,0x0000}, {18,0x0010}, {23,0x0000}, {1,0x0100}, {59,0x0000},
  {1,0x0100}, {59,0x0000}, {1,0x0100}, {68,0x0000}, {10,0x0040}, {70,0x0000},
  {33,0x0020}, {47,0x0000}, {470,0x0040}, {501,0x0000}, {23,0x0020}, {76,0x0000},
  {15,0x0020}, {5,0x0000}, {1,0x0001}, {19,0x0000}, {1,0x0001}, {19,0x0000},
  {1,0x0001}, {19,0x0000}, {1,0x0001}, {19,0x0000}, {1,0x0001}, {19,0x0000},
  {1,0x0001}, {19,0x0000}, {1,0x0001}, {19,0x0000}, {1,0x0001}, {19,0x0000},
  {1,0x0001}, {19,0x0000}, {1,0x0001}, {7,0x0000}, {111,0x0040}, {1,0x0000},
  {1,0x0001}, {4,0x0000}, {40,0x0040}, {9,0x0000}, {2,0x0040}, {4,0x0000},
  {1,0x0001}, {5,0x0000}, {18,0x0010}, {16,0x0000}, {1,0x0001}, {5,0x0000},
  {5,0x0010}, {1869,0x0000}, {10,0x0010}, {3,0x0020}, {2,0x0010}, {1,0x0000},
  {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000},
  {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000},
  {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000},
  {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000},
  {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000},
  {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000},
  {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000},
  {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000},
  {2,0x0020}, {1,0x0000}, {2,0x0010}, {1,0x0000}, {2,0x0020}, {1,0x0000},
  {2,0x0010}, {1,0x0000}, {32,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000},
  {2,0x0040}, {1,0x0000}, {2,0x0080}, {1,0x0000}, {2,0x0040}, {1,0x0000},
  {720,0x0010}, {101,0x0000}, {1,0x0100}, {238,0x0000}, {1,0x0100}, {160,0x0000},
  {63,0x0020}, {34,0x0040}, {61,0x0020}, {56,0x0000}, {18,0x0020}, {124,0x0040},
  {24,0x0010}, {16,0x0040}, {16,0x0000}, {25,0x0040}, {83,0x0000},
#ifdef AST_EYEGORE_PROGRESSION
  {45,0x0040}, {22,0x0020}, {55,0x0040}, {22,0x0080}, {110,0x0040}, {40,0x0000},
  {18,0x0010}, {150,0x0040}, {50,0x0000}, {10,0x0010}, {10,0x0040}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {22,0x0040},
  {22,0x0010}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001},
  {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {16,0x0040},
  {23,0x0010}, {20,0x0000}, {22,0x0080}, {130,0x0010}, {60,0x0000}, {30,0x0040},
  {65,0x0010}, {1,0x0080}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000}, {1,0x0001}, {23,0x0000},
  {1,0x0001}, {23,0x0000}, {31,0x0010}, {29,0x0080}, {30,0x0010}, {40,0x0080},
  {63,0x0010},
#ifdef AST_HELPER_PROGRESSION
#ifdef AST_BOW_APPROACH_PROGRESSION
  {444,0x0010},
  {60,0x0000}, {1,0x0008}, {80,0x0000}, {1,0x0080}, {15,0x0000}, {1,0x0080}, {15,0x0000}, {1,0x0008}, {80,0x0000}, {35,0x0040}, {60,0x0010}, {38,0x0000}, {1,0x0002}, {55,0x0000}, {1,0x0002}, {65,0x0000}, {50,0x0080}, {1,0x0010}, {24,0x0000}, {1,0x0002}, {105,0x0000}, {24,0x0040}, {150,0x0010},
#ifdef AST_ARMOS_CLEAR_PROGRESSION
  {150,0x0010}, {22,0x0080}, {1,0x0020}, {1,0x0002}, {70,0x0000}, {20,0x0040},
  {30,0x0020}, {45,0x0040}, {30,0x0020}, {1,0x0040}, {1,0x0001}, {50,0x0000},
  {60,0x0000}, {12,0x0010}, {8,0x0040}, {1,0x0100}, {60,0x0000}, {1,0x0100},
  {40,0x0000}, {8,0x0010}, {8,0x0040}, {1,0x0100}, {60,0x0000}, {1,0x0100},
  {40,0x0000}, {12,0x0040}, {30,0x0000}, {50,0x0080}, {120,0x0010}, {100,0x0000},
  {14,0x0091}, {35,0x0051}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {20,0x0090},
  {1,0x0011}, {10,0x0000}, {1,0x0001}, {24,0x0000}, {29,0x0021}, {35,0x0061},
  {1,0x0000}, {16,0x0000}, {1,0x0001}, {27,0x0090}, {1,0x0051}, {10,0x0000},
  {1,0x0001}, {24,0x0000}, {4,0x0050}, {1,0x0091}, {10,0x0000}, {1,0x0001},
  {24,0x0000}, {5,0x0050}, {1,0x00a1}, {10,0x0000}, {1,0x0001}, {24,0x0000},
  {13,0x0001}, {35,0x0081}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {14,0x0051},
  {35,0x0001}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {8,0x0001}, {35,0x0081},
  {1,0x0000}, {16,0x0000}, {1,0x0001}, {28,0x0011}, {35,0x0041}, {1,0x0000},
  {16,0x0000}, {1,0x0001}, {27,0x0041}, {35,0x0011}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {29,0x0001}, {35,0x0011}, {1,0x0000}, {16,0x0000}, {1,0x0001},
  {20,0x0011}, {35,0x0001}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {19,0x00a0},
  {1,0x0061}, {10,0x0000}, {1,0x0001}, {24,0x0000}, {17,0x0061}, {35,0x0021},
  {1,0x0000}, {16,0x0000}, {1,0x0001}, {29,0x0050}, {1,0x0011}, {10,0x0000},
  {1,0x0001}, {24,0x0000}, {24,0x00a1}, {35,0x0081}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {29,0x0050}, {1,0x0081}, {10,0x0000}, {1,0x0001}, {24,0x0000},
  {15,0x0011}, {35,0x00a1}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {29,0x0021},
  {35,0x0051}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {22,0x0060}, {1,0x0011},
  {10,0x0000}, {1,0x0001}, {24,0x0000}, {22,0x0020}, {1,0x0011}, {10,0x0000},
  {1,0x0001}, {24,0x0000}, {30,0x0051}, {35,0x0051}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {26,0x0000}, {1,0x0011}, {10,0x0000}, {1,0x0001}, {24,0x0000},
  {30,0x0001}, {35,0x0091}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {22,0x0010},
  {1,0x0021}, {10,0x0000}, {1,0x0001}, {24,0x0000}, {30,0x0021}, {35,0x0001},
  {1,0x0000}, {16,0x0000}, {1,0x0001}, {22,0x0040}, {1,0x0081}, {10,0x0000},
  {1,0x0001}, {24,0x0000}, {28,0x00a1}, {35,0x0021}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {30,0x0011}, {35,0x0081}, {1,0x0000}, {16,0x0000}, {1,0x0001},
  {20,0x0080}, {1,0x0041}, {10,0x0000}, {1,0x0001}, {24,0x0000}, {29,0x0091},
  {35,0x0021}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {29,0x0040}, {1,0x00a1},
  {10,0x0000}, {1,0x0001}, {24,0x0000}, {26,0x0061}, {35,0x0051}, {1,0x0000},
  {16,0x0000}, {1,0x0001}, {16,0x0081}, {35,0x0081}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {26,0x00a1}, {35,0x0001}, {1,0x0000}, {16,0x0000}, {1,0x0001},
  {17,0x0051}, {35,0x0091}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {28,0x0081},
  {35,0x0011}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {29,0x0040}, {1,0x0051},
  {10,0x0000}, {1,0x0001}, {24,0x0000}, {25,0x0001}, {35,0x0041}, {1,0x0000},
  {16,0x0000}, {1,0x0001}, {17,0x0020}, {1,0x0041}, {10,0x0000}, {1,0x0001},
  {24,0x0000}, {29,0x0051}, {35,0x00a1}, {1,0x0000}, {16,0x0000}, {1,0x0001},
  {31,0x0010}, {1,0x0021}, {10,0x0000}, {1,0x0001}, {24,0x0000}, {24,0x0091},
  {35,0x0001}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {27,0x0050}, {1,0x0051},
  {10,0x0000}, {1,0x0001}, {24,0x0000}, {10,0x0040}, {1,0x0061}, {10,0x0000},
  {1,0x0001}, {24,0x0000}, {26,0x0091}, {35,0x0011}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {20,0x0021}, {35,0x0011}, {1,0x0000}, {16,0x0000}, {1,0x0001},
  {10,0x0021}, {35,0x0041}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {31,0x0001},
  {35,0x0011}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {25,0x0060}, {1,0x0021},
  {10,0x0000}, {1,0x0001}, {24,0x0000}, {4,0x0021}, {35,0x0091}, {1,0x0000},
  {16,0x0000}, {1,0x0001}, {6,0x0061}, {35,0x0011}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {25,0x0090}, {1,0x0051}, {10,0x0000}, {1,0x0001}, {24,0x0000},
  {29,0x0001}, {35,0x0041}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {31,0x0091},
  {35,0x00a1}, {1,0x0000}, {16,0x0000}, {1,0x0001}, {30,0x0091}, {35,0x0001},
  {1,0x0000}, {16,0x0000}, {1,0x0001}, {8,0x0001}, {35,0x0061}, {1,0x0000},
  {16,0x0000}, {1,0x0001}, {29,0x00a1}, {35,0x0001}, {1,0x0000}, {16,0x0000},
  {1,0x0001}, {26,0x0050}, {1,0x0061}, {10,0x0000}, {1,0x0001}, {24,0x0000},
  {180,0x0000}, {6,0x0080}, {18,0x0010}, {220,0x0000}, {11,0x0080}, {32,0x0020},
  {180,0x0000}, {1,0x0100}, {80,0x0000}, {1,0x0100}, {80,0x0000}, {1,0x0100},
  {80,0x0000}, {20,0x0020}, {40,0x0000},
#elif defined(AST_FIRST_TABLET_PROGRESSION)
  // Recorded controller-only continuation: key pot, arrow upgrade, all six
  // Armos Knights, heart container, tablet, dialogue and boss return.
  {300,0x0010}, {34,0x0020}, {32,0x0040}, {1,0x0100}, {40,0x0000}, {1,0x0100},
  {60,0x0000}, {6,0x0040}, {1,0x0100}, {45,0x0000}, {1,0x0100}, {30,0x0000},
  {5,0x0040}, {8,0x0020}, {30,0x0000}, {44,0x0080}, {8,0x0020}, {150,0x0080},
  {8,0x0020}, {100,0x0080}, {1,0x0100}, {30,0x0000}, {1,0x0100}, {45,0x0000},
  {205,0x0080}, {1,0x0100}, {70,0x0000}, {1,0x0100}, {60,0x0000}, {1,0x0100},
  {60,0x0000}, {1,0x0100}, {60,0x0000}, {1,0x0100}, {70,0x0000}, {1,0x0100},
  {60,0x0000}, {1,0x0020}, {60,0x0000}, {1,0x0100}, {80,0x0000}, {235,0x0040},
  {15,0x0080}, {200,0x0010}, {30,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {23,0x0040}, {1,0x0010}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {25,0x0080}, {1,0x0010}, {1,0x0002}, {27,0x0000}, {1,0x0002},
  {27,0x0000}, {16,0x0080}, {1,0x0010}, {1,0x0002}, {30,0x0000}, {1,0x0002},
  {20,0x0000}, {60,0x0040}, {16,0x0010}, {1,0x0080}, {1,0x0002}, {30,0x0000},
  {14,0x0010}, {1,0x0080}, {1,0x0002}, {27,0x0000}, {1,0x0010}, {1,0x0002},
  {27,0x0000}, {47,0x0010}, {1,0x0020}, {1,0x0002}, {78,0x0000}, {1,0x0080},
  {1,0x0002}, {30,0x0000}, {34,0x0010}, {1,0x0080}, {1,0x0002}, {27,0x0000},
  {1,0x0002}, {59,0x0000}, {1,0x0002}, {27,0x0000}, {1,0x0002}, {27,0x0000},
  {48,0x0020}, {1,0x0010}, {1,0x0002}, {25,0x0000}, {30,0x0020}, {1,0x0010},
  {1,0x0002}, {27,0x0000}, {52,0x0080}, {1,0x0040}, {1,0x0002}, {27,0x0000},
  {30,0x0080}, {45,0x0010}, {22,0x0040}, {1,0x0020}, {1,0x0002}, {25,0x0000},
  {29,0x0010}, {1,0x0020}, {1,0x0002}, {30,0x0000}, {40,0x0040}, {1,0x0080},
  {1,0x0002}, {22,0x0000}, {41,0x0080}, {37,0x0020}, {220,0x0000}, {9,0x0040},
  {8,0x0020}, {100,0x0000}, {8,0x0020}, {280,0x0000}, {1,0x0100}, {80,0x0000},
  {1,0x0100}, {118,0x0000},
#endif
#else
  {850,0x0010},
#endif
#endif
#endif
};
int main(int argc, char **argv) {
  assert(argc == 5);
  size_t os; uint8 *orig=ReadWholeFile(argv[1],&os);
  unsigned week=atoi(argv[3]); assert(os==0x100000 && week==1);
  uint8 *assets=NULL;
  bool with_assets=strcmp(argv[2], "-") != 0;
  if (with_assets) {
    size_t as; assets=ReadWholeFile(argv[2],&as);
    assert(ZeldaInstallAssetPack(assets,as));
  }
  ZeldaInitializeAst();
  if (with_assets) ZeldaSetLanguage(NULL);
  else for (unsigned i=0;i<kNumberOfAssets;i++) assert(!g_asset_ptrs[i]);
  assert(Sprite_ConfigureAst(orig,os,week,false));
  assert(ZeldaConfigureAstCampaign(orig,os,week)); assert(ZeldaAstOriginalCampaign());
  size_t fs; supplement=ReadWholeFile(argv[4],&fs); assert(ZeldaConfigureAstDungeonFloors(supplement,fs));
  static const unsigned starts[]={0xcee6,0xdd8a,0xe0a0,0xe721}, ends[]={0xd1ba,0xe05e,0xe374,0xe9f5};
  unsigned start=starts[week-1], end=ends[week-1];
  uint8 ref_ram[0x20000]; Snes *sn=snes_init(ref_ram); original_map=true; cart_load(sn->cart,1,orig,os,0x4000);
  puts("week,identity,fixture,frame,steps,wram_raw,wram_outside_scratch,player_oam_scratch,sram,vram,cgram,oam,ref_pc,module,submodule,route,input,previous_x,previous_y,native_x,native_y,reference_x,reference_y,player_state,sleep_state,sleep_timer,pose,text_state,message_module,message_index,immobilized,item_pose,free_frames");
  const unsigned id=1, f=2;
  {
    snes_reset(sn,true); ppu_reset(g_zenv.ppu); memset(g_ram,0,0x20000); memset(g_zenv.sram,0,0x4000);
    g_ram[0x11]=2;g_ram[0xb0]=6; g_ram[0x40c]=0xff;
    g_ram[0x1fff0]=0x20;g_ram[0x1fff1]=0x11;g_ram[0x1fff2]=0x34;g_ram[0x1fff3]=0x12;g_ram[0x1fff9]=19;g_ram[0x1ffff]=(f&1)?55:21;
    uint8 *s=g_zenv.sram;
    if(f) {
      for(unsigned i=0;i<0x500;i++) {s[0x2000+i]=(uint8)(i*13+7);s[0x2500+i]=(uint8)(i*3+11);}
      s[0x23e3]=0xaa;s[0x23e4]=0x55;s[0x240e]=(week-1)*2;s[0x240f]=0;
      memcpy(s+0x2410,g_ram+0x1fff0,4);s[0x2414]=g_ram[0x1fff9];s[0x24ff]=6;
      if(f==2)s[0x240e]^=2;
      if(f==3)s[0x2410]^=1;
      if(f==4)s[0x2411]-=2;
      if(f==5)s[0x2414]^=1;
      if(f==6)s[0x23e3]=0;
      if(f==7){s[0x240e]^=2;s[0x28c8]=1;s[0x28c9]=0;}
    }
    s[0x2416]=id;s[0x2417]=0;s[0x1c]=f&1;
    memcpy(ref_ram,g_ram,0x20000);memcpy(sn->cart->ram,s,0x4000);
    Cpu *c=sn->cpu;c->k=0x8c;c->pc=start;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    unsigned steps=0,minsp=c->sp;while(c->k!=0x8c || c->pc!=end){assert(++steps<300000);cpu_runOpcode(c);while(sn->dma->dmaBusy) dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
    Module00_Intro();
    assert(g_ram[0x10]==1 && !g_ram[0x11] && !g_zenv.ast_intro_save_pending && !g_zenv.ast_intro_presentation_pending);
    // Independently choose valid equipment values for the world-load fixture.
    // No memory is copied from reference to native after either starts.
    g_ram[0xf359]=ref_ram[0xf359]=2;
    g_ram[0xf35a]=ref_ram[0xf35a]=f%4;
    g_ram[0xf35b]=ref_ram[0xf35b]=0; // original shield loader uses a word index
    g_ram[0xf354]=ref_ram[0xf354]=f%3; // valid glove palette index
#ifdef AST_BOW_APPROACH_PROGRESSION
    // Unowned equipment and bottles must be valid before opening the menu.
    for(unsigned i=0xf355;i<=0xf358;i++)g_ram[i]=ref_ram[i]=0;
    for(unsigned i=0xf35c;i<=0xf35f;i++)g_ram[i]=ref_ram[i]=0;
#endif
    // Explicit valid original inventory/HUD/route state on both sides;
    // the warm-save fuzz fixtures are not valid inventories as a whole.
    for(unsigned i=0;i<20;i++)g_ram[0xf340+i]=ref_ram[0xf340+i]=0;
    g_ram[0xf340]=ref_ram[0xf340]=f%5;g_ram[0xf349]=ref_ram[0xf349]=1;
    g_ram[0xf36e]=ref_ram[0xf36e]=80;g_ram[0xf36f]=ref_ram[0xf36f]=f*8;
    g_ram[0xf370]=ref_ram[0xf370]=f*16;g_ram[0xf379]=ref_ram[0xf379]=f*4;
    g_ram[0xf371]=ref_ram[0xf371]=f&1?255:f;
    g_ram[0xf37b]=ref_ram[0xf37b]=0x40;
#ifdef AST_ARMOS_CLEAR_PROGRESSION
    // Unearned first tablet, valid light-world dungeon entrance.
    g_ram[0xf37c]=ref_ram[0xf37c]=0;
#elif defined(AST_FIRST_TABLET_PROGRESSION)
    // This fixture starts without tablets. The historical warm-save fuzz
    // byte already marked the first dungeon complete; never clear it later.
    g_ram[0xf37c]=ref_ram[0xf37c]=0;
#endif
    // Valid original refill/upgrade inputs, not arbitrary warm-save fuzz bytes.
    for(unsigned j=0xf372;j<=0xf378;j++)g_ram[j]=ref_ram[j]=0;
    g_ram[0xf360]=ref_ram[0xf360]=0x35;g_ram[0xf361]=ref_ram[0xf361]=0x42;g_ram[0xf362]=ref_ram[0xf362]=0;
    g_ram[0xf363]=ref_ram[0xf363]=0x35;g_ram[0xf364]=ref_ram[0xf364]=0x42;g_ram[0xf365]=ref_ram[0xf365]=0;
    g_ram[0x202]=ref_ram[0x202]=f;g_ram[0x203]=ref_ram[0x203]=0;
    // Warm-save bomb selection, health, and existing bow ownership.
    g_ram[0xf342]=ref_ram[0xf342]=4;
    g_ram[0x202]=ref_ram[0x202]=3;
    g_ram[0xf36f]=ref_ram[0xf36f]=80;
    for(unsigned i=0;i<8;i++)g_ram[0x4cb+i]=ref_ram[0x4cb+i]=i&1?0:2*(i/2);
#ifdef AST_ARMOS_CLEAR_PROGRESSION
    g_ram[0xf3cc]=ref_ram[0xf3cc]=0; mosaic_level=ref_ram[0xc011]=1;
#else
    g_ram[0xf3cc]=ref_ram[0xf3cc]=1;
#endif
    g_ram[0x1b]=ref_ram[0x1b]=1;
    g_ram[0x10a]=ref_ram[0x10a]=0;g_ram[0x4aa]=ref_ram[0x4aa]=0;
    g_ram[0x95]=ref_ram[0x95]=0;g_ram[0xf3ca]=ref_ram[0xf3ca]=f;
    g_ram[0xf3c8]=ref_ram[0xf3c8]=1;
    // Set legal entrance inputs on both sides; select normal and both starting branches.
    WORD(which_entrance)=2;WORD(ref_ram[0x10e])=2;
    WORD(g_ram[0xf3ce])=WORD(ref_ram[0xf3ce])=f%3==1?4:0;
    WORD(death_var4)=WORD(ref_ram[0x4aa])=0;
    for(unsigned i=0;i<32;i++)g_ram[0xf37e + i]=ref_ram[0xf37e + i]=i%10;
    // Select a documented no-bank-upload input state before dispatch. Start
    // entrances set the queued track to zero, which is safe when the indoor
    // bank is already selected. This is not a cold audio boot test.
    g_ram[0x132]=ref_ram[0x132]=0xff;
    g_ram[0x136]=ref_ram[0x136]=1;
    if (week==4) g_ram[0xf3c8]=ref_ram[0xf3c8]=1;
    bool is_overworld = g_ram[0xf3cc] && !g_ram[0x1b];
    bool is_temp = !g_ram[0xf3cc] && !mosaic_level && (!death_var5 || death_var4);
    AstWorldLoadRoute route = is_overworld ? kAstWorldLoad_Overworld : is_temp ? kAstWorldLoad_DungeonTemporaryEntrance : kAstWorldLoad_Dungeon;
    unsigned boundary = is_overworld ? 0x820c : is_temp ? 0x8235 : 0x8397;
    c->k=0x82;c->pc=0x8186;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    steps=0;
    while(c->k!=0x82 || c->pc!=boundary || c->sp!=0x1ff){assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;}
    Module_MainRouting();
    assert(!is_overworld && !g_ram[0xf3ce] && dungeon_room_index == 0x54);
    unsigned initial_popos=0;
    for (int k=0;k<16;k++) if (sprite_state[k] && sprite_type[k]==0x4f) initial_popos++;
    assert(initial_popos==6);
    // Bounded logical console frame. Synthetic reset/pre-frame state is
    // assigned independently; no copying reference output into the native engine.
    animated_tile_data_src=WORD(ref_ram[0xadc])=0xa680;
    dma_source_addr_9=WORD(ref_ram[0xae0])=0xb280;
    dma_source_addr_14=WORD(ref_ram[0xae2])=0xb2e0;
    bg_tile_animation_countdown=WORD(ref_ram[0xc00d])=1;
    word_7EC013=WORD(ref_ram[0xc013])=1;
    WORD(g_ram[0x1fffa])=WORD(ref_ram[0x1fffa])=3600;
    unsigned m=g_ram[0x1ffff];
    WORD(g_ram[0x4d5])=WORD(ref_ram[0x4d5])=(m/10)*16+m%10;
    g_ram[0x12]=ref_ram[0x12]=1;
    // Earlier broadcast presentation pointer builder is outside the startup fixture.
    c->k=0x9c;c->pc=0xc097;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    unsigned ps=0;while(!(c->k==0x9c && c->pc==0xc0f9 && c->sp==0x1ff)) {assert(++ps<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    ZeldaAstBuildMessagePointers();
    c->k=0x8e;c->pc=0xa7b0;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
    ps=0;while(!(c->sp==0x1ff && snes_read(sn,(c->k<<16)|c->pc)==0x6b)) {assert(++ps<500000);cpu_runOpcode(c);if(c->sp<minsp)minsp=c->sp;}
    ZeldaAstBuildGlyphIndex();
    sn->astReference=true;
    // Real room construction and original placements; no teleport or actor
    // injections after the warm-save/equipment fixture above.
#ifdef AST_ARMOS_CLEAR_PROGRESSION
    // Independently prepare the original SPC driver and the warm fixture's
    // dungeon bank from original ROM blocks. The logic-only probe does not
    // certify audio cadence; step actual SPC cycles during the exit transfer.
    Apu *apu=sn->apu;
    apu_reset(apu);apu->romReadable=false;
    for (unsigned base=0xc8000; base<=0xd8000; base+=0x10000) {
      const uint8 *p=orig+base;
      while(p[0]||p[1]) {unsigned n=p[0]|p[1]<<8, a=p[2]|p[3]<<8; assert(a+n<=65536 && p+4+n<=orig+os);memcpy(apu->ram+a,p+4,n);p+=4+n;}
    }
    apu->spc->pc=0x0800;
    unsigned apusteps=0;while(apu->spc->pc!=0x0873){assert(++apusteps<100000);spc_runOpcode(apu->spc);}
#endif
    Sprite_SetAstCounterSource(SampleCounter, NULL);
    unsigned frame=0, key_frame=0, big_frame=0, chest_frame=0, lock_frame=0;
    unsigned spiral_frame=0, layer_changes=0, prior_keys=g_ram[0xf371];
    unsigned prior_big=WORD(g_ram[0xf368]), prior_layer=link_is_on_lower_level;
#ifdef AST_EYEGORE_PROGRESSION
    unsigned enemy_key=0, enemy_lock=0, big_door=0, north=0;
#ifdef AST_HELPER_PROGRESSION
    unsigned helper_room=0, helper_active=0, bombos_start=0, bombos_end=0;
#endif
#endif
#ifdef AST_BOW_APPROACH_PROGRESSION
    unsigned menu_frame=0, bow_frame=0, red_dead=0, green_dead=0, approach_health=0;
#endif
#ifdef AST_ARMOS_CLEAR_PROGRESSION
    unsigned pot_key=0, pot_lock=0, boss_loaded=0, boss_control=0, boss_defeated=0;
    unsigned heart_earned=0, falling_prize=0, tablet=0, receipt=0, iris=0, outside=0, moved=0, uploads=0;
#elif defined(AST_FIRST_TABLET_PROGRESSION)
    unsigned pot_key=0, purchased=0, stocked=0, boss_enter=0, boss_ready=0;
    unsigned deaths[6]={0}, heart_spawn=0, heart_pickup=0, prize_spawn=0, tablet=0, saved=0, returned=0;
    unsigned initial_rupees=WORD(g_ram[0xf360]);
#endif
    unsigned long long total_steps=0;
    for (unsigned r=0; r<sizeof(kReplay)/sizeof(kReplay[0]); r++) {
      for (unsigned j=0; j<kReplay[r].count; j++) {
        frame++;
#ifdef AST_ARMOS_CLEAR_PROGRESSION
        assert(g_ram[0x10]==3 || g_ram[0x10]==0xa || g_ram[0x10]==0xf || g_ram[0x10]==4 || g_ram[0x10]==0xc || g_ram[0x10]==5);
#elif defined(AST_FIRST_TABLET_PROGRESSION)
        assert(main_module_index==3 || main_module_index==0xa || main_module_index==0xf);
#else
        assert(g_ram[0x10]==3 || g_ram[0x10]==0xa);
#endif
        uint16 input=kReplay[r].input;
    uint16 reversed=0,bits=input;
    for(unsigned i=0;i<16;i++,bits>>=1)reversed=(reversed<<1)|(bits&1);
    sn->portAutoRead[0]=reversed;
    // Actual main-loop body, from JSR $8A55 after CLI, to wait loop.
    c->k=0x80;c->pc=0x808d;c->db=0;c->dp=0;c->e=false;c->sp=0x1ff;cpu_setFlags(c,0x30);c->a=c->x=c->y=0;
#ifdef AST_ARMOS_CLEAR_PROGRESSION
    bool return_upload=ref_ram[0x10]==4 && !ref_ram[0x11];
    uploads+=return_upload;
#endif
    steps=0;
    while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
      assert(++steps<2000000);cpu_runOpcode(c);
#ifdef AST_ARMOS_CLEAR_PROGRESSION
      if(return_upload)for(unsigned t=0;t<4;t++)apu_cycle(apu);
#endif
      while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
    }
    // NMI interrupt with a synthetic stack frame at the main-loop wait PC.
    c->k=0x80;c->pc=0x814a;c->db=0;c->dp=0;c->e=false;c->sp=0x1fb;cpu_setFlags(c,0x34);c->a=c->x=c->y=0;
    ref_ram[0x1fc]=0x30;ref_ram[0x1fd]=0x88;ref_ram[0x1fe]=0x80;ref_ram[0x1ff]=0x80;
    while(!(c->k==0x80 && c->pc==0x8088 && c->sp==0x1ff)) {
      assert(++steps<2000000);cpu_runOpcode(c);while(sn->dma->dmaBusy)dma_doDma(sn->dma);if(c->sp<minsp)minsp=c->sp;
    }
    // Only bypass the reference-attachment gate for this independently
    // constructed fixture, not in the production path.
    g_zenv.ast_reference_seeded=true;
        uint16 prev_x=link_x_coord, prev_y=link_y_coord;
        ZeldaRunFrameInternal(input,1);
        assert(native_samples==reference_samples);
        total_steps+=steps;
#ifdef AST_BOW_APPROACH_PROGRESSION
        if (frame==25560) approach_health=g_ram[0xf36f];
        if (frame>25560) {
#if defined(AST_ARMOS_CLEAR_PROGRESSION) || defined(AST_FIRST_TABLET_PROGRESSION)
          if (frame<=26424)
#endif
            assert(g_ram[0xf36f]==approach_health);
          if (!menu_frame && main_module_index==0x0a) menu_frame=frame;
          if (!bow_frame && menu_frame && main_module_index==3 && hud_cur_item==1 && current_item_y==3) bow_frame=frame;
          if (!red_dead && bow_frame && sprite_type[0]==0x84 && sprite_state[0]==6) red_dead=frame;
          if (!green_dead && red_dead && sprite_type[1]==0x83 && sprite_state[1]==6) green_dead=frame;
        }
#endif
        if (dungeon_room_index==0x52 && !submodule_index && !spiral_frame) spiral_frame=frame;
        if (dungeon_room_index==0x53) {
          if (!key_frame && prior_keys==0 && g_ram[0xf371]==1) key_frame=frame;
          if (!big_frame && !(prior_big&0x2000) && (WORD(g_ram[0xf368])&0x2000)) big_frame=frame;
          layer_changes+=prior_layer!=link_is_on_lower_level;
        }
        if (!chest_frame && dungeon_room_index==0x52 && big_frame && item_receipt_method==1) {
          assert(link_receiveitem_index==0x0b); chest_frame=frame;
        }
        if (!lock_frame && dungeon_room_index==0x52 && chest_frame && prior_keys==1 && g_ram[0xf371]==0) lock_frame=frame;
#ifdef AST_EYEGORE_PROGRESSION
        if (frame>22420 && dungeon_room_index==0x51) {
          if (!enemy_key && prior_keys==0 && g_ram[0xf371]==1) enemy_key=frame;
          if (enemy_key && !enemy_lock && prior_keys==1 && g_ram[0xf371]==0) enemy_lock=frame;
          if (!big_door && (dung_door_opened&0x8000)) big_door=frame;
        }
        if (!north && frame>22420 && submodule_index==2 && (dung_door_opened&0x8000)) north=frame;
#ifdef AST_HELPER_PROGRESSION
        if (frame>25116 && dungeon_room_index==0x41 && !submodule_index) {
          if (!helper_room) helper_room=frame;
          if (!helper_active) for (int k=0;k<16;k++)
            if (sprite_type[k]==0xd3 && sprite_state[k]==9) helper_active=frame;
          if (!bombos_start && link_player_handler_state==kPlayerState_Bombos) bombos_start=frame;
          if (bombos_start && !bombos_end && link_player_handler_state==kPlayerState_Ground) bombos_end=frame;
        }
#endif
#endif
#ifdef AST_ARMOS_CLEAR_PROGRESSION
        if (frame>26424 && dungeon_room_index==0x41 && player_is_indoors) {
          if (!pot_key && prior_keys==0 && g_ram[0xf371]==1) pot_key=frame;
          if (pot_key && !pot_lock && prior_keys==1 && g_ram[0xf371]==0) pot_lock=frame;
        }
        if (dungeon_room_index==0x31 && player_is_indoors) {
          unsigned armos=0;
          for(int k=0;k<16;k++) if(sprite_type[k]==0x53 && sprite_state[k]) armos++;
          if (armos==6 && !boss_loaded) boss_loaded=frame;
          if (boss_loaded && !boss_control && main_module_index==3 && !submodule_index) boss_control=frame;
          if (boss_control && !armos && !boss_defeated) boss_defeated=frame;
          if (boss_defeated && !heart_earned && g_ram[0xf36e]==0x58) heart_earned=frame;
          for(int k=0;k<10;k++) if(ancilla_type[k]==0x29 && ancilla_item_to_link[k]==0x37 && !falling_prize) falling_prize=frame;
          if (!tablet && g_ram[0xf37c]==1) tablet=frame;
          if (tablet && !receipt && main_module_index==0xa) receipt=frame;
        }
        if (tablet && !iris && main_module_index==0xf) iris=frame;
        if (iris && !outside && main_module_index==5 && !submodule_index && !player_is_indoors) outside=frame;
        if (outside && !moved && input && (prev_x!=link_x_coord || prev_y!=link_y_coord)) moved=frame;
#elif defined(AST_FIRST_TABLET_PROGRESSION)
        if (frame==26424) {
          assert(menu_frame && bow_frame && red_dead && green_dead);
          assert(dungeon_room_index==0x41 && submodule_index==5 && link_x_coord==0x0278 && link_y_coord==0x08c0);
          assert(approach_health==0x16 && g_ram[0xf379]==5 && sprite_type[0]==0xe1 && sprite_state[1]==0);
        }
        if (frame>26424 && dungeon_room_index==0x41) {
          if (!pot_key && !prior_keys && g_ram[0xf371]==1) pot_key=frame;
          if (!purchased && g_ram[0xf373]==2) {
            assert(pot_key && WORD(g_ram[0xf360])<initial_rupees && s[0x2373]==2);
            purchased=frame;
          }
          if (!stocked && purchased && g_ram[0xf379]==40) stocked=frame;
        }
        if (!boss_enter && dungeon_room_index==0x31) {
          assert(stocked && !g_ram[0xf371]); boss_enter=frame;
        }
        if (boss_enter && dungeon_room_index==0x31) {
          if (!boss_ready && !submodule_index && main_module_index==3) {
            for (int k=0;k<6;k++) assert(sprite_type[k]==0x53 && sprite_state[k]==9);
            boss_ready=frame;
          }
          if (boss_ready) for (int k=0;k<6;k++)
            if (!deaths[k] && sprite_type[k]==0x53 && sprite_state[k]==6) deaths[k]=frame;
          for (int k=0;k<16;k++) if (!heart_spawn && sprite_type[k]==0xea && sprite_state[k]==9) {
            for (int j=0;j<6;j++) assert(deaths[j]); heart_spawn=frame;
          }
          if (!heart_pickup && heart_spawn && (dung_savegame_state_bits&0x8000)) heart_pickup=frame;
          for (int k=0;k<5;k++) if (!prize_spawn && ancilla_type[k]==0x29 && ancilla_item_to_link[k]==0x37) {
            assert(heart_pickup); prize_spawn=frame;
          }
          if (!tablet && (g_ram[0xf37c]&1)) {assert(prize_spawn && item_receipt_method==3); tablet=frame;}
        }
        if (!saved && tablet && (s[0x237c]&1)) saved=frame;
        if (!returned && tablet && dungeon_room_index==0x54) {
          assert(saved && !item_receipt_method && main_module_index==0xf); returned=frame;
        }
#endif
        prior_keys=g_ram[0xf371]; prior_big=WORD(g_ram[0xf368]); prior_layer=link_is_on_lower_level;
    unsigned raw=0,out=0,extra=0,sram=0;
    for(unsigned i=0;i<0x20000;i++) if(g_ram[i]!=ref_ram[i]){raw++; if(i>=16 && !(i>=0xbd && i<=0xcd) && !(route!=kAstWorldLoad_Overworld && ((i>=0x7c && i<=0x7f)||(i>=0xb7 && i<=0xb9))) && !(i>minsp && i<=0x1ff)){if(i==0x74 || i==0x75) extra++; else {out++;fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]);}}}
    for(unsigned i=0;i<0x4000;i++)if(s[i]!=sn->cart->ram[i]){sram++;fprintf(stderr,"SRAM %04x %02x %02x\n",i,s[i],sn->cart->ram[i]);}
    unsigned vram=memcmp(g_zenv.ppu->vram,sn->ppu->vram,sizeof(sn->ppu->vram))!=0;
    if(vram){unsigned n=0;for(unsigned i=0;i<0x8000;i++)if(g_zenv.ppu->vram[i]!=sn->ppu->vram[i]){if(n++<30)fprintf(stderr,"VRAM %04x %04x %04x\n",i,g_zenv.ppu->vram[i],sn->ppu->vram[i]);}fprintf(stderr,"VRAM diff words %u\n",n);}
    unsigned cgram=memcmp(g_zenv.ppu->cgram,sn->ppu->cgram,sizeof(sn->ppu->cgram))!=0;
    unsigned oam=memcmp(g_zenv.ppu->oam,sn->ppu->oam,sizeof(sn->ppu->oam))!=0;
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%02x%04x,%u,%u,%u,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",week,id,f,frame,steps,raw,out,extra,sram,vram,cgram,oam,c->k,c->pc,g_ram[0x10],g_ram[0x11],route,input,prev_x,prev_y,link_x_coord,link_y_coord,WORD(ref_ram[0x22]),WORD(ref_ram[0x20]),link_player_handler_state,player_sleep_in_bed_state,link_countdown_for_dash,link_pose_during_opening,text_render_state,messaging_module,dialogue_message_index,flag_is_link_immobilized,link_pose_for_item,0);fflush(stdout);if(out || sram || vram || cgram || oam || extra) return 1;
      }
    }
#ifdef AST_EYEGORE_PROGRESSION
#ifdef AST_HELPER_PROGRESSION
#ifdef AST_BOW_APPROACH_PROGRESSION
#ifdef AST_ARMOS_CLEAR_PROGRESSION
    assert(frame==32558 && menu_frame>bombos_end && bow_frame>menu_frame && red_dead>bow_frame && green_dead>red_dead);
    fprintf(stderr,"ARMOS_CLEAR_FINAL,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%llu\n",frame,pot_key,pot_lock,boss_loaded,boss_control,boss_defeated,heart_earned,falling_prize,tablet,receipt,iris,outside,moved,uploads,total_steps);
    assert(pot_key>green_dead && pot_lock>pot_key && boss_loaded>pot_lock && boss_control>boss_loaded && boss_defeated>boss_control);
    assert(heart_earned>boss_defeated && falling_prize>boss_defeated && tablet>falling_prize && receipt>=tablet && iris>receipt && outside>iris && moved>=outside && uploads);
    assert(main_module_index==5 && !submodule_index && !player_is_indoors && !item_receipt_method);
    assert(g_ram[0xf37c]==1 && g_ram[0xf36e]==0x58 && g_ram[0xf36f]==0x58 && g_ram[0xf371]==255 && g_ram[0xf379]==4);
    assert(link_x_coord==0x0f50 && link_y_coord==0x0649);
#elif defined(AST_FIRST_TABLET_PROGRESSION)
    assert(frame==31462 && pot_key && purchased>pot_key && stocked>=purchased && boss_enter>stocked && boss_ready>=boss_enter);
    for (int k=0;k<6;k++) assert(deaths[k]>boss_ready && deaths[k]<heart_spawn);
    assert(heart_pickup>heart_spawn && prize_spawn>=heart_pickup && tablet>prize_spawn && saved>=tablet && returned>=saved);
    assert(dungeon_room_index==0x54 && main_module_index==4 && !submodule_index && !item_receipt_method);
    assert(g_ram[0xf37c]==1 && (s[0x237c]&1) && g_ram[0xf36e]==88 && g_ram[0xf36f]==88);
    fprintf(stderr,"FIRST_TABLET_FINAL,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%llu\n",
      frame,pot_key,purchased,stocked,boss_enter,boss_ready,deaths[0],deaths[1],deaths[2],deaths[3],deaths[4],deaths[5],heart_spawn,heart_pickup,prize_spawn,tablet,saved,returned,total_steps);
#else
    assert(frame==26424 && menu_frame>bombos_end && bow_frame>menu_frame && red_dead>bow_frame && green_dead>red_dead);
    assert(dungeon_room_index==0x41 && submodule_index==5 && link_x_coord==0x0278 && link_y_coord==0x08c0);
    assert(approach_health==0x16 && g_ram[0xf379]==5 && sprite_type[0]==0xe1 && sprite_state[1]==0);
#endif
    fprintf(stderr,"BOW_APPROACH_FINAL,%u,%u,%u,%u,%u,%u,%llu\n",frame,menu_frame,bow_frame,red_dead,green_dead,approach_health,total_steps);
#else
    assert(frame==25966 && helper_room>north && helper_active>=helper_room && bombos_start>=helper_active && bombos_end>bombos_start);
    assert(dungeon_room_index==0x41 && !submodule_index && link_player_handler_state==kPlayerState_Ground);
#endif
    fprintf(stderr,"HELPER_FINAL,%u,%u,%u,%u,%u,%llu\n",frame,helper_room,helper_active,bombos_start,bombos_end,total_steps);
#else
    assert(frame==25116);
#endif
    assert(spiral_frame && key_frame>spiral_frame && big_frame>key_frame);
    assert(layer_changes>=2 && chest_frame>big_frame && lock_frame>chest_frame);
    assert(enemy_key>lock_frame && enemy_lock>enemy_key && big_door>enemy_lock && north>big_door);
#ifndef AST_HELPER_PROGRESSION
    assert(submodule_index==2);
#endif
#ifndef AST_ARMOS_CLEAR_PROGRESSION
#ifndef AST_FIRST_TABLET_PROGRESSION
    assert(main_module_index==3 && !item_receipt_method);
#endif
    assert(g_ram[0xf371]==0 && (WORD(g_ram[0xf368])&0x2000));
#endif
    fprintf(stderr,"EYEGORE_FINAL,%u,%u,%u,%u,%u,%llu\n",frame,enemy_key,enemy_lock,big_door,north,total_steps);
#else
    assert(frame==22420 && spiral_frame && key_frame>spiral_frame && big_frame>key_frame);
    assert(layer_changes>=2 && chest_frame>big_frame && lock_frame>chest_frame);
    assert(dungeon_room_index==0x51 && main_module_index==3 && !submodule_index);
    assert(link_x_coord==0x03d8 && link_y_coord==0x0b78 && !item_receipt_method);
    assert(g_ram[0xf371]==0 && (WORD(g_ram[0xf368])&0x2000));
    fprintf(stderr,"BASEMENT_FINAL,%u,%u,%u,%u,%u,%u,%u,%llu\n",frame,spiral_frame,key_frame,big_frame,chest_frame,lock_frame,layer_changes,total_steps);
#endif
    Sprite_SetAstCounterSource(NULL,NULL);
  }
  snes_free(sn);
  free(orig); free(assets); free((void*)supplement);
  return 0;
}
