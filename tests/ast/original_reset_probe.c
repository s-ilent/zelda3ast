#define main ast_previous_probe_main
#include "compare_probe.c"
#undef main
#include "src/ast_boot.h"
#include "src/ast_save.h"
#include "snes/ppu.h"
#include "snes/dma.h"
#include "snes/apu.h"
#include "src/spc_player.h"
#include "src/audio.h"

// Test-only device model: independent register readback and an idle stream.
// No BIOS or packet payload is supplied. Model an unavailable modem by
// returning zero for test-register reads. Do not use the open bus as evidence.
static bool modem_available, watch_scratch;
static const uint8 *world_supplement;
// Synthetic per-bus-access cadence only during synchronous transfer. Between
// transactions both logical boot paths leave audio time frozen.
static bool audio_bus, audio_transfer, audio_entered, audio_finished;
static unsigned audio_writes;
static DspRegWriteHistory reference_history;
static void AudioTick(Snes *sn) {
  if (!audio_bus) return;
  Apu *a = sn->apu;
  if (audio_transfer && !a->cpuCyclesLeft) {
    if (!audio_entered && a->spc->pc == 0x0a01) {
      audio_entered = true;
      a->hist.count = 0;
    } else if (audio_entered && !audio_finished && a->spc->pc == 0x08ca) {
      audio_finished = true;
      reference_history = a->hist;
    }
  }
  apu_cycle(a);
}
static unsigned scratch_written, scratch_read_early;
static unsigned ScratchBit(uint32_t adr) {
  unsigned off = adr & 0xffff;
  if ((adr >> 16) != 0x7e && ((adr >> 16) & 0x7f) >= 0x40) return 0;
  if (off < 16) return 1u << off;
  if (off >= 0xc8 && off <= 0xcd) return 1u << (16 + off - 0xc8);
  return 0;
}
static uint8_t modem_registers[8];
static unsigned clock_requests, status_reads, mmc_writes;
uint8_t __real_snes_cpuRead(Snes *, uint32_t);
void __real_snes_cpuWrite(Snes *, uint32_t, uint8_t);
static bool IsModemRegister(uint32_t adr) {
  return ((adr >> 16) & 0x7f) < 0x40 && (adr & 0xffff) >= 0x2188 && (adr & 0xffff) <= 0x219f;
}
uint8_t __wrap_snes_cpuRead(Snes *sn, uint32_t adr) {
  AudioTick(sn);
  if (watch_scratch) {
    unsigned bit = ScratchBit(adr);
    if (!(scratch_written & bit)) scratch_read_early |= bit;
  }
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
  AudioTick(sn);
  if (audio_bus && ((adr >> 16) & 0x7f) < 0x40 && (adr & 0xffff) >= 0x2140 && (adr & 0xffff) <= 0x2143) audio_writes++;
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
  if (watch_scratch) scratch_written |= ScratchBit(adr);
  __real_snes_cpuWrite(sn, adr, value);
}

// Reference cartridge save window, as audited by original_world_prefix_probe.
uint8_t __real_cart_read(Cart *, uint8_t, uint16_t);
void __real_cart_write(Cart *, uint8_t, uint16_t, uint8_t);
uint8_t __wrap_cart_read(Cart *c, uint8_t bank, uint16_t addr) {
  if (world_supplement && bank >= 0x4a && bank <= 0x4f && addr >= 0x8000) return world_supplement[(bank - 0x20)*0x8000u + (addr & 0x7fff)];
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000)
    return c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000];
  return __real_cart_read(c, bank, addr);
}
void __wrap_cart_write(Cart *c, uint8_t bank, uint16_t addr, uint8_t v) {
  if (bank >= 0x10 && bank <= 0x12 && addr >= 0x5000 && addr < 0x6000) {
    c->ram[(bank - 0x10) * 0x1000 + addr - 0x5000] = v;
    return;
  }
  __real_cart_write(c, bank, addr, v);
}

// Observe the actual original CPU path: the cartridge reset prefix does not
// execute the separate SPC driver startup or either bank upload routine.
// This is not proof about pre-cartridge BIOS state or physical APU timing.
static void RunColdOpcode(Cpu *c) {
  unsigned addr = ((unsigned)c->k << 16) | c->pc;
  assert(addr != 0x80894d && addr != 0x80895f && addr != 0x808971 &&
         addr != 0x8088d4);
  cpu_runOpcode(c);
}

// Independently construct the chosen platform APU input using the actual
// original driver upload on a separate reference CPU, through real IPL.
// No cartridge CPU/WRAM/PPU state from this synthetic caller is transferred.
static void PreparePlatformSpc(Snes *target, uint8 *original, size_t size) {
  uint8 platform_ram[0x20000];
  Snes *platform = snes_init(platform_ram);
  cart_load(platform->cart, 1, original, size, 0x4000);
  snes_reset(platform, true);
  Cpu *c = platform->cpu;
  c->k = c->db = 0x80; c->pc = 0x894d;
  c->e = false; c->mf = c->xf = c->i = true;
  c->sp = 0x1fd; platform_ram[0x1fe] = 0xff; platform_ram[0x1ff] = 0x7f;
  audio_bus = true;
  unsigned n = 0;
  while (c->k != 0x80 || c->pc != 0x8000) {
    assert(++n < 5000000); cpu_runOpcode(c);
  }
  for (n = 0; platform->apu->romReadable || platform->apu->spc->pc != 0x0873 || platform->apu->cpuCyclesLeft; n++) {
    assert(n < 100000); apu_cycle(platform->apu);
  }
  audio_bus = false;
  Apu *empty = target->apu;
  target->apu = platform->apu;
  platform->apu = empty;
  snes_free(platform);
}

