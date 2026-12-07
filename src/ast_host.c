#include "ast_host.h"
#include "ast_boot.h"
#include "ast_rom.h"
#include "ast_save.h"
#include "assets.h"
#include "zelda_rtl.h"
#include "variables.h"
#include <stdio.h>
#include <string.h>

bool AstHostRequested(int argc, char **argv) {
  for (int i = 0; i < argc; i++)
    if (!strcmp(argv[i], "--campaign") || !strcmp(argv[i], "--boot-check")) return true;
  return false;
}

static int Usage(void) {
  fputs("AST startup is diagnostic only; no playable launch is available yet.\n"
        "Usage: zelda3 --campaign ast --boot-check --episode 1..4 --rom ORIGINAL\n"
        "  --supplement DATA --assets zelda3_assets.dat --identity 1..7 --avatar 0..1\n"
        "  --modem idle|unavailable (--fresh | --sram FILE)\n"
        "Paths are relative to the invocation directory. No saves are written.\n", stderr);
  return 2;
}

static bool ParseDigit(const char *s, unsigned low, unsigned high, unsigned *out) {
  if (!s || s[0] < '0' + (int)low || s[0] > '0' + (int)high || s[1]) return false;
  *out = (unsigned)(s[0] - '0');
  return true;
}

// Bound allocations and reject trailing bytes, not just short reads.
static uint8 *ReadExact(const char *path, size_t size) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  uint8 *p = malloc(size);
  bool ok = p && fread(p, 1, size, f) == size && fgetc(f) == EOF && !ferror(f);
  if (fclose(f)) ok = false;
  if (!ok) { free(p); return NULL; }
  return p;
}

static int InputError(const char *message) {
  fprintf(stderr, "AST boot check: %s\n", message);
  return 1;
}

static bool Expect(AstBootResult actual, AstBootResult expected, const char *stage) {
  if (actual == expected) return true;
  fprintf(stderr, "AST boot check: %s failed (result %d, expected %d).\n", stage, actual, expected);
  return false;
}

