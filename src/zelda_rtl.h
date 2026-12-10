// This file defines various things related to the runtime environment
// of the code
#ifndef ZELDA3_ZELDA_RTL_H_
#define ZELDA3_ZELDA_RTL_H_

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>

#include "types.h"
#include "features.h"

struct Snes;
struct Dsp;

typedef struct ZeldaEnv {
  uint8 *ram;
  uint8 *sram;
  size_t sram_size;
  bool ast_mode;
  bool ast_intro_presentation_pending; // native original intro reaches presentation boundary
  bool ast_intro_save_pending; // native intro stops after SRAM-dependent setup
  bool ast_reference_seeded; // development entry, not a native reset
  uint16 *vram;
  struct Ppu *ppu;
  struct SpcPlayer *player;
  struct Dma *dma;
  
  MemBlk dialogue_blk;
  MemBlk dialogue_font_blk;
  uint8 dialogue_flags;
} ZeldaEnv;
extern ZeldaEnv g_zenv;
extern int frame_ctr_dbg;

typedef void PlayerHandlerFunc();
typedef void HandlerFuncK(int k);

static inline void zelda_snes_dummy_write(uint32 adr, uint8 val) {}

void zelda_apu_write(uint32_t adr, uint8_t val);
uint8_t zelda_read_apui00();
uint8_t zelda_apu_read(uint32_t adr);
void zelda_ppu_write(uint32_t adr, uint8_t val);
void zelda_ppu_write_word(uint32_t adr, uint16_t val);


// 512x480 32-bit pixels. Returns true if we instead draw 1024x960
void HdmaSetup(uint32 addr6, uint32 addr7, uint8 transfer_unit, uint8 reg6, uint8 reg7, uint8 indirect_bank);