// Isolated operation-selection test. Run the actual $89:A215 hook until
// it either returns or calls the unported spawn routine. No spawn/RNG stub.
static int CheckInventoryBeePredicate(const char *path, unsigned week) {
  size_t size; uint8 *rom = ReadWholeFile(path, &size);
  assert(rom && size == 0x100000 && week >= 1 && week <= 4);
  uint8 ref[0x20000]; Snes *sn = snes_init(ref);
  cart_load(sn->cart, 1, rom, size, 0x4000);
  unsigned cases = 0, required = 0;
  for (unsigned module = 0; module < 2; module++)
  for (unsigned sword = 0; sword < 2; sword++)
  for (unsigned event = 0; event < 2; event++)
  for (unsigned bottles = 0; bottles < 16; bottles++)
  for (unsigned actor = 0; actor < 5; actor++)
  for (unsigned slot = 0; slot < 16; slot += 15) {
    snes_reset(sn, true); memset(g_ram, 0, 0x20000);
    g_ram[0x10] = ref[0x10] = module ? 0x17 : 3;
    g_ram[0x2b2] = ref[0x2b2] = (week-1)*2;
    g_ram[0xf359] = ref[0xf359] = sword;
    g_ram[0x1e0a] = ref[0x1e0a] = event;
    for(unsigned j=0;j<4;j++)g_ram[0xf35c+j]=ref[0xf35c+j]=(bottles&(1u<<j))?8:0;
    sprite_state[slot] = ref[0xdd0+slot] = actor >= 2 ? 9 : 0;
    sprite_type[slot] = ref[0xe20+slot] = actor == 2 ? 0x79 : 0xb2;
    sprite_head_dir[slot] = ref[0xeb0+slot] = actor == 1 || actor == 2 || actor == 4;
    Cpu *c=sn->cpu; c->k=0x89; c->pc=0xa215; c->db=0x86; c->e=false;
    c->mf=c->xf=c->i=true; c->sp=0x1ff;
    unsigned steps=0;
    while(c->pc!=0xa25c && c->pc!=0xa267) {assert(++steps<1000 && c->k==0x89); cpu_runOpcode(c);}
    bool spawn = c->pc==0xa25c;
    assert(spawn==Sprite_AstNeedsInventoryBee());
    assert(!memcmp(ref,g_ram,0x20000));
    required+=spawn; cases++;
  }
  printf("bee-predicate,%u,%u,%u\n",week,cases,required);
  snes_free(sn);free(rom);return 0;
}

