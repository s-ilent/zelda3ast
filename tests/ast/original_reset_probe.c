#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_boot.h"
#include "snes/ppu.h"
#include "snes/dma.h"
#include "snes/apu.h"

// Test-only device model: independent register readback and an idle stream.
// No BIOS or packet payload is supplied. Model an unavailable modem by
// returning zero for test-register reads. Do not use the open bus as evidence.
static bool modem_available;
static uint8_t modem_registers[8];
static unsigned clock_requests, status_reads, mmc_writes;
uint8_t __real_snes_cpuRead(Snes *, uint32_t);
void __real_snes_cpuWrite(Snes *, uint32_t, uint8_t);
static bool IsModemRegister(uint32_t adr) {
  return ((adr >> 16) & 0x7f) < 0x40 && (adr & 0xffff) >= 0x2188 && (adr & 0xffff) <= 0x219f;
}
uint8_t __wrap_snes_cpuRead(Snes *sn, uint32_t adr) {
  uint8_t value = __real_snes_cpuRead(sn, adr);
  if (IsModemRegister(adr)) {
    unsigned reg = adr & 0xff;
    switch (reg) {
    case 0x88: case 0x89: case 0x8e: case 0x8f:
      value = modem_available ? modem_registers[reg - 0x88] : 0;
      break;
    case 0x90: value = 0; status_reads++; break;
    default: assert(!"unsupported modem read");
    }
    sn->openBus = value;
  }
  return value;
}
void __wrap_snes_cpuWrite(Snes *sn, uint32_t adr, uint8_t value) {
  if (IsModemRegister(adr)) {
    unsigned reg = adr & 0xff;
    switch (reg) {
    case 0x88: case 0x89: case 0x8e: case 0x8f:
      if (modem_available) modem_registers[reg - 0x88] = value;
      break;
    case 0x91: assert(value == 1); clock_requests++; break;
    case 0x92: assert(value == 0 || value == 1); break;
    case 0x93: assert(!value); break;
    case 0x94: assert(value == 1); break;
    default: assert(!"unsupported modem write");
    }
  }
  // Observe the original map selection; existing LoROM is fixed. No
  // mapped cartridge data is consumed in this prefix after these writes.
  if ((adr & 0xffff) == 0x5000 && adr >> 16 <= 0x0e) {
    static const uint32_t addresses[] = {0x025000,0x045000,0x055000,0x065000,0x035000,0x0e5000};
    assert(mmc_writes < 6 && adr == addresses[mmc_writes]);
    assert(value == (mmc_writes < 3 ? 0 : 0x80));
    mmc_writes++;
  }
  __real_snes_cpuWrite(sn, adr, value);
}