void ZeldaInitialize();
// AST development runtime; save/replay format not yet supported.
void ZeldaInitializeAst();
// Temporary ROM-backed extraction, shared with the development runner.
bool ZeldaConfigureAstCampaign(const uint8 *rom, size_t size, unsigned week);
struct AstBroadcastReplay;
// Non-owning session attachment, only after original campaign configuration.
// NULL detaches; reset and campaign reconfiguration also detach.
bool ZeldaAstAttachBroadcastReplay(struct AstBroadcastReplay *replay);
// Original $2197 bit 7; read on the game thread or under the host audio lock.
// Only programme audio is affected, never the native SPC or clock.
bool ZeldaAstProgrammeMuted(void);
void ZeldaAstClockTick(void);
// Boot-only entry to the shared main loop, before production dispatch is enabled.
void ZeldaAstBootRunFirstMain(void);
void ZeldaAstBootRunSecondMain(void);
void ZeldaAstBootRunThirdMain(void);
void ZeldaAstBootRunGraphicsMain(unsigned step);
void ZeldaAstBootRunSaveMain(void);
void ZeldaAstBootRunWorldMainPrefix(uint8 *previous, bool *temporary);
void ZeldaAstBootFinishWorldMain(uint8 previous, bool temporary);
void ZeldaAstBootRunOpeningMain(void);
void ZeldaAstBuildGlyphIndex(void);
const uint8 *ZeldaAstGlyphRecord(unsigned glyph);
void ZeldaAstInitializeSave(void);
void ZeldaAstCommitWorkingSave(void);
struct AstBroadcastIo;
// Original terminal save boundary. Host owns shutdown, disk persistence and handoff.
bool ZeldaAstPrepareEpisodeExit(const struct AstBroadcastIo *io);
void ZeldaAstPrepareSavePresentation(void);
// Bounded first restoration logo continuation: setup, reveal, 192 polls.
// Returns false at the next unsupported presentation or wrong profile.
bool ZeldaAstStepRestoredLogo(void);
bool ZeldaAstStepRestoredTitleGraphics(void);
// Bounded title-page graphics/input. The two AfterAudio calls require
// actual completion of the shared bank transfer; no SPC emulation here.
// The third title page and subsequent intro resumption are still guarded.
bool ZeldaAstBeginRestoredTitleRevealAfterAudio(void);
bool ZeldaAstStepRestoredTitlePoll(uint16 inputs);
bool ZeldaAstFinishRestoredTitleReloadAfterAudio(void);
// Bounded save-screen fade: music command and 0..15 brightness.
bool ZeldaAstStepRestoredSaveFade(void);
bool ZeldaConfigureAstInitialState(const uint8 *rom, size_t size, unsigned week);
bool ZeldaAstFinalizeInitialState(void);
bool ZeldaAstOriginalCampaign(void);
// Sticky native terminal result, cleared by reset/configuration. Host owns persistence.
bool ZeldaAstEpisodeCompleted(void);
// At the original item award boundary only, after eligibility checks.
bool ZeldaAstAddEpisodeScore(uint16 award);
bool ZeldaAstAwardItemScore(unsigned item);
unsigned ZeldaAstRestoredCampaignWeek(void);
// Native code uses upstream module identities. Original AST keeps its wire
// indices in WRAM. AST slot 0x10 is a no-op; slots 0x15-0x16 remain unresolved.
// Wire slot 0x17 is routed directly by the original AST frame loop.
// 0xff means no correspondence; mapping does not imply handler parity.
uint8 ZeldaDecodeMainModule(uint8 wire, bool original);
uint8 ZeldaEncodeMainModule(uint8 canonical, bool original);
uint8 ZeldaGetMainModule(void);
void ZeldaSetMainModule(uint8 canonical);
void ZeldaSetSavedMainModule(uint8 canonical);
void ZeldaAstBuildIntroTiles(void);
void ZeldaReset(bool preserve_sram);
void ZeldaDrawPpuFrame(uint8 *pixel_buffer, size_t pitch, uint32 render_flags);
void ZeldaRunFrameInternal(uint16 input, int run_what);
bool ZeldaRunFrame(int input_state);
// Existing StateRecorder input-command stream, no AST save-state snapshot.
// The returned view remains valid until the recorder changes.
void ZeldaAstResetInputRecording(void);
bool ZeldaAstGetInputRecording(MemBlk *log, uint32 *frames);
bool ZeldaAstStartInputReplay(MemBlk log, uint32 frames);
void LoadSongBank(const uint8 *p);
void ZeldaApuLock();
void ZeldaApuUnlock();
bool ZeldaIsPlayingMusicTrack(uint8 track);
uint8 ZeldaGetEntranceMusicTrack(int track);
void ZeldaSetLanguage(const char *language);
void PatchCommand(char cmd);

// Things for state management

enum {
  kSaveLoad_Save = 0,
  kSaveLoad_Load = 1,
  kSaveLoad_Replay = 2,
};

void SaveLoadSlot(int cmd, int which);
void ZeldaWriteSram();
void ZeldaReadSram();

typedef void ZeldaRunFrameFunc(uint16 input, int run_what);
typedef void ZeldaSyncAllFunc();

void ZeldaSetupEmuCallbacks(uint8 *emu_ram, ZeldaRunFrameFunc *func, ZeldaSyncAllFunc *sync_all);

// Button definitions, zelda splits them in separate 8-bit high/low
enum {
  kJoypadL_A = 0x80,
  kJoypadL_X = 0x40,
  kJoypadL_L = 0x20,
  kJoypadL_R = 0x10,

  kJoypadH_B = 0x80,
  kJoypadH_Y = 0x40,
  kJoypadH_Select = 0x20,
  kJoypadH_Start = 0x10,

  kJoypadH_Up = 0x8,
  kJoypadH_Down = 0x4,
  kJoypadH_Left = 0x2,
  kJoypadH_Right = 0x1,

  kJoypadH_AnyDir = 0xf,
};

#endif  // ZELDA3_ZELDA_RTL_H_
