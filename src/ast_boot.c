#include "ast_boot.h"
#include "assets.h"
#include "dungeon.h"
#include "sprite.h"
#include "zelda_rtl.h"
#include "snes/snes_regs.h"

AstBootResult ZeldaAstBeginOriginalBoot(const uint8 *original, size_t original_size,
                                       const uint8 *supplement, size_t supplement_size,
                                       unsigned week) {
  if (g_zenv.ram)
    return kAstBootAlreadyInitialized;
  if (!original || original_size != 0x100000 || !supplement ||
      supplement_size != 0x200000 || week < 1 || week > 4 || !g_asset_ptrs[0])
    return kAstBootInvalidInput;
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
  return kAstBootNeedsBsxDetection;
}