// Cold reset only. Optional raw persistent SRAM; no WRAM fixture or PC assignment.
// The optional continuation uses the explicitly modeled modem above.
int main(int argc, char **argv) {
  if (argc == 4 && !strcmp(argv[3], "bee-predicate")) return CheckInventoryBeePredicate(argv[1], atoi(argv[2]));
  assert((argc >= 5 && argc <= 8) || argc == 12 || argc == 13 || argc == 14 || argc == 15);
  bool opening = argc == 15;
  assert(!opening || !strcmp(argv[14], "opening"));
  bool audio = argc >= 14;
  assert(!audio || !strcmp(argv[13], "platform-spc"));
  assert(ZeldaAstBootInitializePlatformSpc() == kAstBootInvalidPhase);
  bool save = argc >= 12;
  bool world = argc >= 13;
  assert(!world || !strcmp(argv[12], "world"));
  assert(ZeldaAstBootGetPhase() == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootInvalidPhase, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsWorldNmi, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsWorldMain, 0) == kAstBootInvalidPhase);
  unsigned identity = save ? atoi(argv[8]) : 0, avatar = save ? atoi(argv[9]) : 0;
  uint8 initial_sram[0x4000] = {0};
  if (save && strcmp(argv[10], "fresh")) {
    assert(AstSaveRead(argv[10], initial_sram) == kAstSaveOk);
  }
  bool extend = argc >= 6;
  bool first_nmi = argc >= 7;
  bool first_main = argc >= 8;
  assert(!first_main || !strcmp(argv[7], "main"));
  assert(ZeldaAstBootAdvance(kAstBootNeedsSaveNmi, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsSaveMain, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsNmi, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsMain, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsSecondMain, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsThirdNmi, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsThirdMain, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsFirstMain, 0) == kAstBootInvalidPhase);
  assert(ZeldaAstBootAdvance(kAstBootNeedsSecondNmi, 0) == kAstBootInvalidPhase);
  uint16 input = first_nmi ? strtoul(argv[6], NULL, 16) : 0;
  assert(ZeldaAstBootAdvance(kAstBootNeedsFirstNmi, input) == kAstBootInvalidPhase);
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
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week % 4 + 1) == kAstBootOriginalMismatch);
  assert(ZeldaAstBeginOriginalBoot(original, os, NULL, 0, week) == kAstBootInvalidInput);
  // Corrupt bytes outside the structural header, proving full-image checks.
  original[0x12345] ^= 1;
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootOriginalMismatch);
  original[0x12345] ^= 1;
  supplement[0x1fffff] ^= 1;
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootSupplementMismatch);
  supplement[0x1fffff] ^= 1;
  assert(!g_zenv.ram);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootNeedsBsxDetection);
  assert(ZeldaAstBootGetPhase() == kAstBootNeedsBsxDetection);
  assert(ZeldaAstBootAdvance(kAstBootNeedsBsxDetection, input) == kAstBootInvalidPhase);
  assert(ZeldaAstBootGetPhase() == kAstBootNeedsBsxDetection);
  assert(ZeldaAstOriginalCampaign() && !g_zenv.ast_reference_seeded);
  assert(ZeldaAstBeginOriginalBoot(original, os, supplement, ss, week) == kAstBootAlreadyInitialized);

  if (save) {
    assert(ZeldaAstBootSetPersistentInput(initial_sram, sizeof(initial_sram)-1, identity, avatar) == kAstBootInvalidInput);
    assert(ZeldaAstBootSetPersistentInput(initial_sram, sizeof(initial_sram), 0, avatar) == kAstBootInvalidInput);
    assert(ZeldaAstBootSetPersistentInput(initial_sram, sizeof(initial_sram), identity, 2) == kAstBootInvalidInput);
    bool fresh = !strcmp(argv[10], "fresh");
    assert(ZeldaAstBootSetPersistentInput(fresh ? NULL : initial_sram, fresh ? 0 : sizeof(initial_sram), identity, avatar) == kAstBootNeedsBsxDetection);
    assert(ZeldaAstBootSetPersistentInput(NULL, 0, identity, avatar) == kAstBootInvalidPhase);
    initial_sram[0x2416] = identity; initial_sram[0x2417] = 0; initial_sram[0x1c] = avatar;
  }
  uint8 ref_ram[0x20000];
  Snes *sn = snes_init(ref_ram);
  cart_load(sn->cart, 1, original, os, 0x4000);
  snes_reset(sn, true);
  if (save) memcpy(sn->cart->ram, initial_sram, sizeof(initial_sram));
  if (audio) {
    assert(ZeldaAstBootInitializePlatformSpc() == kAstBootNeedsBsxDetection);
    assert(ZeldaAstBootInitializePlatformSpc() == kAstBootInvalidPhase);
    PreparePlatformSpc(sn, original, os);
    // At the first original driver timer wait, the IPL's last output
    // port values are still visible. This is a modeled frozen cadence,
    // not a claim that those ports stay unchanged in real hardware time.
    assert(sn->apu->outPorts[0] == 0x8b && sn->apu->outPorts[1] == 0xbb && !sn->apu->outPorts[2] && !sn->apu->outPorts[3]);
    assert(!memcmp(sn->apu->dsp->ram, g_zenv.player->dsp->ram, 0x80));
    assert(g_zenv.player->original_ast);
    SpcPlayer_CopyVariablesToRam(g_zenv.player);
    for (unsigned j = 0; j < 0x10000; j++) {
      if (j == 0xf1 || j == 0xf2 || j == 0xf4 || j == 0xf5 || j == 0xfa || (j >= 0x1cc && j <= 0x1cf)) continue;
      assert(g_zenv.player->ram[j] == sn->apu->ram[j]);
    }
  }
  Cpu *c = sn->cpu;
  assert(c->k == 0 && c->pc == 0xffa5);
  unsigned steps = 0;
  while (c->k != 0x80 || c->pc != 0x8b6f) {
    assert(++steps < 100);
    RunColdOpcode(c);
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
      RunColdOpcode(c);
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
    if (first_nmi) {
      assert(ZeldaAstBootAdvance(kAstBootNeedsFirstNmi, input) == kAstBootNeedsFirstMain);
      assert(ZeldaAstBootAdvance(kAstBootNeedsFirstNmi, input) == kAstBootInvalidPhase);
      uint16 reversed = 0, bits = input;
      for (unsigned i = 0; i < 16; i++, bits >>= 1)
        reversed = (reversed << 1) | (bits & 1);
      sn->portAutoRead[0] = reversed;
      // Ask the actual CPU interrupt machinery to enter the original NMI
      // vector. No manually constructed interrupt frame or register fixture.
      c->nmiWanted = true;
      unsigned n = 0, minsp = c->sp;
      do {
        assert(++n < 1000);
        RunColdOpcode(c);
        while (sn->dma->dmaBusy) dma_doDma(sn->dma);
        if (c->sp < minsp) minsp = c->sp;
      } while (c->k != 0x80 || c->pc != 0x8088 || c->sp != 0x1ff);
      assert(ref_ram[0x12] == 1 && nmi_boolean && !g_zenv.ast_reference_seeded);
      raw = outside_stack = 0;
      for (unsigned i = 0; i < 0x20000; i++) if (ref_ram[i] != g_ram[i]) {
        raw++;
        if (i <= minsp || i > 0x1ff) { outside_stack++; fprintf(stderr,"WRAM %05x %02x %02x\n",i,g_ram[i],ref_ram[i]); }
      }
      unsigned vraw = 0, voutside = 0;
      for (unsigned i = 0; i < 0x8000; i++) if (sn->ppu->vram[i] != g_zenv.vram[i]) {
        vraw++;
        // The first animated tile DMA reads $7E:0000..03FF into VRAM 0.
        // Its $01F0..01FF portion includes live CPU stack bytes. Native
        // has no CPU stack; do not synthesize those bytes or mask other VRAM.
        if (i < 0xf8 || i > 0xff) { voutside++; fprintf(stderr,"VRAM %04x %04x %04x\n",i,g_zenv.vram[i],sn->ppu->vram[i]); }
      }
      assert(n == (audio ? 306 : 310));
      fprintf(stderr,"NMI n=%u minsp=%04x raw=%u out=%u vraw=%u vout=%u\n",n,minsp,raw,outside_stack,vraw,voutside);
      assert(!outside_stack && !voutside);
      assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
      assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
      assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
      assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
      assert(sn->ppu->brightness == g_zenv.ppu->brightness);
      printf("%u,%s,%04x,%u,%02x%04x,%04x,%u,%u,%u,%u,0,0,0,needs-first-main\n", week, argv[5],input,n,c->k,c->pc,minsp,raw,outside_stack,vraw,voutside);
      if (first_main) {
        uint16 native_stack_dma[8], reference_stack_dma[8];
        memcpy(native_stack_dma, g_zenv.vram + 0xf8, sizeof(native_stack_dma));
        memcpy(reference_stack_dma, sn->ppu->vram + 0xf8, sizeof(reference_stack_dma));
        unsigned initial_vraw = vraw;
        assert(ZeldaAstBootAdvance(kAstBootNeedsSecondNmi, 0) == kAstBootInvalidPhase);
        assert(ZeldaAstBootAdvance(kAstBootNeedsFirstMain, 0) == kAstBootNeedsSecondNmi);
        assert(ZeldaAstBootAdvance(kAstBootNeedsFirstMain, 0) == kAstBootInvalidPhase);
        for (unsigned phase = 0; phase < 2; phase++) {
          if (phase) {
            // Change input for the second interrupt, exercising fresh edges.
            uint16 next = input ^ 0x0102, reversed = 0;
            assert(ZeldaAstBootAdvance(kAstBootNeedsSecondNmi, next) == kAstBootNeedsSecondMain);
            assert(ZeldaAstBootAdvance(kAstBootNeedsSecondNmi, next) == kAstBootInvalidPhase);
            for (unsigned j = 0; j < 16; j++, next >>= 1)
              reversed = (reversed << 1) | (next & 1);
            sn->portAutoRead[0] = reversed;
            c->nmiWanted = true;
            watch_scratch = true;
          }
          n = 0; minsp = c->sp;
          do {
            assert(++n < 100000);
            RunColdOpcode(c);
            while (sn->dma->dmaBusy) dma_doDma(sn->dma);
            if (c->sp < minsp) minsp = c->sp;
          } while (c->k != 0x80 || c->pc != 0x8088 || c->sp != 0x1ff);
          assert(n == (phase ? (audio ? 208 : 212) : modem_available ? 80709 : 80924));
          assert(ref_ram[0x10] == 0 && ref_ram[0x11] == 1 && ref_ram[0xb0] == 1);
          assert(ref_ram[0x12] == phase && nmi_boolean == phase && !g_zenv.ast_reference_seeded);
          raw = outside_stack = 0;
          unsigned scratch = 0;
          for (unsigned j = 0; j < 0x20000; j++) if (ref_ram[j] != g_ram[j]) {
            raw++;
            // Direct-page residue: relocated indirect intro dispatch pointer
            // $00..02 and graphics conversion pointer $04..05. No other DP
            // differences are accepted. Next consumer is audited below.
            if (j <= 2 || j == 4 || j == 5) scratch |= 1u << j;
            else if (j <= 0x1ee || j > 0x1ff) outside_stack++;
          }
          assert(raw == (phase ? 14 : 21) && !outside_stack);
          assert(scratch == (phase ? 0x34 : 0x37));
          // Only the already observed D3 stack DMA differences may remain.
          assert(!memcmp(native_stack_dma, g_zenv.vram + 0xf8, sizeof(native_stack_dma)));
          assert(!memcmp(reference_stack_dma, sn->ppu->vram + 0xf8, sizeof(reference_stack_dma)));
          assert(!memcmp(sn->ppu->vram, g_zenv.vram, 0xf8 * 2));
          assert(!memcmp(sn->ppu->vram + 0x100, g_zenv.vram + 0x100, (0x8000 - 0x100) * 2));
          assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
          assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
          assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
          assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
          assert(sn->ppu->brightness == g_zenv.ppu->brightness);
          printf("%u,%s,%04x,%u,%u,%02x%04x,%04x,%u,%02x,0,%u,0,0,0,0\n",
                 week,argv[5],input,phase,n,c->k,c->pc,minsp,raw,scratch,initial_vraw);
        }
        // Reference-only scratch liveness audit, not another compared frame.
        // All five differing direct-page bytes must be overwritten before
        // any read during the following NMI/main prefix.
        n = 0; minsp = c->sp;
        while ((scratch_written & 0x37) != 0x37) {
          assert(++n < 100000);
          RunColdOpcode(c);
          while (sn->dma->dmaBusy) dma_doDma(sn->dma);
          if(c->sp<minsp) minsp=c->sp;
        }
        assert(!(scratch_read_early & 0x37));
        assert(!g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
        assert(ZeldaAstBootAdvance(kAstBootNeedsSecondMain, 0) == kAstBootNeedsThirdNmi);
        assert(ZeldaAstBootAdvance(kAstBootNeedsSecondMain, 0) == kAstBootInvalidPhase);
        for (unsigned stage = 0; stage < 3; stage++) {
          if (stage == 1) {
            scratch_written = scratch_read_early = 0;
            assert(ZeldaAstBootAdvance(kAstBootNeedsThirdMain, 0) == kAstBootInvalidPhase);
            assert(ZeldaAstBootAdvance(kAstBootNeedsThirdNmi, input) == kAstBootNeedsThirdMain);
            assert(ZeldaAstBootAdvance(kAstBootNeedsThirdNmi, input) == kAstBootInvalidPhase);
            sn->portAutoRead[0] = reversed;
            c->nmiWanted = true;
          } else if (stage == 2) {
            assert(ZeldaAstBootAdvance(kAstBootNeedsThirdMain, 0) == kAstBootNeedsFourthNmi);
            assert(ZeldaAstBootAdvance(kAstBootNeedsThirdMain, 0) == kAstBootInvalidPhase);
          }
          if (stage) { n = 0; minsp = c->sp; }
          do {
            assert(++n < 1200000);
            RunColdOpcode(c);
            while (sn->dma->dmaBusy) dma_doDma(sn->dma);
            if (c->sp < minsp) minsp = c->sp;
          } while (c->k != 0x80 || c->pc != 0x8088 || c->sp != 0x1ff);
          unsigned expected_steps = stage == 0 ? (modem_available ? 460817 : 460824) :
                                    stage == 1 ? 185 : (modem_available ? 1025028 : 1025035);
          assert(n == expected_steps - (audio && stage == 1 ? 4 : 0));
          assert(minsp == (stage == 0 ? 0x1f5 : stage == 1 ? 0x1ee : 0x1f3));
          assert(ref_ram[0x10] == 0 && ref_ram[0x11] == 1 && ref_ram[0xb0] == (stage == 2 ? 3 : 2));
          assert(ref_ram[0x12] == (stage == 1) && nmi_boolean == (stage == 1));
          assert(!g_zenv.ast_reference_seeded && !g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
          // Report raw assembly pointer residue, with exact stage-specific
          // offsets, in addition to all bytes outside that residue and stack.
          // $08 is not consumed by the following glyph initializer; see audit.
          unsigned expected_dp = stage == 0 ? 0xc70f : stage == 1 ? 0xc70c : input ? 0x412f : 0x412c;
          unsigned dp = 0;
          raw = outside_stack = 0;
          for (unsigned j = 0; j < 0x20000; j++) if (ref_ram[j] != g_ram[j]) {
            raw++;
            if (j < 16) dp |= 1u << j;
            else if (j <= 0x1ee || j > 0x1ff) outside_stack++;
          }
          assert(raw == (stage == 0 ? 22 : stage == 1 ? 18 : input ? 21 : 19));
          assert(dp == expected_dp && !outside_stack);
          assert(!memcmp(native_stack_dma, g_zenv.vram + 0xf8, sizeof(native_stack_dma)));
          assert(!memcmp(reference_stack_dma, sn->ppu->vram + 0xf8, sizeof(reference_stack_dma)));
          assert(!memcmp(sn->ppu->vram, g_zenv.vram, 0xf8 * 2));
          assert(!memcmp(sn->ppu->vram + 0x100, g_zenv.vram + 0x100, (0x8000 - 0x100) * 2));
          assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
          assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
          assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
          assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
          assert(sn->ppu->brightness == g_zenv.ppu->brightness);
          assert(!memcmp(g_ram + 0x15b00, ref_ram + 0x15b00, 513 * 2));
          assert(!memcmp(g_ram + 0x171c0, ref_ram + 0x171c0, 366 * 2));
          if (stage == 2) {
            assert(!memcmp(g_ram + 0x2000, ref_ram + 0x2000, 0x4000));
            // Old second-main pointer residue: every differing byte except
            // $08 is overwritten before use; $08 is neither read nor written
            // in the third NMI and glyph-preparation main iteration.
            assert((scratch_written & 0xc70f) == 0xc60f);
            assert(!(scratch_read_early & 0xc70f));
          }
          printf("%u,%s,%04x,%u,%u,%02x%04x,%04x,%u,%04x,0,%u,0,0,0,0,%04x,%04x\n",
                 week,argv[5],input,stage,n,c->k,c->pc,minsp,raw,dp,initial_vraw,
                 stage == 2 ? scratch_written & 0xc70f : 0,
                 stage == 2 ? scratch_read_early & 0xc70f : 0);
        }
        unsigned previous_scratch = input ? 0x412f : 0x412c;
        for (unsigned stage = 0; stage < 6; stage++) {
          scratch_written = scratch_read_early = 0;
          bool irq = !(stage & 1);
          unsigned step = 3 + stage / 2;
          if (irq) {
            assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsMain, 0) == kAstBootInvalidPhase);
            assert(ZeldaAstBootAdvance(step == 3 ? kAstBootNeedsFourthNmi : kAstBootNeedsGraphicsNmi, input) == kAstBootNeedsGraphicsMain);
            assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsNmi, input) == kAstBootInvalidPhase);
            sn->portAutoRead[0] = reversed;
            c->nmiWanted = true;
          } else {
            assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsMain, 0) == (step == 5 ? kAstBootNeedsSaveNmi : kAstBootNeedsGraphicsNmi));
            assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsMain, 0) == kAstBootInvalidPhase);
          }
          n = 0; minsp = c->sp;
          do {
            assert(++n < 2000000);
            RunColdOpcode(c);
            while (sn->dma->dmaBusy) dma_doDma(sn->dma);
            if (c->sp < minsp) minsp = c->sp;
          } while (c->k != 0x80 || c->pc != 0x8088 || c->sp != 0x1ff);
          raw = outside_stack = 0;
          // Exact residue masks, not blanket exclusions: assembly uses the
          // direct page and $C8..CD for decompression pointers/counters.
          unsigned dp = 0, decomp = 0;
          for (unsigned j = 0; j < 0x20000; j++) if (ref_ram[j] != g_ram[j]) {
            raw++;
            if (j < 16) dp |= 1u << j;
            else if (j >= 0xc8 && j <= 0xcd) decomp |= 1u << (j - 0xc8);
            else if (j <= 0x1ee || j > 0x1ff) outside_stack++;
          }
          unsigned extra = !modem_available ? 7 : 0;
          unsigned counts[] = {185, (week == 1 ? 169469 : 180347) + extra, 185, 40038 + extra, 185, 931 + extra};
          unsigned sp[] = {0x1ee,0x1f3,0x1ee,0x1f5,0x1ee,0x1f5};
          unsigned raw_counts[] = {16,week == 1 ? 32 : 33,week == 1 ? 24 : 25,28,23,input ? 23 : 22};
          unsigned dp_masks[] = {0x412c,0x14ff,0x14fc,0x14f7,0x14f4,input ? 0x14f7 : 0x14f5};
          unsigned item_mask = week == 1 ? 0x37 : 0x3f;
          unsigned decomp_masks[] = {0,item_mask,item_mask,0x2f,0x2f,0x20};
          unsigned written_masks[] = {input ? 3 : 0,0x412c,3,(item_mask << 16) | 0x3c,3,0xf0034};
          assert(n == counts[stage] - (audio && irq ? 4 : 0) && minsp == sp[stage]);
          assert(raw == raw_counts[stage] && dp == dp_masks[stage] && decomp == decomp_masks[stage] && !outside_stack);
          assert(!(scratch_read_early & previous_scratch));
          assert((scratch_written & previous_scratch) == written_masks[stage]);
          assert(ref_ram[0x10] == 0 && ref_ram[0x11] == (stage == 5 ? 2 : 1));
          assert(ref_ram[0xb0] == step + !irq && ref_ram[0x12] == irq && nmi_boolean == irq);
          assert(!g_zenv.ast_reference_seeded && !g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
          if (stage < 5) {
            assert(!memcmp(native_stack_dma, g_zenv.vram + 0xf8, sizeof(native_stack_dma)));
            assert(!memcmp(reference_stack_dma, sn->ppu->vram + 0xf8, sizeof(reference_stack_dma)));
            assert(!memcmp(sn->ppu->vram, g_zenv.vram, 0xf8 * 2));
            assert(!memcmp(sn->ppu->vram + 0x100, g_zenv.vram + 0x100, (0x8000 - 0x100) * 2));
          } else {
            // Tilemap initialization naturally overwrites the old stack DMA.
            assert(!memcmp(sn->ppu->vram, g_zenv.vram, sizeof(sn->ppu->vram)));
            for (unsigned j = 0; j < 0x2000; j++) assert(g_zenv.vram[j] == 0x1ec);
            for (unsigned j = 0x6000; j < 0x6800; j++) assert(g_zenv.vram[j] == 0x7f);
            assert(g_zenv.ppu->objTileAdr1 == sn->ppu->objTileAdr1 && g_zenv.ppu->objTileAdr2 == sn->ppu->objTileAdr2 && g_zenv.ppu->objSize == sn->ppu->objSize);
            assert(ZeldaAstBootAdvance(kAstBootNeedsGraphicsNmi, input) == kAstBootInvalidPhase);
          }
          assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
          assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
          assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
          assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank);
          assert(sn->ppu->brightness == g_zenv.ppu->brightness);
          if (stage == 1) {
            assert(!memcmp(g_ram + 0x9480, ref_ram + 0x9480, 0x2960));
            assert(!memcmp(g_ram + 0x14000, ref_ram + 0x14000, 0x600));
          }
          if (stage == 3) {
            assert(!memcmp(g_ram + 0xb940, ref_ram + 0xb940, 0x400));
            assert(!memcmp(g_ram + 0x14000, ref_ram + 0x14000, 0xc00));
          }
          printf("%u,%s,%04x,%u,%u,%02x%04x,%04x,%u,%04x,%02x,0,%u,0,0,0,0,%06x,000000\n",
                 week,argv[5],input,stage,n,c->k,c->pc,minsp,raw,dp,decomp,stage == 5 ? 0 : initial_vraw,
                 scratch_written & previous_scratch);
          previous_scratch = dp | (decomp << 16);
        }
        if (save) {
          for (unsigned phase = 0; phase < 2; phase++) {
            scratch_written = scratch_read_early = 0;
            if (!phase) {
              assert(ZeldaAstBootAdvance(kAstBootNeedsSaveMain, 0) == kAstBootInvalidPhase);
              assert(ZeldaAstBootAdvance(kAstBootNeedsSaveNmi, input) == kAstBootNeedsSaveMain);
              assert(ZeldaAstBootAdvance(kAstBootNeedsSaveNmi, input) == kAstBootInvalidPhase);
              sn->portAutoRead[0] = reversed;
              c->nmiWanted = true;
            } else {
              assert(ZeldaAstBootAdvance(kAstBootNeedsSaveMain, 0) == kAstBootNeedsWorldNmi);
              assert(ZeldaAstBootAdvance(kAstBootNeedsSaveMain, 0) == kAstBootInvalidPhase);
            }
            n = 0; minsp = c->sp;
            do {
              assert(++n < 2000000);
              RunColdOpcode(c);
              while (sn->dma->dmaBusy) dma_doDma(sn->dma);
              if (c->sp < minsp) minsp = c->sp;
            } while (c->k != 0x80 || c->pc != 0x8088 || c->sp != 0x1ff);
            unsigned dp = 0, decomp = 0, outside = 0;
            raw = 0;
            for (unsigned j = 0; j < 0x20000; j++) if (ref_ram[j] != g_ram[j]) {
              raw++;
              if (j < 16) dp |= 1u << j;
              else if (j >= 0xc8 && j <= 0xcd) decomp |= 1u << (j - 0xc8);
              else if (j <= 0x1ee || j > 0x1ff) { outside++; fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]); }
            }
            unsigned sr = 0;
            for(unsigned j=0;j<0x4000;j++) if(g_zenv.sram[j]!=sn->cart->ram[j]) { if(sr<40)fprintf(stderr,"SRAM %04x %02x %02x\n",j,g_zenv.sram[j],sn->cart->ram[j]); sr++; }
            assert(minsp == (phase ? 0x1f0 : 0x1ee));
            assert(dp == (phase ? 0xf5fc : 0x14f4));
            assert(decomp == (phase ? (week == 1 ? 0x2c : 0x2d) : 0x20));
            assert(!outside && !sr && !(scratch_read_early & previous_scratch));
            assert((scratch_written & previous_scratch) == (phase ? 0x2010f4 : input ? 3 : 1));
            assert(ref_ram[0x10] == phase && ref_ram[0x11] == (phase ? 0 : 2) && ref_ram[0xb0] == 6);
            assert(nmi_boolean == !phase && ref_ram[0x12] == !phase);
            assert(!g_zenv.ast_reference_seeded && !g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
            if (phase) {
              uint8 *s = g_zenv.sram;
              unsigned checksum = 0;
              for (unsigned j = 0; j < 0x3000; j++) checksum += s[j];
              assert((uint16)checksum == (s[4] | s[5] << 8));
              assert((uint16)(checksum ^ 0xffff) == (s[2] | s[3] << 8));
              assert(s[0x240e] == (week - 1) * 2 && !s[0x240f]);
              assert(s[0x2416] == identity && !s[0x2417] && s[0x1c] == avatar);
              assert(s[0x23e3] == 0xaa && s[0x23e4] == 0x55);
              assert(!memcmp(g_ram + 0xf000, s + 0x2000, 0x500));
            }
            printf("%u,%s,%04x,%u,%u,%u,%u,%02x%04x,%04x,%u,%04x,%02x,0,0,0,0,0,%06x,000000\n",
                   week,argv[5],input,identity,avatar,phase,n,c->k,c->pc,minsp,raw,dp,decomp,scratch_written & previous_scratch);
            assert(!memcmp(sn->ppu->vram, g_zenv.vram, sizeof(sn->ppu->vram)));
            assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
            assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
            previous_scratch = dp | (decomp << 16);
          }
          assert(AstSaveWrite(argv[11], g_zenv.sram, g_zenv.sram_size) == kAstSaveOk);
          uint8 disk_sram[kAstSaveSize];
          assert(AstSaveRead(argv[11], disk_sram) == kAstSaveOk);
          assert(!memcmp(disk_sram, g_zenv.sram, sizeof(disk_sram)));
          if (world) {
            // Finalization re-enables core graphics DMA before the animated
            // and two item source addresses are initialized. Observe the
            // actual three low-WRAM transfers, not merely an address mask.
            assert(!animated_tile_data_src && !animated_tile_vram_addr &&
                   !dma_source_addr_9 && !dma_source_addr_14);
            uint8 native_dma[0x400], reference_dma[3][0x400];
            memcpy(native_dma, g_ram, sizeof(native_dma));
            unsigned captured = 0;
            assert(ZeldaAstBootAdvance(kAstBootNeedsWorldMain, 0) == kAstBootInvalidPhase);
            assert(ZeldaAstBootAdvance(kAstBootNeedsWorldNmi, input) == kAstBootNeedsWorldMain);
            assert(ZeldaAstBootAdvance(kAstBootNeedsWorldNmi, input) == kAstBootInvalidPhase);
            sn->portAutoRead[0] = reversed;
            c->nmiWanted = true;
            for (unsigned phase = 0; phase < 2; phase++) {
              scratch_written = scratch_read_early = 0;
              if (phase) {
                // Existing bounded PSRAM supplement mapping, not executable
                // substitution. This is the same floor-data source as AST83.
                world_supplement = supplement;
                assert(ZeldaAstBootAdvance(kAstBootNeedsWorldMain, 0) == kAstBootNeedsWorldAudio);
                assert(ZeldaAstBootAdvance(kAstBootNeedsWorldMain, 0) == kAstBootInvalidPhase);
                assert(ZeldaAstBootGetPhase() == kAstBootNeedsWorldAudio);
                if (!audio) assert(ZeldaAstBootAdvance(kAstBootNeedsWorldAudio, input) == kAstBootInvalidPhase);
                assert(ZeldaAstBootGetPhase() == kAstBootNeedsWorldAudio);
              }
              n = 0; minsp = c->sp;
              do {
                assert(++n < 3000000);
                RunColdOpcode(c);
                while (sn->dma->dmaBusy) {
                  if (!phase) for (unsigned ch = 0; ch < 8; ch++) {
                    DmaChannel *d = &sn->dma->channel[ch];
                    if (!d->dmaActive) continue;
                    if (d->aBank == 0x7e && !d->aAdr && d->bAdr == 0x18 && d->mode == 1 && !d->fromB) {
                      unsigned dst = sn->ppu->vramPointer;
                      int slot = dst == 0 ? 0 : dst == 0x40b0 ? 1 : dst == 0x41b0 ? 2 : -1;
                      if (slot >= 0) {
                        assert(d->size == (slot ? 0x20 : 0x400) && !(captured & (1u << slot)));
                        memcpy(reference_dma[slot], ref_ram, d->size);
                        captured |= 1u << slot;
                      }
                    }
                    break; // only the first active channel transfers a byte
                  }
                  dma_doDma(sn->dma);
                }
                if (c->sp < minsp) minsp = c->sp;
              } while (phase ? !(c->k == 0x82 && c->pc == 0x8392) : !(c->k == 0x80 && c->pc == 0x8088 && c->sp == 0x1ff));
              static const unsigned main_steps[] = {891431,890958,896428,899685};
              static const unsigned rooms[] = {0x61,0x4e,0x60,0x0e};
              assert(n == (phase ? main_steps[week - 1] + (modem_available ? 0 : 320) : audio ? 303 : 307));
              assert(c->sp == (phase ? 0x1f8 : 0x1ff));
              assert(minsp == (phase ? (week == 1 ? 0x1e6 : 0x1e8) : 0x1ee));
              assert(main_module_index == (phase ? 3 : 1) && submodule_index == (phase ? 15 : 0));
              assert(subsubmodule_index == (phase ? 0 : 6) && nmi_boolean && ref_ram[0x12]);
              assert(!g_zenv.ast_reference_seeded && !g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending);
              // This boundary is BEFORE JSR $82:9BFC. Do not mark the
              // dungeon bank loaded or complete the main-loop epilogue.
              assert(!queued_music_control && !flag_which_music_type);
              if (phase) assert(dungeon_room_index == rooms[week - 1] && player_is_indoors && link_player_handler_state == 0x16);
              unsigned dp = 0, decomp = 0, raw = 0, stack = 0, room_scratch = 0, outside = 0;
              for (unsigned j = 0; j < 0x20000; j++) if (ref_ram[j] != g_ram[j]) {
                raw++;
                if (j < 16) dp |= 1u << j;
                else if (j >= 0xc8 && j <= 0xcd) decomp |= 1u << (j - 0xc8);
                // $7D/7E are room object data pointer bytes, $BD is the
                // sprite/graphics conversion temporary. Exact offsets only.
                else if (j == 0x7d) room_scratch |= 1;
                else if (j == 0x7e) room_scratch |= 2;
                else if (j == 0xbd) room_scratch |= 4;
                else if (j > minsp && j <= 0x1ff) stack++;
                else { outside++; fprintf(stderr,"WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]); }
              }
              assert(!outside && dp == (phase ? 0x5f7f : 0xf5fc));
              assert(decomp == (phase ? 0x2f : week == 1 ? 0x2c : 0x2d));
              assert(room_scratch == (phase ? 7 : 0));
              assert(raw == (phase ? (week == 1 ? 42 : 40) : (week == 1 ? 26 : 27)));
              assert(stack == (phase ? (week == 1 ? 21 : 19) : 11));
              assert(!(scratch_read_early & previous_scratch));
              assert((scratch_written & previous_scratch) == (phase ? previous_scratch : 0));
              unsigned vr = 0;
              for (unsigned j = 0; j < 0x8000; j++) if (g_zenv.vram[j] != sn->ppu->vram[j]) {
                vr++;
                assert(!phase && captured == 7);
                int slot = j < 0x200 ? 0 : j >= 0x40b0 && j < 0x40c0 ? 1 : j >= 0x41b0 && j < 0x41c0 ? 2 : -1;
                assert(slot >= 0);
                unsigned off = (j - (slot == 1 ? 0x40b0 : slot == 2 ? 0x41b0 : 0)) * 2;
                // Only DP/decompressor bytes and the observed live stack
                // may differ. Verify the actual data on EACH side.
                assert((off >= 2 && off <= 14) || (!slot && ((off >= 0xc8 && off <= 0xcc) || (off >= 0x1ee && off <= 0x1fe))));
                assert(g_zenv.vram[j] == WORD(native_dma[off]));
                assert(sn->ppu->vram[j] == WORD(reference_dma[slot][off]));
              }
              assert(captured == 7 && vr == (phase ? 0 : week == 1 ? 29 : 30));
              assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
              assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
              assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
              assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank && sn->ppu->brightness == g_zenv.ppu->brightness);
              printf("%u,%s,%04x,%u,%u,%u,%u,%02x%04x,%04x,%u,%04x,%02x,%02x,%u,0,%u,0,0,0,%04x,%06x,000000\n",
                     week,argv[5],input,identity,avatar,phase,n,c->k,c->pc,minsp,raw,dp,decomp,room_scratch,stack,vr,dungeon_room_index,scratch_written & previous_scratch);
              previous_scratch = dp | (decomp << 16);
            }
            if (audio) {
              unsigned world_minsp = minsp;
              DspRegWriteHistory native_history = {0};
              g_zenv.player->reg_write_history = &native_history;
              sn->apu->hist.count = 0;
              audio_writes = 0;
              assert(ZeldaAstBootAdvance(kAstBootNeedsWorldAudio, input) == kAstBootNeedsLandingNmi);
              assert(ZeldaAstBootAdvance(kAstBootNeedsWorldAudio, input) == kAstBootInvalidPhase);
              audio_bus = audio_transfer = true;
              n = 0; minsp = c->sp;
              do {
                assert(++n < 5000000); cpu_runOpcode(c);
                while (sn->dma->dmaBusy) dma_doDma(sn->dma);
                if (c->sp < minsp) minsp = c->sp;
              } while (c->k != 0x80 || c->pc != 0x8088 || c->sp != 0x1ff);
              for (unsigned wait = 0; !audio_finished; wait++) {
                assert(wait < 100000); AudioTick(sn);
              }
              audio_bus = audio_transfer = false;
              assert(audio_entered && audio_finished);
              assert(native_history.count == 3 && reference_history.count == 3);
              assert(!memcmp(native_history.addr, reference_history.addr, 3));
              assert(!memcmp(native_history.val, reference_history.val, 3));
              assert(g_zenv.player->original_ast);
              assert(!memcmp(sn->apu->ram + 0x800, g_zenv.player->ram + 0x800, 4005));
              for (unsigned j = 0; j < 4; j++) assert(!g_zenv.player->input_ports[j]);
              assert(flag_which_music_type == 1 && ref_ram[0x136] == 1 && !nmi_boolean && !ref_ram[0x12]);
              assert(!g_zenv.ast_reference_seeded);
              AstDungeonSpcBank bank;
              assert(SpcPlayer_ExtractAstDungeonBank(original, os, &bank));
              for (const uint8 *p = bank.stream; p[0] || p[1];) {
                unsigned len = p[0] | p[1] << 8, dest = p[2] | p[3] << 8;
                assert(!memcmp(sn->apu->ram + dest, p + 4, len));
                assert(!memcmp(g_zenv.player->ram + dest, p + 4, len));
                p += 4 + len;
              }
              unsigned raw = 0, dp = 0, decomp = 0, stack = 0, room = 0;
              for (unsigned j = 0; j < 0x20000; j++) if (ref_ram[j] != g_ram[j]) {
                raw++;
                if (j < 16) dp |= 1u << j;
                else if (j >= 0xc8 && j <= 0xcd) decomp |= 1u << (j - 0xc8);
                else if (j == 0x7d) room |= 1;
                else if (j == 0x7e) room |= 2;
                else if (j == 0xbd) room |= 4;
                else if (j > world_minsp && j <= 0x1ff) stack++;
                else { fprintf(stderr,"RETURN unexpected WRAM %05x %02x %02x\n",j,g_ram[j],ref_ram[j]); abort(); }
              }
              assert(n == 197875 && minsp == 0x1ef && audio_writes == 25511);
              assert(raw == (week == 1 ? 39 : 37) && dp == 0x5f78 && decomp == 0x2f && room == 7);
              assert(stack == (week == 1 ? 21 : 19));
              assert(!memcmp(sn->cart->ram, g_zenv.sram, 0x4000));
              assert(!memcmp(sn->ppu->vram, g_zenv.vram, sizeof(sn->ppu->vram)));
              assert(!memcmp(sn->ppu->cgram, g_zenv.ppu->cgram, sizeof(sn->ppu->cgram)));
              assert(!memcmp(sn->ppu->oam, g_zenv.ppu->oam, sizeof(sn->ppu->oam)));
              assert(sn->ppu->forcedBlank && g_zenv.ppu->forcedBlank && sn->ppu->brightness == g_zenv.ppu->brightness);
              assert(ZeldaAstBootGetPhase() == kAstBootNeedsLandingNmi);
              assert(ZeldaAstBootAdvance(kAstBootNeedsOpeningMain, 0) == kAstBootInvalidPhase);
              g_zenv.player->reg_write_history = NULL;
              printf("audio,%u,%u,%04x,%u,%04x,%02x,%02x,%u,%u\n",week,n,minsp,raw,dp,decomp,room,stack,audio_writes);
              if (opening) {
                // Continue with neutral controller input. No fixture change to
                // animation timers, clock, player, inventory, actors or CPU PC.
                // These limits select test coverage, not runtime eligibility.
                unsigned frames = week == 4 ? 18 : 500;
                bool bee_boundary = false;
                uint8 native_low[0x400], reference_low[3][0x400];
                uint16 native_dma_words[3][0x200], reference_dma_words[3][0x200];
                unsigned retained = 0, total_steps = 0, total_nmi = 0, total_main = 0;
                unsigned max_vram = 0, last_vram = 0, scratch_seen[0x100] = {0};
                unsigned max_raw = 0;
                static const unsigned lengths[] = {0x400,0x20,0x20};
                for (unsigned f = 0; f < frames; f++) {
                  unsigned targets[] = {animated_tile_vram_addr, 0x40b0, 0x41b0};
                  unsigned sources[] = {animated_tile_data_src,dma_source_addr_9,dma_source_addr_14};
                  memcpy(native_low,g_ram,sizeof(native_low));
                  sn->portAutoRead[0] = 0; c->nmiWanted = true;
                  assert(ZeldaAstBootAdvance(kAstBootNeedsOpeningMain, 0) == kAstBootInvalidPhase);
                  assert(ZeldaAstBootAdvance(kAstBootNeedsLandingNmi,0)==kAstBootNeedsOpeningMain);
                  assert(ZeldaAstBootAdvance(kAstBootNeedsLandingNmi,0)==kAstBootInvalidPhase);
                  for(unsigned phase=0;phase<2;phase++) {
                    if(phase) {
                      if (Sprite_AstNeedsInventoryBee()) {
                        // The original needs an unported inventory bee here.
                        // Observe the actual operation boundary, not a full
                        // native frame comparison or fake actor initialization.
                        n=0;
                        while(c->k!=0x89 || c->pc!=0xa25c) {
                          assert(++n<2000000); cpu_runOpcode(c);
                          while(sn->dma->dmaBusy)dma_doDma(sn->dma);
                        }
                        printf("bee-boundary,%u,%u,%02x%04x\n",week,n,c->k,c->pc);
                        bee_boundary = true;
                        break;
                      }
                      assert(!Sprite_AstNeedsInventoryBee());
                      assert(ZeldaAstBootAdvance(kAstBootNeedsOpeningMain,0)==kAstBootNeedsLandingNmi);
                    }
                    n=0;
                    unsigned captured=0;
                    do {
                      assert(++n<2000000); cpu_runOpcode(c);
                      while(sn->dma->dmaBusy) {
                        if (!phase) for(unsigned ch=0;ch<8;ch++) {
                          DmaChannel *d=&sn->dma->channel[ch];
                          if(!d->dmaActive)continue;
                          if(d->aBank==0x7e && !d->aAdr && d->bAdr==0x18 && d->mode==1 && !d->fromB) {
                            for(unsigned slot=0;slot<3;slot++) if(sn->ppu->vramPointer==targets[slot] && d->size==lengths[slot]) {
                              assert(!sources[slot] && !(captured&(1u<<slot)));
                              memcpy(reference_low[slot],ref_ram,lengths[slot]); captured|=1u<<slot;
                            }
                          }
                          break;
                        }
                        dma_doDma(sn->dma);
                      }
                      if(c->sp<world_minsp)world_minsp=c->sp;
                    } while(c->k!=0x80||c->pc!=0x8088||c->sp!=0x1ff);
                    total_steps+=n;
                    if(phase)total_main++;else total_nmi++;
                    if(!phase) {
                      retained=0;
                      for(unsigned slot=0;slot<3;slot++) if(!sources[slot]) {
                        assert(captured&(1u<<slot));
                        retained|=1u<<slot;
                        memcpy(native_dma_words[slot],native_low,lengths[slot]);
                        memcpy(reference_dma_words[slot],reference_low[slot],lengths[slot]);
                      }
                    }
                    unsigned raw=0,v=0;
                    for(unsigned j=0;j<0x20000;j++) if(g_ram[j]!=ref_ram[j]) {
                      raw++;
                      if(j<16 || j==0x74 || j==0x75 || j==0x7d || j==0x7e || j==0xbd || (j>=0xc8 && j<=0xcd))scratch_seen[j]++;
                      else if(!(j>world_minsp&&j<=0x1ff)) {fprintf(stderr,"OPEN WRAM %u/%u %05x %02x %02x\n",f,phase,j,g_ram[j],ref_ram[j]);abort();}
                    }
                    for(unsigned j=0;j<0x8000;j++) if(g_zenv.vram[j]!=sn->ppu->vram[j]) {
                      v++;
                      int slot=-1;
                      for(unsigned k=0;k<3;k++) if((retained&(1u<<k)) && j>=targets[k] && j<targets[k]+lengths[k]/2)slot=k;
                      assert(slot>=0);
                      unsigned off=j-targets[slot];
                      assert(g_zenv.vram[j]==native_dma_words[slot][off]);
                      assert(sn->ppu->vram[j]==reference_dma_words[slot][off]);
                      unsigned xor_word = native_dma_words[slot][off] ^ reference_dma_words[slot][off];
                      for(unsigned byte=0;byte<2;byte++) if(xor_word & (0xffu<<(8*byte))) {
                        unsigned addr=2*off+byte;
                        assert(addr<16 || addr==0x74 || addr==0x75 || addr==0x7d || addr==0x7e || addr==0xbd ||
                               (addr>=0xc8 && addr<=0xcd) || (addr>world_minsp && addr<=0x1ff));
                      }
                    }
                    assert(!memcmp(sn->cart->ram,g_zenv.sram,0x4000)&&!memcmp(sn->ppu->cgram,g_zenv.ppu->cgram,sizeof(sn->ppu->cgram))&&!memcmp(sn->ppu->oam,g_zenv.ppu->oam,sizeof(sn->ppu->oam)));
                    assert(sn->ppu->forcedBlank==g_zenv.ppu->forcedBlank && sn->ppu->brightness==g_zenv.ppu->brightness);
                    assert(!g_zenv.ast_reference_seeded && nmi_boolean==!phase && ref_ram[0x12]==!phase);
                    if(v>max_vram)max_vram=v;if(raw>max_raw)max_raw=raw;last_vram=v;
                  }
                  if (bee_boundary) break;
                }
                if(!bee_boundary)assert(!submodule_index && !subsubmodule_index && main_module_index==3);
                if(!bee_boundary && week!=4)assert(player_sleep_in_bed_state==4 && link_player_handler_state==0x16);
                if(!bee_boundary && week==4)assert(player_sleep_in_bed_state==0 && link_player_handler_state==0x16);
                printf("opening,%u,%u,%u,%u,%04x,%u,%u,%u,%02x,%02x,%02x,%02x,%u,%04x,%04x,%02x\n",week,total_nmi,total_main,total_steps,world_minsp,max_raw,max_vram,last_vram,main_module_index,submodule_index,subsubmodule_index,link_player_handler_state,player_sleep_in_bed_state,link_x_coord,link_y_coord,g_ram[0x1ffff]);
                fprintf(stderr,"OPEN scratch union:");for(unsigned j=0;j<0x100;j++)if(scratch_seen[j])fprintf(stderr," %02x",j);fputc('\n',stderr);
              }

            }
          }
        }
      }
    }
  }
  snes_free(sn);
  free(original);
  free(supplement);
  return 0;
}