// Cold reset only. No WRAM/SRAM fixture, reference copy or PC assignment.
// The optional continuation uses the explicitly modeled modem above.
int main(int argc, char **argv) {
  assert(argc == 5 || argc == 6);
  bool extend = argc == 6;
  assert(!extend || !strcmp(argv[5], "idle") || !strcmp(argv[5], "unavailable"));
  modem_available = extend && !strcmp(argv[5], "idle");
  assert(ZeldaAstContinueOriginalBoot(kAstBootModemIdle) == kAstBootInvalidPhase);
  size_t os, ss, as;
  uint8 *original = ReadWholeFile(argv[1], &os);
  uint8 *supplement = ReadWholeFile(argv[2], &ss);
  uint8 *assets = ReadWholeFile(argv[3], &as);
  unsigned week = atoi(argv[4]);
  assert(original && supplement && assets && week >= 1 && week <= 4);
  assert(ZeldaInstallAssetPack(assets, as));
  assert(ZeldaAstBeginOriginalBoot(supplement, ss, original, os, week) == kAstBootInvalidInput);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week % 4 + 1) == kAstBootInvalidInput);
  assert(ZeldaAstBeginOriginalBoot(original, os, NULL, 0, week) == kAstBootInvalidInput);
  supplement[0xf800c] ^= 2;
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootInvalidInput);
  supplement[0xf800c] ^= 2;
  assert(!g_zenv.ram);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootNeedsBsxDetection);
  assert(ZeldaAstOriginalCampaign() && !g_zenv.ast_reference_seeded);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootAlreadyInitialized);

  uint8 ref_ram[0x20000];
  Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, original, os, 0x4000);
  snes_reset(sn, true);
  Cpu *c = sn->cpu;
  assert(c->k == 0 && c->pc == 0xffa5);
  unsigned steps = 0;
  while (c->k != 0x80 || c->pc != 0x8b6f) {
    assert(++steps < 100);
    cpu_runOpcode(c);
    while (sn->dma->dmaBusy) dma_doDma(sn->dma);
  }
  assert(steps == 29);
  assert(!sn->nmiEnabled && !sn->dma->dmaBusy);
  assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
  assert(sn->ppu->brightness == 0 && g_zenv.ppu->brightness == 0);
  assert(!memcmp(sn->ppu->vram, g_zenv.ppu->vram, sizeof(sn->ppu->vram)));
  assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
  assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
  assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
  unsigned raw = 0, outside_stack = 0;
  for (unsigned i = 0; i < 0x20000; ++i) {
    if (ref_ram[i] != g_zenv.ram[i]) {
      ++raw;
      if (i <= c->sp || i > 0x1ff) ++outside_stack;
    }
  }
  assert(raw == 7 && outside_stack == 0 && c->sp == 0x1f8);
  assert(!ref_ram[0x1ffec] && !g_zenv.ram[0x1ffec]);
  assert(!g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
  printf("%u,%u,%02x%04x,%04x,%u,%u,0,0,0,0,needs-bsx-detection\n",
         week, steps, c->k, c->pc, c->sp, raw, outside_stack);
  if (extend) {
    assert(ZeldaAstContinueOriginalBoot((AstBootModem)99) == kAstBootInvalidInput);
    AstBootModem modem = modem_available ? kAstBootModemIdle : kAstBootModemUnavailable;
    assert(ZeldaAstContinueOriginalBoot(modem) == kAstBootNeedsFirstNmi);
    assert(ZeldaAstContinueOriginalBoot(modem) == kAstBootInvalidPhase);
    while (c->k != 0x80 || c->pc != 0x8088) {
      assert(++steps < 6000);
      cpu_runOpcode(c);
      while (sn->dma->dmaBusy) dma_doDma(sn->dma);
    }
    assert(sn->nmiEnabled && sn->autoJoyRead && sn->fastMem && !sn->dma->dmaBusy);
    assert(!ref_ram[0x12] && !g_ram[0x12]);
    assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
    assert(!memcmp(sn->ppu->vram, g_zenv.ppu->vram, sizeof(sn->ppu->vram)));
    assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
    assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
    assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
    assert(c->sp == 0x1ff);
    raw = outside_stack = 0;
    for (unsigned i = 0; i < 0x20000; i++) {
      if (ref_ram[i] != g_ram[i]) {
        raw++;
        // $8840 clears low WRAM, then restores its two-byte return address.
        if (i != 0x1fe && i != 0x1ff) outside_stack++;
      }
    }
    assert(raw == 2 && !outside_stack);
    assert(clock_requests == (unsigned)modem_available && status_reads == 1 && mmc_writes == 6);
    assert(!g_zenv.ast_reference_seeded && !g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
    printf("%u,%u,%02x%04x,%04x,%u,%u,0,0,0,0,%s,%u,%04x,%02x,%02x,%u,needs-first-nmi\n",
           week, steps, c->k, c->pc, c->sp, raw, outside_stack, argv[5],
           g_ram[0x1ffec], WORD(g_ram[0x1fffa]), g_ram[0x1fff9], g_ram[0x1ffff], WORD(g_ram[0x2b2]));
  }
  snes_free(sn);
  free(original);
  free(supplement);
  return 0;
}
