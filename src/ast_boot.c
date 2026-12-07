#include "ast_boot.h"
#include "ast_rom.h"
#include "assets.h"
#include "dungeon.h"
#include "sprite.h"
#include "zelda_rtl.h"
#include "snes/snes_regs.h"
#include "variables.h"
#include "nmi.h"

static unsigned boot_week;
static unsigned graphics_step;
// The original caller retains this entrance until the SPC call returns.
static uint8 world_previous_entrance;
static bool world_temporary_entrance;
static bool graphics_needs_nmi, save_needs_main, persistent_input_ready, world_needs_nmi, world_needs_main;
static bool needs_detection, needs_first_nmi, needs_first_main, needs_second_nmi, needs_second_main, needs_third_nmi, needs_third_main;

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
  needs_detection = true;
  return kAstBootNeedsBsxDetection;
}

AstBootResult ZeldaAstContinueOriginalBoot(AstBootModem modem) {
  if (!needs_detection || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  if (modem != kAstBootModemIdle && modem != kAstBootModemUnavailable)
    return kAstBootInvalidInput;
  needs_detection = false;

  // $80:8B6F–8BA0 checks modem readback, not the availability of a packet.
  // The host supplies that capability rather than emulating memory-mapped I/O.
  g_ram[0x1ffec] = modem == kAstBootModemUnavailable;
  if (!g_ram[0x1ffec]) {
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
  needs_first_nmi = true;
  return kAstBootNeedsFirstNmi;
}

AstBootResult ZeldaAstBootFirstNmi(uint16 input) {
  if (!needs_first_nmi || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  needs_first_nmi = false;
  // The first interrupt occurs before the first main-loop dispatch. Its
  // register and DMA paths are shared, with only the cold avatar source special.
  Interrupt_NMI_OriginalCold(input);
  needs_first_main = true;
  return kAstBootNeedsFirstMain;
}

AstBootResult ZeldaAstBootFirstMain(void) {
  if (!needs_first_main || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  needs_first_main = false;
  ZeldaAstBootRunFirstMain();
  needs_second_nmi = true;
  return kAstBootNeedsSecondNmi;
}

AstBootResult ZeldaAstBootSecondNmi(uint16 input) {
  if (!needs_second_nmi || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  needs_second_nmi = false;
  // Intro_Init has disabled core uploads; ordinary NMI is now safe.
  if (nmi_boolean || !nmi_disable_core_updates || submodule_index != 1 || subsubmodule_index != 1)
    abort();
  Interrupt_NMI(input);
  // As in the first NMI, preserve the original controller scratch bytes.
  g_ram[0] = joypad1L_last;
  g_ram[1] = joypad1H_last;
  needs_second_main = true;
  return kAstBootNeedsSecondMain;
}

AstBootResult ZeldaAstBootSecondMain(void) {
  if (!needs_second_main || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  needs_second_main = false;
  ZeldaAstBootRunSecondMain();
  needs_third_nmi = true;
  return kAstBootNeedsThirdNmi;
}

AstBootResult ZeldaAstBootThirdNmi(uint16 input) {
  if (!needs_third_nmi || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  needs_third_nmi = false;
  if (nmi_boolean || !nmi_disable_core_updates || submodule_index != 1 || subsubmodule_index != 2)
    abort();
  Interrupt_NMI(input);
  g_ram[0] = joypad1L_last;
  g_ram[1] = joypad1H_last;
  needs_third_main = true;
  return kAstBootNeedsThirdMain;
}

AstBootResult ZeldaAstBootThirdMain(void) {
  if (!needs_third_main || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  needs_third_main = false;
  ZeldaAstBootRunThirdMain();
  graphics_step = 3;
  graphics_needs_nmi = true;
  return kAstBootNeedsFourthNmi;
}

// The item, follower and tilemap stages all share the same main/NMI loop.
AstBootResult ZeldaAstBootGraphicsNmi(uint16 input) {
  if (!ZeldaAstOriginalCampaign() || graphics_step < 3 || graphics_step > 5 || !graphics_needs_nmi)
    return kAstBootInvalidPhase;
  if (nmi_boolean || !nmi_disable_core_updates || main_module_index || submodule_index != 1 || subsubmodule_index != graphics_step)
    abort();
  Interrupt_NMI(input);
  g_ram[0] = joypad1L_last;
  g_ram[1] = joypad1H_last;
  graphics_needs_nmi = false;
  return kAstBootNeedsGraphicsMain;
}

AstBootResult ZeldaAstBootGraphicsMain(void) {
  if (!ZeldaAstOriginalCampaign() || graphics_step < 3 || graphics_step > 5 || graphics_needs_nmi)
    return kAstBootInvalidPhase;
  ZeldaAstBootRunGraphicsMain(graphics_step++);
  graphics_needs_nmi = true;
  return graphics_step == 6 ? kAstBootNeedsSaveNmi : kAstBootNeedsGraphicsNmi;
}

// Persistent cartridge inputs are supplied before any startup frame. Do not
// write the working WRAM save or fabricate broadcast identity/time bytes.
AstBootResult ZeldaAstBootSetPersistentInput(const uint8 *sram, size_t size,
                                             unsigned identity, unsigned avatar) {
  if (!needs_detection || persistent_input_ready || !ZeldaAstOriginalCampaign())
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

AstBootResult ZeldaAstBootSaveNmi(uint16 input) {
  if (!persistent_input_ready || graphics_step != 6 || !graphics_needs_nmi || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  if (nmi_boolean || !nmi_disable_core_updates || main_module_index || submodule_index != 2 || subsubmodule_index != 6)
    abort();
  graphics_needs_nmi = false;
  Interrupt_NMI(input);
  g_ram[0] = joypad1L_last;
  g_ram[1] = joypad1H_last;
  save_needs_main = true;
  return kAstBootNeedsSaveMain;
}

AstBootResult ZeldaAstBootSaveMain(void) {
  if (!save_needs_main || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  save_needs_main = false;
  ZeldaAstBootRunSaveMain();
  world_needs_nmi = true;
  return kAstBootNeedsWorldNmi;
}

AstBootResult ZeldaAstBootWorldNmi(uint16 input) {
  if (!world_needs_nmi || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  if (nmi_boolean || nmi_disable_core_updates || main_module_index != 1 || submodule_index || subsubmodule_index != 6)
    abort();
  world_needs_nmi = false;
  Interrupt_NMI(input);
  g_ram[0] = joypad1L_last;
  g_ram[1] = joypad1H_last;
  world_needs_main = true;
  return kAstBootNeedsWorldMain;
}

AstBootResult ZeldaAstBootWorldMainPrefix(void) {
  if (!world_needs_main || !ZeldaAstOriginalCampaign())
    return kAstBootInvalidPhase;
  world_needs_main = false;
  ZeldaAstBootRunWorldMainPrefix(&world_previous_entrance, &world_temporary_entrance);
  return kAstBootNeedsWorldAudio;
}
