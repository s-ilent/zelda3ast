#include "ast_host.h"
#include "ast_boot.h"
#include "ast_broadcast.h"
#include "ast_rom.h"
#include "ast_save.h"
#include "assets.h"
#include "zelda_rtl.h"
#include "variables.h"
#include <stdio.h>
#include <string.h>
#include <errno.h>

static AstSaveSession output_session;
static AstBroadcastReplay broadcast_replay;
static uint8 *broadcast_bytes;

static bool ReadBroadcastReplay(const char *path, unsigned week) {
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  long size = -1;
  if (!fseek(f, 0, SEEK_END)) size = ftell(f);
  const long max_size = kAstBroadcastReplayHeader + kAstBroadcastReplayRecord * kAstBroadcastReplayMaxRecords;
  uint8 *p = NULL;
  if (size >= kAstBroadcastReplayHeader && size <= max_size && !fseek(f, 0, SEEK_SET))
    p = malloc((size_t)size);
  bool ok = p && fread(p, 1, (size_t)size, f) == (size_t)size && fgetc(f) == EOF && !ferror(f);
  if (fclose(f)) ok = false;
  AstBroadcastReplay candidate;
  if (ok) ok = AstBroadcastReplay_Init(&candidate, p, (size_t)size) && candidate.episode == week;
  if (!ok) { free(p); return false; }
  broadcast_replay = candidate;
  // Immutable process-lifetime source, just like the authenticated ROM buffers.
  broadcast_bytes = p;
  return true;
}

static AstHostProgramme programme;

const AstHostProgramme *AstHostGetProgramme(void) { return programme.path ? &programme : NULL; }

bool AstHostRequested(int argc, char **argv) {
  for (int i = 0; i < argc; i++)
    if (!strcmp(argv[i], "--campaign") || !strcmp(argv[i], "--boot-check") ||
        !strcmp(argv[i], "--opening-preview") || !strcmp(argv[i], "--rom-info") ||
        !strcmp(argv[i], "--broadcast-audio") ||
        !strcmp(argv[i], "--broadcast-kind") || !strcmp(argv[i], "--broadcast-offset-ms") ||
        !strcmp(argv[i], "--broadcast-map") || !strcmp(argv[i], "--broadcast-packets")) return true;
  return false;
}