int AstHostRun(int argc, char **argv) {
  const char *campaign = NULL, *rom = NULL, *supplement = NULL, *assets = NULL;
  const char *sram = NULL, *modem = NULL, *episode = NULL, *identity = NULL, *avatar = NULL;
  bool check = false, fresh = false;
  for (int i = 0; i < argc; i++) {
    const char *key = argv[i];
    if (!strcmp(key, "--boot-check")) { if (check) return Usage(); check = true; continue; }
    if (!strcmp(key, "--fresh")) { if (fresh) return Usage(); fresh = true; continue; }
    const char **slot = NULL;
    if (!strcmp(key, "--campaign")) slot = &campaign;
    else if (!strcmp(key, "--rom")) slot = &rom;
    else if (!strcmp(key, "--supplement")) slot = &supplement;
    else if (!strcmp(key, "--assets")) slot = &assets;
    else if (!strcmp(key, "--sram")) slot = &sram;
    else if (!strcmp(key, "--modem")) slot = &modem;
    else if (!strcmp(key, "--episode")) slot = &episode;
    else if (!strcmp(key, "--identity")) slot = &identity;
    else if (!strcmp(key, "--avatar")) slot = &avatar;
    if (!slot || *slot || ++i == argc || !*argv[i] || !strncmp(argv[i], "--", 2)) return Usage();
    *slot = argv[i];
  }
  unsigned w, id, av;
  if (!campaign || strcmp(campaign, "ast") || !check || !rom || !supplement || !assets ||
      fresh == (sram != NULL) || !modem || (strcmp(modem, "idle") && strcmp(modem, "unavailable")) ||
      !ParseDigit(episode, 1, 4, &w) || !ParseDigit(identity, 1, 7, &id) || !ParseDigit(avatar, 0, 1, &av))
    return Usage();
  if (g_zenv.ram) return InputError("runtime already initialized");
  uint8 save[kAstSaveSize];
  if (sram) {
    AstSaveResult result = AstSaveRead(sram, save);
    if (result != kAstSaveOk) return InputError(result == kAstSaveMissing ? "SRAM file missing; use --fresh explicitly" :
                                               result == kAstSaveInvalid ? "invalid AST SRAM" : "cannot read SRAM");
    // Don't silently change the identity/avatar of a supplied save. Actual
    // slot management and cross-identity policy are not implemented yet.
    if (save[0x2416] != id || save[0x1c] != av) return InputError("SRAM identity/avatar mismatch");
  }
  uint8 *o = ReadExact(rom, 0x100000), *s = ReadExact(supplement, 0x200000);
  uint8 *a = ReadExact(assets, kAstBaseAssetSize);
  const char *error = NULL;
  if (!o) error = "original ROM unreadable or wrong size";
  else if (!s) error = "supplemental ROM unreadable or wrong size";
  else if (!a) error = "base asset pack unreadable or wrong size";
  else if (!AstAuthenticateBaseAssets(a, kAstBaseAssetSize)) error = "base asset pack revision mismatch";
  else {
    AstRomResult auth = AstAuthenticateRoms(o, 0x100000, s, 0x200000, w);
    if (auth == kAstRomOriginalMismatch) error = "original ROM revision/episode mismatch";
    else if (auth == kAstRomSupplementMismatch) error = "supplemental ROM revision/episode mismatch";
    else if (auth != kAstRomOk) error = "invalid ROM input";
    else if (!ZeldaInstallAssetPack(a, kAstBaseAssetSize)) error = "invalid base asset pack structure";
  }
  if (error) { free(o); free(s); free(a); return InputError(error); }
  // Asset and ROM buffers remain alive for this terminal diagnostic process.
  // No normal config features, translation overrides, MSU or save/autosave.
#define STEP(expr, expected) if (!Expect((expr), (expected), #expr)) return 1
  STEP(ZeldaAstBeginOriginalBoot(o, 0x100000, s, 0x200000, w), kAstBootNeedsBsxDetection);
  STEP(ZeldaAstBootSetPersistentInput(sram ? save : NULL, sram ? sizeof(save) : 0, id, av), kAstBootNeedsBsxDetection);
  STEP(ZeldaAstContinueOriginalBoot(!strcmp(modem, "idle") ? kAstBootModemIdle : kAstBootModemUnavailable), kAstBootNeedsFirstNmi);
  STEP(ZeldaAstBootFirstNmi(0), kAstBootNeedsFirstMain);
  STEP(ZeldaAstBootFirstMain(), kAstBootNeedsSecondNmi);
  STEP(ZeldaAstBootSecondNmi(0), kAstBootNeedsSecondMain);
  STEP(ZeldaAstBootSecondMain(), kAstBootNeedsThirdNmi);
  STEP(ZeldaAstBootThirdNmi(0), kAstBootNeedsThirdMain);
  STEP(ZeldaAstBootThirdMain(), kAstBootNeedsFourthNmi);
  for (unsigned i = 0; i < 3; i++) {
    STEP(ZeldaAstBootGraphicsNmi(0), kAstBootNeedsGraphicsMain);
    STEP(ZeldaAstBootGraphicsMain(), i == 2 ? kAstBootNeedsSaveNmi : kAstBootNeedsGraphicsNmi);
  }
  STEP(ZeldaAstBootSaveNmi(0), kAstBootNeedsSaveMain);
  STEP(ZeldaAstBootSaveMain(), kAstBootNeedsWorldNmi);
  STEP(ZeldaAstBootWorldNmi(0), kAstBootNeedsWorldMain);
  STEP(ZeldaAstBootWorldMainPrefix(), kAstBootNeedsWorldAudio);
#undef STEP
  static const unsigned rooms[] = {0x61, 0x4e, 0x60, 0x0e};
  if (g_zenv.ast_reference_seeded || g_zenv.ast_intro_save_pending || g_zenv.ast_intro_presentation_pending ||
      main_module_index != 3 || submodule_index != 15 || subsubmodule_index || dungeon_room_index != rooms[w-1] ||
      AstSaveValidate(g_zenv.sram, g_zenv.sram_size) != kAstSaveOk)
    return InputError("unexpected world boundary");
  printf("AST boot check: episode %u, room $%04X, module 03/0F/00.\n"
         "Stopped before required indoor SPC upload; not playable. No save written.\n", w, (unsigned)dungeon_room_index);
  return 0;
}
