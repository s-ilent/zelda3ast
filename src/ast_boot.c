#include "ast_boot.h"
#include "ast_broadcast.h"
#include "ast_rom.h"
#include "audio.h"
#include "assets.h"
#include "dungeon.h"
#include "sprite.h"
#include "zelda_rtl.h"
#include "snes/snes_regs.h"
#include "variables.h"
#include "nmi.h"

static unsigned boot_week;
static unsigned graphics_step;
static AstBootResult boot_phase = kAstBootInvalidPhase;
// The original caller retains this entrance until the SPC call returns.
static uint8 world_previous_entrance;
static bool world_temporary_entrance;
static bool persistent_input_ready, platform_spc_ready;

AstBootResult ZeldaAstBeginOriginalBoot(const uint8 *original, size_t original_size,
                                       const uint8 *supplement, size_t supplement_size,
                                       unsigned week) {
  if (g_zenv.ram)
    return kAstBootAlreadyInitialized;
  if (!original || original_size != 0x100000 || !supplement ||
      supplement_size != 0x200000 || week < 1 || week > 4 || !g_asset_ptrs[0])
    return kAstBootInvalidInput;
  AstRomResult auth = AstAuthenticateRoms(original, original_size, supplement, supplement_size, week);
  if (auth == kAstRomOriginalMismatch) return kAstBootOriginalMismatch;
  if (auth == kAstRomSupplementMismatch) return kAstBootSupplementMismatch;
  if (auth != kAstRomOk) return kAstBootInvalidInput;
  // Original reset vector and handoff, plus explicit episode identity. The
  // supplemental image is used only for the previously audited floor data.
  if (memcmp(original + 0x7ffc, "\xa5\xff", 2) ||
      memcmp(original + 0x7fa5, "\x5c\x00\x80\x80", 4) ||
      original[0xf800c] != (week - 1) * 2 || original[0xf800d] ||
      supplement[0xf800c] != (week - 1) * 2 || supplement[0xf800d])
    return kAstBootInvalidInput;
  ZeldaInitializeAst();
  ZeldaSetLanguage(NULL);
  if (!Sprite_ConfigureAst(original, original_size, week, false) ||
      !ZeldaConfigureAstCampaign(original, original_size, week) ||
      !ZeldaConfigureAstDungeonFloors(supplement, supplement_size))
    return kAstBootConfigurationFailed;

  // $00:FFA5 -> $80:8000 -> $80:8B56 -> $80:8B6F. The native host has
  // no CPU register file or console interrupt controller. Implement only
  // the observable native reset effects before the BS-X detection routine.
  for (unsigned port = 0; port < 4; ++port)
    zelda_apu_write(0x2140 + port, 0);
  zelda_ppu_write(INIDISP, 0x80);
  g_zenv.ram[0x1ffec] = 0;
  // Do not set ast_reference_seeded, initialize later state or enter a frame.
  boot_week = week;
  return boot_phase = kAstBootNeedsBsxDetection;
}

static bool replay_attached;
AstBootResult ZeldaAstBootAttachBroadcastReplay(AstBroadcastReplay *replay) {
  if (boot_phase != kAstBootNeedsBsxDetection || replay_attached ||
      !ZeldaAstOriginalCampaign()) return kAstBootInvalidPhase;
  if (!replay || !ZeldaAstAttachBroadcastReplay(replay)) return kAstBootInvalidInput;
  // The original $80:F80C requests the transmission stored in this platform
  // word. The replay header supplies it explicitly; no inferred channel ID.
  WORD(g_ram[0x1fff7]) = replay->channel;
  replay_attached = true;
  return boot_phase;
}