static int Usage(void) {
  fputs("AST desktop development build; incomplete gameplay may stop at unsupported operations.\n"
        "Identify a known ROM revision: zelda3 --rom-info FILE\n"
        "Usage: zelda3 --campaign ast --boot-check --episode 1..4 --rom ORIGINAL\n"
        "  --supplement DATA [--assets zelda3_assets.dat] --identity 1..7 --avatar 0..1\n"
        "  --modem idle|unavailable|offline (--fresh | --sram FILE)\n"
        "The shared desktop --config FILE option may precede --campaign.\n"
        "Experimental desktop opening: replace --boot-check with\n"
        "  --opening-preview and use --modem offline.\n"
        "Optional preview only: --save-out FILE (explicit SRAM output).\n"
        "Optional offline: --broadcast-packets FILE (synthetic/reconstruction replay).\n"
        "Optional desktop programme: --broadcast-audio FILE --broadcast-kind japanese-recording|english-recreation\n"
        "  (--broadcast-offset-ms SIGNED_MS | --broadcast-map FILE).\n"
        "Paths are relative to the invocation directory. Boot checks never write saves.\n", stderr);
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

// Identification is a read-only host operation, before game/SDL startup. Keep
// it distinct from authentication: recognizing a restoration is not permission
// to boot it through the original campaign loader.
static int RomInfo(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return InputError("ROM file unreadable");
  long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
  bool valid_size = size == 0x100000 || size == 0x100200 || size == 0x200000 ||
                    size == 0x200200 || size == 0x400000 || size == 0x400200;
  uint8 *data = valid_size && !fseek(f, 0, SEEK_SET) ? malloc((size_t)size) : NULL;
  bool ok = data && fread(data, 1, (size_t)size, f) == (size_t)size &&
            fgetc(f) == EOF && !ferror(f);
  if (fclose(f)) ok = false;
  unsigned week;
  AstRomKind kind = ok ? AstIdentifyRom(data, (size_t)size, &week) : kAstRomUnknown;
  free(data);
  if (kind == kAstRomUnknown) return InputError("unrecognized AST ROM revision or unreadable file");
  // Stable two-field result consumed by the convenience launcher.
  printf("%s %u\n", kind == kAstRomOriginal ? "original" :
         kind == kAstRomReconstruction ? "reconstruction" : "restoration", week);
  return 0;
}

static bool Expect(AstBootResult actual, AstBootResult expected, const char *stage) {
  if (actual == expected) return true;
  fprintf(stderr, "AST boot check: %s failed (result %d, expected %d).\n", stage, actual, expected);
  return false;
}

static int Prepare(int argc, char **argv, bool *opening_preview, bool desktop) {
  if (opening_preview) *opening_preview = false;
  if (argc == 2 && !strcmp(argv[0], "--rom-info")) return RomInfo(argv[1]);
  const char *campaign = NULL, *rom = NULL, *supplement = NULL, *assets = NULL;
  const char *sram = NULL, *modem = NULL, *episode = NULL, *identity = NULL, *avatar = NULL;
  const char *save_out = NULL, *broadcast = NULL, *audio = NULL, *kind = NULL, *offset = NULL, *map = NULL;
  bool check = false, preview = false, fresh = false;
  for (int i = 0; i < argc; i++) {
    const char *key = argv[i];
    if (!strcmp(key, "--boot-check")) { if (check) return Usage(); check = true; continue; }
    if (!strcmp(key, "--opening-preview")) { if (preview) return Usage(); preview = true; continue; }
    if (!strcmp(key, "--fresh")) { if (fresh) return Usage(); fresh = true; continue; }
    const char **slot = NULL;
    if (!strcmp(key, "--campaign")) slot = &campaign;
    else if (!strcmp(key, "--rom")) slot = &rom;
    else if (!strcmp(key, "--supplement")) slot = &supplement;
    else if (!strcmp(key, "--assets")) slot = &assets;
    else if (!strcmp(key, "--sram")) slot = &sram;
    else if (!strcmp(key, "--save-out")) slot = &save_out;
    else if (!strcmp(key, "--broadcast-packets")) slot = &broadcast;
    else if (!strcmp(key, "--broadcast-audio")) slot = &audio;
    else if (!strcmp(key, "--broadcast-kind")) slot = &kind;
    else if (!strcmp(key, "--broadcast-offset-ms")) slot = &offset;
    else if (!strcmp(key, "--broadcast-map")) slot = &map;
    else if (!strcmp(key, "--modem")) slot = &modem;
    else if (!strcmp(key, "--episode")) slot = &episode;
    else if (!strcmp(key, "--identity")) slot = &identity;
    else if (!strcmp(key, "--avatar")) slot = &avatar;
    if (!slot || *slot || ++i == argc || !*argv[i] || !strncmp(argv[i], "--", 2)) return Usage();
    *slot = argv[i];
  }
  unsigned w, id, av;
  bool offline = modem && !strcmp(modem, "offline");
  if (!campaign || strcmp(campaign, "ast") || check == preview || !rom || !supplement ||
      (preview && (!opening_preview || !offline)) || (save_out && !preview) || (broadcast && !offline) || fresh == (sram != NULL) ||
      !modem || (!offline && strcmp(modem, "idle") && strcmp(modem, "unavailable")) ||
      !ParseDigit(episode, 1, 4, &w) || !ParseDigit(identity, 1, 7, &id) || !ParseDigit(avatar, 0, 1, &av))
    return Usage();
  if (audio || kind || offset || map) {
    if (!desktop || !preview || !audio || !kind || ((offset != NULL) == (map != NULL)) ||
        (strcmp(kind, "japanese-recording") && strcmp(kind, "english-recreation"))) return Usage();
    long ms = 0;
    if (offset) {
      char *end;
      errno = 0;
      ms = strtol(offset, &end, 10);
      if (errno || end == offset || *end || ms < -3600000 || ms > 3600000 ||
          ((*offset < '0' || *offset > '9') && *offset != '-' && *offset != '+')) return Usage();
    }
    programme = (AstHostProgramme){audio, kind, map, (int32)ms, w};
  }
  if (g_zenv.ram) return InputError("runtime already initialized");
  if (broadcast && !ReadBroadcastReplay(broadcast, w))
    return InputError("invalid or wrong-episode broadcast replay");
  uint8 save[kAstSaveSize];
  if (sram) {
    AstSaveResult result = AstSaveRead(sram, save);
    if (result != kAstSaveOk) return InputError(result == kAstSaveMissing ? "SRAM file missing; use --fresh explicitly" :
                                               result == kAstSaveInvalid ? "invalid AST SRAM" : "cannot read SRAM");
    // Don't silently change the identity/avatar of a supplied save. Actual
    // slot management and cross-identity policy are not implemented yet.
    if (save[0x2416] != id || save[0x1c] != av) return InputError("SRAM identity/avatar mismatch");
  }
  if (save_out) {
    // Existing destinations are permitted only when explicitly selected as
    // the exact loaded input path. A different output must not exist yet.
    const uint8 *expected = sram && !strcmp(sram, save_out) ? save : NULL;
    AstSaveResult result = AstSaveSessionBegin(&output_session, save_out, expected, w, id, av);
    if (result != kAstSaveOk) return InputError(result == kAstSaveConflict ?
        "save output exists or changed; load that exact path or choose a new file" : "invalid or unreadable save output");
  }
  uint8 *o = ReadExact(rom, 0x100000), *s = ReadExact(supplement, 0x200000);
  uint8 *a = assets ? ReadExact(assets, kAstBaseAssetSize) : NULL;
  const char *error = NULL;
  if (!o) error = "original ROM unreadable or wrong size";
  else if (!s) error = "supplemental ROM unreadable or wrong size";
  else if (assets && !a) error = "base asset pack unreadable or wrong size";
  else if (a && !AstAuthenticateBaseAssets(a, kAstBaseAssetSize)) error = "base asset pack revision mismatch";
  else {
    AstRomResult auth = AstAuthenticateRoms(o, 0x100000, s, 0x200000, w);
    if (auth == kAstRomOriginalMismatch) error = "original ROM revision/episode mismatch";
    else if (auth == kAstRomSupplementMismatch) error = "supplemental ROM revision/episode mismatch";
    else if (auth != kAstRomOk) error = "invalid ROM input";
    else if (a && !ZeldaInstallAssetPack(a, kAstBaseAssetSize)) error = "invalid base asset pack structure";
  }
  if (error) { free(o); free(s); free(a); return InputError(error); }
  // Asset and ROM buffers remain alive for this process, including the preview.
  // No normal config features, translation overrides, MSU or ALTTP saves.
#define STEP(expr, expected) if (!Expect((expr), (expected), #expr)) return 1
  STEP(ZeldaAstBeginOriginalBoot(o, 0x100000, s, 0x200000, w), kAstBootNeedsBsxDetection);
  STEP(ZeldaAstBootSetPersistentInput(sram ? save : NULL, sram ? sizeof(save) : 0, id, av), kAstBootNeedsBsxDetection);
  if (broadcast) {
    STEP(ZeldaAstBootAttachBroadcastReplay(&broadcast_replay), kAstBootNeedsBsxDetection);
    printf("AST broadcast source: %s replay, %zu packet arrivals.\n",
           broadcast_replay.kind == kAstBroadcastSynthetic ? "synthetic" : "reconstruction", broadcast_replay.count);
    if (save_out) puts("AST replay: explicit SRAM output selected; replay provenance is not stored in cartridge SRAM.");
  }
  STEP(ZeldaAstContinueOriginalBoot(offline ? kAstBootModemOffline :
       !strcmp(modem, "idle") ? kAstBootModemIdle : kAstBootModemUnavailable), kAstBootNeedsFirstNmi);
#undef STEP
  // The desktop owns the clock, renderer and audio queue. Start those before
  // the first logical boot frame, not after the indoor bank has discarded the
  // original startup sound command. Diagnostics still run synchronously.
  if (preview && desktop) {
    *opening_preview = true;
    return 0;
  }
  // The host does not know the sequence of intro routines. The boot machine
  // owns it; stop on the explicit pending platform operation, or any error.
  for (unsigned budget = 64; ZeldaAstBootGetPhase() != kAstBootNeedsWorldAudio; ) {
    AstBootResult before = ZeldaAstBootGetPhase();
    if (!budget--) return InputError("startup step budget exhausted");
    AstBootResult after = ZeldaAstBootAdvance(before, 0);
    if (after == kAstBootInvalidPhase || after != ZeldaAstBootGetPhase() || after == before)
      return InputError("startup phase failed");
  }
  if (g_zenv.ast_reference_seeded || g_zenv.ast_intro_save_pending || g_zenv.ast_intro_presentation_pending ||
      main_module_index != 3 || submodule_index != 15 || subsubmodule_index ||
      AstSaveValidate(g_zenv.sram, g_zenv.sram_size) != kAstSaveOk)
    return InputError("unexpected world boundary");
  if (offline) {
    if (!Expect(ZeldaAstBootAdvance(kAstBootNeedsWorldAudio, 0), kAstBootNeedsLandingNmi, "indoor SPC transfer") ||
        ZeldaAstBootGetPhase() != kAstBootNeedsLandingNmi || g_zenv.ast_reference_seeded || nmi_boolean ||
        AstSaveValidate(g_zenv.sram, g_zenv.sram_size) != kAstSaveOk)
      return InputError("unexpected offline landing boundary");
    if (opening_preview) *opening_preview = preview;
    printf("AST offline boot check: episode %u, room $%04X, indoor SPC transferred.\n"
           "%s No save written.\n", w, (unsigned)dungeon_room_index,
           preview ? "Starting experimental opening preview." : "Stopped at first landing NMI; not a playable build.");
    if (save_out) puts("Explicit cartridge SRAM output armed; only complete valid images will be written.");
    return 0;
  }
  printf("AST boot check: episode %u, room $%04X, module 03/0F/00.\n"
         "Stopped before required indoor SPC upload; not playable. No save written.\n", w, (unsigned)dungeon_room_index);
  return 0;
}

int AstHostPrepare(int argc, char **argv, bool *opening_preview) {
  return Prepare(argc, argv, opening_preview, false);
}

int AstHostPrepareDesktop(int argc, char **argv, bool *opening_preview) {
  return Prepare(argc, argv, opening_preview, true);
}

int AstHostRun(int argc, char **argv) {
  return AstHostPrepare(argc, argv, NULL);
}

bool AstHostAdvanceOpeningFrame(uint16 input) {
  // The original independent boot machine owns ordering. Do not route this
  // through the reference-seeded/ALTTP state recorder or reset machinery.
  if (ZeldaAstEpisodeCompleted() || ZeldaAstBootGetPhase() != kAstBootNeedsLandingNmi ||
      g_zenv.ast_reference_seeded)
    return false;
  if ((input & 0x30) == 0x30) input ^= 0x30;
  if ((input & 0xc0) == 0xc0) input ^= 0xc0;
  return ZeldaAstBootAdvance(kAstBootNeedsLandingNmi, input) == kAstBootNeedsOpeningMain &&
         ZeldaAstBootAdvance(kAstBootNeedsOpeningMain, 0) == kAstBootNeedsLandingNmi;
}

// Advance the reset phases at the same frame boundary as ordinary gameplay.
// Do not expose a partial main-loop operation or consume startup joypad input
// where the existing independent boot path uses zero.
bool AstHostDesktopNeedsWorldAudio(void) {
  return ZeldaAstBootGetPhase() == kAstBootNeedsWorldNmi;
}

bool AstHostAdvanceDesktopFrame(uint16 input) {
  AstBootResult before = ZeldaAstBootGetPhase();
  if (before == kAstBootNeedsLandingNmi)
    return AstHostAdvanceOpeningFrame(input);
  if (g_zenv.ast_reference_seeded || nmi_boolean) return false;
  switch (before) {
    case kAstBootNeedsFirstNmi: case kAstBootNeedsSecondNmi:
    case kAstBootNeedsThirdNmi: case kAstBootNeedsFourthNmi:
    case kAstBootNeedsGraphicsNmi: case kAstBootNeedsSaveNmi:
    case kAstBootNeedsWorldNmi: break;
    default: return false;
  }
  AstBootResult middle = ZeldaAstBootAdvance(before, 0);
  if (middle == kAstBootInvalidPhase || !nmi_boolean) return false;
  AstBootResult after = ZeldaAstBootAdvance(middle, 0);
  if (after == kAstBootInvalidPhase || after == middle) return false;
  if (after == kAstBootNeedsWorldAudio) {
    if (g_zenv.ast_intro_save_pending || g_zenv.ast_intro_presentation_pending ||
        main_module_index != 3 || submodule_index != 15 || subsubmodule_index ||
        AstSaveValidate(g_zenv.sram, g_zenv.sram_size) != kAstSaveOk)
      return false;
    return ZeldaAstBootAdvance(after, 0) == kAstBootNeedsLandingNmi && !nmi_boolean &&
        AstSaveValidate(g_zenv.sram, g_zenv.sram_size) == kAstSaveOk;
  }
  return !nmi_boolean;
}

// Nominal NTSC dot rate (21.477272 MHz / 4) and 341 dots per line.
// This is a free-running offline host model, not cycle-exact SNES timing.
enum { kAstDotRate = 5369318, kAstDotsPerLine = 341 };
bool AstHostCounterFrequencySupported(uint64 frequency) {
  return frequency != 0 && frequency <= UINT64_MAX / kAstDotRate;
}
uint8 AstHostHorizontalCounter(uint64 ticks, uint64 frequency) {
  assert(AstHostCounterFrequencySupported(frequency));
  // Reduce whole seconds before multiplication to avoid overflow on long runs.
  uint64 whole = (ticks / frequency % kAstDotsPerLine) * kAstDotRate;
  uint64 partial = (ticks % frequency) * kAstDotRate / frequency;
  return (uint8)((whole + partial) % kAstDotsPerLine);
}


bool AstHostFlushSave(bool final) {
  if (!output_session.path) return true;
  // Before native startup commits the current episode, do not write a fresh
  // or carried input. A normal early quit leaves the selected file untouched.
  if (ZeldaAstBootGetPhase() != kAstBootNeedsLandingNmi) return true;
  // The native game owns commits. An intermediate checksum mismatch is not
  // a save point, and the host must never repair or commit the working WRAM.
  if (AstSaveValidate(g_zenv.sram, g_zenv.sram_size) != kAstSaveOk) {
    if (!final) return true;
    fputs("AST save: final cartridge image is not valid; last valid disk save retained.\n", stderr);
    return false;
  }
  AstSaveResult result = final ? AstSaveSessionFinish(&output_session, g_zenv.sram, g_zenv.sram_size) :
      AstSaveSessionCheckpoint(&output_session, g_zenv.sram, g_zenv.sram_size);
  if (result == kAstSaveOk) return true;
  const char *reason = result == kAstSaveConflict ? "output changed or disappeared; refusing overwrite" :
      result == kAstSaveDurabilityUncertain ? "replacement succeeded but durability is uncertain" :
      result == kAstSaveInvalid ? "episode, identity or avatar mismatch" : "invalid output or I/O failure";
  fprintf(stderr, "AST save: %s.\n", reason);
  return false;
}