AstBootResult ZeldaAstContinueOriginalBoot(AstBootModem modem) {
  if (boot_phase != kAstBootNeedsBsxDetection || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  if ((replay_attached && modem != kAstBootModemOffline) ||
      (modem != kAstBootModemIdle && modem != kAstBootModemUnavailable &&
       modem != kAstBootModemOffline))
    return kAstBootInvalidInput;

  // $80:8B6F–8BA0 checks modem readback, not the availability of a packet.
  // The host supplies that capability rather than emulating memory-mapped I/O.
  // The restoration supplies these missing external service inputs at
  // reset (A0:8000 and 80:8041/F9C0). The original gameplay/save code
  // remains authoritative; this does not execute a restored ROM.
  g_ram[0x1ffec] = modem != kAstBootModemIdle;
  if (modem == kAstBootModemOffline) {
    if (!platform_spc_ready) ZeldaAstBootInitializePlatformSpc();
    WORD(g_ram[0x1fffa]) = 0x0e1a;
    g_ram[0x1fff9] = boot_week;
    g_ram[0x1ffff] = 6;
    WORD(g_ram[0x1fff2]) = 0x5555;
  } else if (!g_ram[0x1ffec]) {
    // $80:F80C clock request initializes the timeout before the first poll.
    WORD(g_ram[0x1fffa]) = 0x0e1a;
  } else {
    // $80:8041–804C original fallback time, not a reconstructed clock packet.
    g_ram[0x1fff9] = 0x12;
    g_ram[0x1ffff] = 0x05;
  }
  // $80:F836 ordinary no-packet path is shared with the existing clock code.
  ZeldaAstClockTick();

  // $80:8051–806F selects the BS-X memory map. Native code already uses
  // explicitly configured campaign tables, so no mapper registers are needed.
  // $80:8840 clears low WRAM but unlike ALTTP does not validate its save slots.
  memset(g_ram, 0, 0x2000);
  WORD(g_ram[0xc500]) = 0;
  zelda_ppu_write(TMW, 0);
  INIDISP_copy = 0x80;
  flag_update_cgram_in_nmi++;
  // $80:8073–8088 enables FastROM, NMI and auto-joypad on the console. Native
  // scheduling still needs the first NMI port; do not enable frame dispatch.
  WORD(g_ram[0x2b2]) = (boot_week - 1) * 2;
  return boot_phase = kAstBootNeedsFirstNmi;
}

// Persistent cartridge inputs are supplied before any startup frame. Do not
// write the working WRAM save or fabricate broadcast identity/time bytes.
AstBootResult ZeldaAstBootSetPersistentInput(const uint8 *sram, size_t size,
                                             unsigned identity, unsigned avatar) {
  if (boot_phase != kAstBootNeedsBsxDetection || persistent_input_ready || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  if (identity < 1 || identity > 7 || avatar > 1 ||
      (sram ? size != 0x4000 : size != 0))
    return kAstBootInvalidInput;
  if (sram) memcpy(g_zenv.sram, sram, size);
  g_zenv.sram[0x2416] = identity;
  g_zenv.sram[0x2417] = 0;
  g_zenv.sram[0x1c] = avatar;
  persistent_input_ready = true;
  return kAstBootNeedsBsxDetection;
}

AstBootResult ZeldaAstBootInitializePlatformSpc(void) {
  if (boot_phase != kAstBootNeedsBsxDetection || !ZeldaAstOriginalCampaign() || platform_spc_ready)
    return kAstBootInvalidPhase;
  ZeldaAstInitializeSpc();
  platform_spc_ready = true;
  return boot_phase;
}

// The original dispatcher and NMI remain shared with normal gameplay. The
// startup phase records which operation may run next, not a second engine.
AstBootResult ZeldaAstBootGetPhase(void) { return boot_phase; }

static void BootOrdinaryNmi(uint16 input, unsigned module, unsigned submodule,
                            unsigned subsubmodule, bool uploads_disabled) {
  if (nmi_boolean || !!nmi_disable_core_updates != uploads_disabled ||
      main_module_index != module || submodule_index != submodule ||
      subsubmodule_index != subsubmodule)
    abort();
  Interrupt_NMI(input);
  // The original controller scratch bytes survive until the next main step.
  g_ram[0] = joypad1L_last;
  g_ram[1] = joypad1H_last;
}

AstBootResult ZeldaAstBootAdvance(AstBootResult expected, uint16 input) {
  if (expected != boot_phase || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  switch (boot_phase) {
  case kAstBootNeedsFirstNmi:
    Interrupt_NMI_OriginalCold(input);
    return boot_phase = kAstBootNeedsFirstMain;
  case kAstBootNeedsFirstMain:
    ZeldaAstBootRunFirstMain();
    return boot_phase = kAstBootNeedsSecondNmi;
  case kAstBootNeedsSecondNmi:
    BootOrdinaryNmi(input, 0, 1, 1, true);
    return boot_phase = kAstBootNeedsSecondMain;
  case kAstBootNeedsSecondMain:
    ZeldaAstBootRunSecondMain();
    return boot_phase = kAstBootNeedsThirdNmi;
  case kAstBootNeedsThirdNmi:
    BootOrdinaryNmi(input, 0, 1, 2, true);
    return boot_phase = kAstBootNeedsThirdMain;
  case kAstBootNeedsThirdMain:
    ZeldaAstBootRunThirdMain();
    graphics_step = 3;
    return boot_phase = kAstBootNeedsFourthNmi;
  case kAstBootNeedsFourthNmi:
  case kAstBootNeedsGraphicsNmi:
    BootOrdinaryNmi(input, 0, 1, graphics_step, true);
    return boot_phase = kAstBootNeedsGraphicsMain;
  case kAstBootNeedsGraphicsMain:
    ZeldaAstBootRunGraphicsMain(graphics_step++);
    return boot_phase = graphics_step == 6 ? kAstBootNeedsSaveNmi : kAstBootNeedsGraphicsNmi;
  case kAstBootNeedsSaveNmi:
    if (!persistent_input_ready) return kAstBootInvalidPhase;
    BootOrdinaryNmi(input, 0, 2, 6, true);
    return boot_phase = kAstBootNeedsSaveMain;
  case kAstBootNeedsSaveMain:
    ZeldaAstBootRunSaveMain();
    return boot_phase = kAstBootNeedsWorldNmi;
  case kAstBootNeedsWorldNmi:
    BootOrdinaryNmi(input, 1, 0, 6, false);
    return boot_phase = kAstBootNeedsWorldMain;
  case kAstBootNeedsWorldMain:
    ZeldaAstBootRunWorldMainPrefix(&world_previous_entrance, &world_temporary_entrance);
    return boot_phase = kAstBootNeedsWorldAudio;
  case kAstBootNeedsWorldAudio:
    if (!platform_spc_ready) return kAstBootInvalidPhase;
    ZeldaAstBootFinishWorldMain(world_previous_entrance, world_temporary_entrance);
    return boot_phase = kAstBootNeedsLandingNmi;
  case kAstBootNeedsLandingNmi:
    if (nmi_boolean) abort();
    Interrupt_NMI(input);
    g_ram[0] = joypad1L_last;
    g_ram[1] = joypad1H_last;
    return boot_phase = kAstBootNeedsOpeningMain;
  case kAstBootNeedsOpeningMain:
    ZeldaAstBootRunOpeningMain();
    return boot_phase = kAstBootNeedsLandingNmi;
  default:
    // Detection and errors are not frames.
    return kAstBootInvalidPhase;
  }
}
