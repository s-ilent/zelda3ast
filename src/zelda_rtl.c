#include "zelda_rtl.h"
#include "ast_broadcast.h"
#include "ending.h"
#include "ast_restored_title.h"
#include "messaging.h"
#include "dungeon.h"
#include "variables.h"
#include "misc.h"
#include "nmi.h"
#include "poly.h"
#include "attract.h"
#include "snes/ppu.h"
#include "snes/snes_regs.h"
#include "snes/dma.h"
#include "spc_player.h"
#include "util.h"
#include "audio.h"
#include "assets.h"
#include "load_gfx.h"
#include "hud.h"
#include "overworld.h"
#include "player.h"
#include "player_oam.h"
#include "tagalong.h"
#include "ancilla.h"
ZeldaEnv g_zenv;
uint8 g_ram[131072];

uint32 g_wanted_zelda_features;

static void Startup_InitializeMemory();

typedef struct SimpleHdma {
  const uint8 *table;
  const uint8 *indir_ptr;
  uint8 rep_count;
  uint8 mode;
  uint8 ppu_addr;
  uint8 indir_bank;
} SimpleHdma;
static void SimpleHdma_Init(SimpleHdma *c, DmaChannel *dc);
static void SimpleHdma_DoLine(SimpleHdma *c);

static const uint8 bAdrOffsets[8][4] = {
  {0, 0, 0, 0},
  {0, 1, 0, 1},
  {0, 0, 0, 0},
  {0, 0, 1, 1},
  {0, 1, 2, 3},
  {0, 1, 0, 1},
  {0, 0, 0, 0},
  {0, 0, 1, 1}
};
static const uint8 transferLength[8] = {
  1, 2, 2, 4, 4, 4, 2, 4
};
const uint16 kUpperBitmasks[] = { 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100, 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1 };
const uint8 kLitTorchesColorPlus[] = {31, 8, 4, 0};
const uint8 kDungeonCrystalPendantBit[13] = {0, 0, 4, 2, 0, 16, 2, 1, 64, 4, 1, 32, 8};
const int8 kGetBestActionToPerformOnTile_x[4] = { 7, 7, -3, 16 };
const int8 kGetBestActionToPerformOnTile_y[4] = { 6, 24, 12, 12 };
#define AT_WORD(x) (uint8)(x), (x)>>8
// direct
static const uint8 kAttractDmaTable0[13] = {0x20, AT_WORD(0x00ff), 0x50, AT_WORD(0xe018), 0x50, AT_WORD(0xe018), 1, AT_WORD(0x00ff), 0};
static const uint8 kAttractDmaTable1[10] = {0x48, AT_WORD(0x00ff), 0x30, AT_WORD(0xd830), 1, AT_WORD(0x00ff), 0};
static const uint8 kHdmaTableForEnding[19] = {
  0x52, AT_WORD(0x600), 8, AT_WORD(0xe2), 8, AT_WORD(0x602), 5, AT_WORD(0x604), 0x10, AT_WORD(0x606), 0x81, AT_WORD(0xe2), 0,
};
static const uint8 kSpotlightIndirectHdma[7] = {0xf8, AT_WORD(0x1b00), 0xf8, AT_WORD(0x1bf0), 0};
static const uint8 kMapModeHdma0[7] = {0xf0, AT_WORD(0xdd27), 0xf0, AT_WORD(0xde07), 0};
static const uint8 kMapModeHdma1[7] = {0xf0, AT_WORD(0xdee7), 0xf0, AT_WORD(0xdfc7), 0};
static const uint8 kAttractIndirectHdmaTab[7] = {0xf0, AT_WORD(0x1b00), 0xf0, AT_WORD(0x1be0), 0};
static const uint8 kHdmaTableForPrayingScene[7] = {0xf8, AT_WORD(0x1b00), 0xf8, AT_WORD(0x1bf0), 0};

void zelda_ppu_write(uint32_t adr, uint8_t val) {
  assert(adr >= INIDISP && adr <= STAT78);
  ppu_write(g_zenv.ppu, (uint8)adr, val);
}

void zelda_ppu_write_word(uint32_t adr, uint16_t val) {
  zelda_ppu_write(adr, val);
  zelda_ppu_write(adr + 1, val >> 8);
}

static const uint8 *SimpleHdma_GetPtr(uint32 p) {
  switch (p) {

  case 0xCFA87: return kAttractDmaTable0;
  case 0xCFA94: return kAttractDmaTable1;
  case 0xebd53: return kHdmaTableForEnding;
  case 0x0F2FB: return kSpotlightIndirectHdma;
  case 0x80db27: return kSpotlightIndirectHdma;
  case 0xabdcf: return kMapModeHdma0;             // mode7
  case 0xabdd6: return kMapModeHdma1;             // mode7
  case 0xABDDD: return kAttractIndirectHdmaTab;   // mode7
  case 0x2c80c: return kHdmaTableForPrayingScene;

  case 0x1b00: return (uint8 *)(ZeldaAstOriginalCampaign() ? hdma_table_dynamic_orig_pos : hdma_table_dynamic);
  case 0x1be0: return (uint8 *)(ZeldaAstOriginalCampaign() ? hdma_table_dynamic_orig_pos : hdma_table_dynamic) + 0xe0;
  case 0x1bf0: return (uint8 *)(ZeldaAstOriginalCampaign() ? hdma_table_dynamic_orig_pos : hdma_table_dynamic) + 0xf0;
  case 0xadd27: return (uint8*)kMapMode_Zooms1;
  case 0xade07: return (uint8*)kMapMode_Zooms1 + 0xe0;
  case 0xadee7: return (uint8*)kMapMode_Zooms2;
  case 0xadfc7: return (uint8*)kMapMode_Zooms2 + 0xe0;
  case 0x600: return &g_ram[0x600];
  case 0x602: return &g_ram[0x602];
  case 0x604: return &g_ram[0x604];
  case 0x606: return &g_ram[0x606];
  case 0xe2: return &g_ram[0xe2];
  default:
    assert(0);
    return NULL;
  }
}

static void SimpleHdma_Init(SimpleHdma *c, DmaChannel *dc) {
  if (!dc->hdmaActive) {
    c->table = 0;
    return;
  }
  c->table = SimpleHdma_GetPtr(dc->aAdr | dc->aBank << 16);
  c->rep_count = 0;
  c->mode = dc->mode | dc->indirect << 6;
  c->ppu_addr = dc->bAdr;
  c->indir_bank = dc->indBank;
}

static void SimpleHdma_DoLine(SimpleHdma *c) {
  if (c->table == NULL)
    return;
  bool do_transfer = false;
  if ((c->rep_count & 0x7f) == 0) {
    c->rep_count = *c->table++;
    if (c->rep_count == 0) {
      c->table = NULL;
      return;
    }
    if(c->mode & 0x40) {
      c->indir_ptr = SimpleHdma_GetPtr(c->indir_bank << 16 | c->table[0] | c->table[1] * 256);
      c->table += 2;
    }
    do_transfer = true;
  }
  if(do_transfer || c->rep_count & 0x80) {
    for(int j = 0, j_end = transferLength[c->mode & 7]; j < j_end; j++) {
      uint8 v = c->mode & 0x40 ? *c->indir_ptr++ : *c->table++;
      zelda_ppu_write(0x2100 + c->ppu_addr + bAdrOffsets[c->mode & 7][j], v);
    }
  }
  c->rep_count--;
}

static void ConfigurePpuSideSpace() {
  // Let PPU impl know about the maximum allowed extra space on the sides and bottom
  int extra_right = 0, extra_left = 0, extra_bottom = 0;
//  printf("main %d, sub %d  (%d, %d, %d)\n", main_module_index, submodule_index, BG2HOFS_copy2, room_bounds_x.v[2 | (quadrant_fullsize_x >> 1)], quadrant_fullsize_x >> 1);
  int mod = ZeldaGetMainModule();
  if (mod == 14)
    mod = ZeldaDecodeMainModule(saved_module_for_menu, ZeldaAstOriginalCampaign());
  if (mod == 9) {
    if (ZeldaGetMainModule() == 14 && submodule_index == 7 && overworld_map_state >= 4) {
      // World map
      extra_left = kPpuExtraLeftRight, extra_right = kPpuExtraLeftRight;
      extra_bottom = 16;
    } else {
      // outdoors
      extra_left = BG2HOFS_copy2 - ow_scroll_vars0.xstart;
      extra_right = ow_scroll_vars0.xend - BG2HOFS_copy2;
      extra_bottom = ow_scroll_vars0.yend - BG2VOFS_copy2;
    }
  } else if (mod == 7) {
    // indoors, except when the light cone is in use
    if (!(hdr_dungeon_dark_with_lantern && TS_copy != 0)) {
      int qm = quadrant_fullsize_x >> 1;
      extra_left = IntMax(BG2HOFS_copy2 - room_bounds_x.v[qm], 0);
      extra_right = IntMax(room_bounds_x.v[qm + 2] - BG2HOFS_copy2, 0);
    }

    int qy = quadrant_fullsize_y >> 1;
    extra_bottom = IntMax(room_bounds_y.v[qy + 2] - BG2VOFS_copy2, 0);
  } else if (mod == 20 || mod == 0 || mod == 1) {
    extra_left = kPpuExtraLeftRight, extra_right = kPpuExtraLeftRight;
    extra_bottom = 16;
  }
  PpuSetExtraSideSpace(g_zenv.ppu, extra_left, extra_right, extra_bottom);
}

void ZeldaDrawPpuFrame(uint8 *pixel_buffer, size_t pitch, uint32 render_flags) {
  SimpleHdma hdma_chans[2];

  PpuBeginDrawing(g_zenv.ppu, pixel_buffer, pitch, render_flags);

  dma_startDma(g_zenv.dma, HDMAEN_copy, true);

  SimpleHdma_Init(&hdma_chans[0], &g_zenv.dma->channel[6]);
  SimpleHdma_Init(&hdma_chans[1], &g_zenv.dma->channel[7]);

  // Cheat: Let the PPU impl know about the hdma perspective correction so it can avoid guessing.
  if ((render_flags & kPpuRenderFlags_4x4Mode7) && g_zenv.ppu->mode == 7) {
    if (hdma_chans[0].table == kMapModeHdma0)
      PpuSetMode7PerspectiveCorrection(g_zenv.ppu, kMapMode_Zooms1[0], kMapMode_Zooms1[223]);
    else if (hdma_chans[0].table == kMapModeHdma1)
      PpuSetMode7PerspectiveCorrection(g_zenv.ppu, kMapMode_Zooms2[0], kMapMode_Zooms2[223]);
    else if (hdma_chans[0].table == kAttractIndirectHdmaTab)
      PpuSetMode7PerspectiveCorrection(g_zenv.ppu, hdma_table_dynamic[0], hdma_table_dynamic[223]);
    else
      PpuSetMode7PerspectiveCorrection(g_zenv.ppu, 0, 0);
  }

  if (g_zenv.ppu->extraLeftRight != 0 || render_flags & kPpuRenderFlags_Height240)
    ConfigurePpuSideSpace();

  int height = render_flags & kPpuRenderFlags_Height240 ? 240 : 224;

  for (int i = 0; i <= height; i++) {
    if (i == 128 && irq_flag) {
      zelda_ppu_write(BG3HOFS, selectfile_var8);
      zelda_ppu_write(BG3HOFS, selectfile_var8 >> 8);
      zelda_ppu_write(BG3VOFS, 0);
      zelda_ppu_write(BG3VOFS, 0);
      if (irq_flag & 0x80) {
        irq_flag = 0;
        zelda_snes_dummy_write(NMITIMEN, 0x81);
      }
    }
    ppu_runLine(g_zenv.ppu, i);
    SimpleHdma_DoLine(&hdma_chans[0]);
    SimpleHdma_DoLine(&hdma_chans[1]);
  }
}

void HdmaSetup(uint32 addr6, uint32 addr7, uint8 transfer_unit, uint8 reg6, uint8 reg7, uint8 indirect_bank) {
  Dma *dma = g_zenv.dma;
  if (addr6) {
    dma_write(dma, DMAP6, transfer_unit);
    dma_write(dma, BBAD6, reg6);
    dma_write(dma, A1T6L, addr6);
    dma_write(dma, A1T6H, addr6 >> 8);
    dma_write(dma, A1B6, addr6 >> 16);
    dma_write(dma, DAS60, indirect_bank);
  }
  dma_write(dma, DMAP7, transfer_unit);
  dma_write(dma, BBAD7, reg7);
  dma_write(dma, A1T7L, addr7);
  dma_write(dma, A1T7H, addr7 >> 8);
  dma_write(dma, A1B7, addr7 >> 16);
  dma_write(dma, DAS70, indirect_bank);
}

static void ZeldaInitializationCode() {
  zelda_snes_dummy_write(NMITIMEN, 0);
  zelda_snes_dummy_write(HDMAEN, 0);
  zelda_snes_dummy_write(MDMAEN, 0);

  Sound_LoadIntroSongBank();

  Startup_InitializeMemory();

  animated_tile_data_src = 0xa680;
  dma_source_addr_9 = 0xb280;
  dma_source_addr_14 = 0xb280 + 0x60;
  zelda_snes_dummy_write(NMITIMEN, 0x81);
}

static void ClearOamBuffer() {  // 80841e
  for (int i = 0; i < 128; i++)
    oam_buf[i].y = 0xf0;
}

// AST $80:8A55, scheduler data referenced by the four episode variants.
// This is extracted configuration, not an alternate game loop. The active
// event handlers still need porting; do not silently discard a scheduled event.
static struct {
  bool configured;
  uint16 masks[4][60], delays[4][60];
  AstEventTables event_tables;
  AstScoreTables score_tables;
  AstEndingExitProgram ending_exit;
  AstEndingTables ending_tables;
  AstEndingSceneMessages ending_messages;
  AstEndingPoseTables ending_poses;
  bool episode_completed;
  uint16 glyph_index[513];
  uint8 save_defaults[62], save_defaults_debug[62];
  uint16 start_identity_masks[7], start_signature, start_thresholds[4][2];
  uint8 start_avatar[2];
  unsigned start_week;
  bool start_ready, start_debug;
  uint8 save_screen_tiles[0x1000], save_screen_map[0x800], save_screen_palette[0x60];
  uint8 logo_tiles[0x600], logo_map[0x800], logo_palette[0x60];
  uint8 title_map[2][0xc00], title_palette[2][0x200], title_tiles[2][0x8000], title_overlay[2][0x6000];
  AstRestoredTitlePage title_state;
  unsigned logo_steps, title_steps, title_page, save_fade_steps;
  unsigned week;
  bool save_debug, original;
  uint8 packed_tiles[512][44];
} ast_campaign;

static size_t AstCampaignRomOffset(uint32 addr) {
  return ((addr >> 16) & 127) * 32768u + (addr & 32767);
}
static uint16 AstCampaignRead16(const uint8 *p) { return p[0] | p[1] << 8; }
static uint16 AstCampaignGet(unsigned off) { return AstCampaignRead16(g_ram + off); }
static void AstCampaignSet(unsigned off, uint16 value) {
  g_ram[off] = value; g_ram[off + 1] = value >> 8;
}
// Extract only the data required by the original post-save continuation.
// This does not configure original broadcast boot or claim full ROM support.
bool ZeldaConfigureAstInitialState(const uint8 *rom, size_t size, unsigned week) {
  ast_campaign.start_ready = false;
  if (!rom || (size != 0x100000 && size != 0x400000) || week < 1 || week > 4) return false;
  bool original = size == 0x100000;
  // The original post-save continuation is retained (but bypassed) in
  // restoration ROMs. Read its identity masks and signature by operands.
  static const uint32 tails[] = {0x8cd020, 0x8cdec4, 0x8ce1da, 0x8ce85b};
  const uint8 *tail = rom + AstCampaignRomOffset(tails[week - 1]);
  if (memcmp(tail, original ? "\x22\x10\x80\x9f" : "\x5c\x00\x80\xa4", 4) || tail[0x71] != 0xbf ||
      tail[0x74] != 0x8c || tail[0x12c] != 0xbf || tail[0x12f] != 0x8c)
    return false;
  unsigned signature = AstCampaignRead16(tail + 0x72);
  unsigned masks = AstCampaignRead16(tail + 0x12d);
  if (signature < 0x8000 || signature > 0xfffe || masks < 0x8000 || masks > 0xfff2)
    return false;
  if (AstCampaignRead16(rom + AstCampaignRomOffset(0x9f800c)) != (week - 1) * 2) return false;
  ast_campaign.start_signature = AstCampaignRead16(rom + AstCampaignRomOffset(0x8c0000 | signature));
  for (unsigned i = 0; i < 7; i++)
    ast_campaign.start_identity_masks[i] = AstCampaignRead16(rom + AstCampaignRomOffset(0x8c0000 | masks) + i * 2);
  // Original avatar and event-stage tables. The retained restoration
  // continuation has the same tables and helper relocation operands.
  if (tail[0x188] != 0xbf || tail[0x18b] != 0x8c || tail[0x18f] != 0x20 ||
      tail[0x192] != 0x22 || tail[0x196] != 0x22 || tail[0x19a] != 0x6b)
    return false;
  unsigned avatar = AstCampaignRead16(tail + 0x189);
  unsigned stage = AstCampaignRead16(tail + 0x197);
  if (avatar < 0x8000 || avatar > 0xfffe || stage < 0x8000 || stage > 0xffcb || tail[0x199] != 0x8c)
    return false;
  memcpy(ast_campaign.start_avatar, rom + AstCampaignRomOffset(0x8c0000 | avatar), 2);
  const uint8 *helper = rom + AstCampaignRomOffset(0x8c0000 | stage);
  for (unsigned i = 0; i < 4; i++) {
    static const unsigned ops[] = {0x17, 0x1d, 0x23, 0x29};
    if (helper[ops[i]] != 0xd9) return false;
    unsigned addr = AstCampaignRead16(helper + ops[i] + 1);
    if (addr < 0x8000 || addr > 0xfffc) return false;
    for (unsigned j = 0; j < 2; j++)
      ast_campaign.start_thresholds[i][j] = AstCampaignRead16(rom + AstCampaignRomOffset(0x8c0000 | addr) + j * 2);
  }
  ast_campaign.start_week = week;
  ast_campaign.start_debug = AstCampaignRead16(rom + AstCampaignRomOffset(0x9f800e)) != 0;
  ast_campaign.start_ready = true;
  return true;
}
static AstBroadcastReplay *ast_broadcast_replay;
// The offline programme has no packet receiver, but original event/ending
// writes to $2197 still affect the host radio-control output. This is a
// session latch, not part of cartridge SRAM or an emulated BS-X register map.
static uint8 ast_offline_radio;

static uint8 AstOfflineRadioRead(void *context, uint16 address) {
  (void)context;
  if (address != 0x2197) abort();
  return ast_offline_radio;
}

static void AstOfflineRadioWrite(void *context, uint16 address, uint8 value) {
  (void)context;
  if (address != 0x2197) abort();
  ast_offline_radio = value;
}

static AstBroadcastIo AstCampaignRadioIo(void) {
  if (ast_broadcast_replay) return AstBroadcastReplay_Io(ast_broadcast_replay);
  AstBroadcastIo io = {NULL, AstOfflineRadioRead, AstOfflineRadioWrite};
  return io;
}

bool ZeldaAstProgrammeMuted(void) {
  if (!ZeldaAstOriginalCampaign()) return false;
  AstBroadcastIo io = AstCampaignRadioIo();
  return (io.read(io.context, 0x2197) & 0x80) != 0;
}

bool ZeldaConfigureAstCampaign(const uint8 *rom, size_t size, unsigned week) {
  ast_broadcast_replay = NULL;
  ast_offline_radio = 0;
  static const uint32 roots[] = {0x8cd63a, 0x8ce4de, 0x8ce7f4, 0x8cee75};
  ast_campaign.configured = false;
  ast_campaign.start_ready = false;
  ast_campaign.episode_completed = false;
  ast_campaign.logo_steps = ast_campaign.title_steps = ast_campaign.title_page = ast_campaign.save_fade_steps = 0;
  ast_campaign.title_state = (AstRestoredTitlePage){0};
  if (!rom || (size != 0x400000 && size != 0x100000) || week < 1 || week > 4) return false;
  bool original = size == 0x100000;
  if (original && (!AstBroadcast_ExtractEventTables(rom, size, &ast_campaign.event_tables) ||
                   !AstRental_Configure(rom, size, week) ||
                   !AstBroadcast_ExtractScoreTables(rom, size, &ast_campaign.score_tables) ||
                   !AstBroadcast_ExtractEndingExit(rom, size, &ast_campaign.ending_exit) ||
                   !AstBroadcast_ExtractEndingTables(rom, size, &ast_campaign.ending_tables) ||
                   !ZeldaAstExtractEndingSceneMessages(rom, size, &ast_campaign.ending_messages) ||
                   !ZeldaAstExtractEndingPoseTables(rom, size, &ast_campaign.ending_poses) ||
                   !LinkOam_ConfigureAst(rom, size) ||
                   !ZeldaConfigureAstEntranceTriggers(rom, size))) return false;
  const uint8 *p = rom + AstCampaignRomOffset(roots[week - 1]);
  if (memcmp(p, "\x8b\x4b\xab\xac\xb2\x02\xb9", 7) ||
      p[9] != 0x85 || p[10] != 2 || p[11] != 0xb9 ||
      p[14] != 0x85 || p[15] != 4) return false;
  unsigned tables[2] = {AstCampaignRead16(p + 7), AstCampaignRead16(p + 12)};
  for (unsigned t = 0; t < 2; t++) {
    if (tables[t] < 0x8000 || tables[t] > 0xfff8) return false;
    for (unsigned e = 0; e < 4; e++) {
      unsigned a = AstCampaignRead16(rom + AstCampaignRomOffset(0x8c0000 | (tables[t] + 2 * e)));
      if (a < 0x8000 || a > 0x10000 - 120) return false;
      for (unsigned m = 0; m < 60; m++)
        (t ? ast_campaign.delays : ast_campaign.masks)[e][m] =
            AstCampaignRead16(rom + AstCampaignRomOffset(0x8c0000 | (a + m * 2)));
    }
  }
  // AST sparse glyph graphics directory: five presence bytes per record.
  // Build cumulative byte offsets; these are not dialogue pointers.
  const uint8 *text = rom + AstCampaignRomOffset(0x8ea7b0);
  if (memcmp(text, "\x8b\xa9\x7f\x48\xab\xc2\x30\x9c\x00\x5b\xa2\x00\x00\x9b\xbf", 15) ||
      memcmp(text + 18, "\xeb\x85\x00\xbf", 4)) return false;
  uint32 addr = text[15] | text[16] << 8 | text[17] << 16;
  size_t off = AstCampaignRomOffset(addr);
  if ((addr & 0xffff) < 0x8000 || off + 512 * 5 > size) return false;
  uint16 total = 0;
  for (unsigned i = 0; i < 512; i++) {
    ast_campaign.glyph_index[i] = total;
    for (unsigned j = 0; j < 5; j++) {
      unsigned bits = rom[off + i * 5 + j];
      for (; bits; bits &= bits - 1) total++;
    }
  }
  ast_campaign.glyph_index[512] = total;
  // The 5-byte directory specifies nonzero bytes of 44-byte tile records.
  // The 4 leading bytes are implicitly zero. Data ends at the directory.
  size_t tile_off = AstCampaignRomOffset(0x8eb1d7);
  if (off < tile_off || off - tile_off != total) return false;
  const uint8 *tile = rom + tile_off;
  memset(ast_campaign.packed_tiles, 0, sizeof(ast_campaign.packed_tiles));
  for (unsigned i = 0; i < 512; i++) {
    unsigned k = ast_campaign.glyph_index[i];
    for (unsigned j = 0; j < 40; j++)
      if (rom[off + i * 5 + j / 8] & (0x80 >> (j % 8)))
        ast_campaign.packed_tiles[i][j + 4] = tile[k++];
    if (k != ast_campaign.glyph_index[i + 1]) return false;
  }
  // The original save initializer chooses 31-word presets from bank $84.
  static const uint32 save_loaders[] = {0x8cd3c5, 0x8ce269, 0x8ce57f, 0x8cec00};
  const uint8 *loader = rom + AstCampaignRomOffset(save_loaders[week - 1]);
  if (memcmp(loader, "\x8b\xa9\x84\x48\xab\xc2\x30", 7) || loader[19] != 0xbf || loader[43] != 0xb9) return false;
  unsigned table = AstCampaignRead16(loader + 20), data = AstCampaignRead16(loader + 44);
  if (table < 0x8000 || table > 0xfff8 || data < 0x8000) return false;
  unsigned offset = AstCampaignRead16(rom + AstCampaignRomOffset(0x8c0000 | table) + (week - 1) * 2);
  if (data + offset + 62 > 0x10000) return false;
  memcpy(ast_campaign.save_defaults, rom + AstCampaignRomOffset(0x840000 | (data + offset)), 62);
  memcpy(ast_campaign.save_defaults_debug, rom + AstCampaignRomOffset(0x840000 | data), 62);
  // Restored $A4:82ff screen setup; validate the active DMA operands.
  if (!original) {
    // Restoration-only first logo: validate the DMA operands and the
    // 192-poll hold loop before extracting the three data blocks.
    const uint8 *logo = rom + AstCampaignRomOffset(0xa88000);
    if (memcmp(logo, "\x9c\x10\x42\x08\x48\xe2\x30", 7) ||
        memcmp(logo + 0xe2, "\xa9\x18\xa8\xa2\x00\x90\xa0\x00\x06", 9) ||
        memcmp(logo + 0xf6, "\xa9\x18\xa8\xa2\x00\x98\xa0\x00\x08", 9) ||
        memcmp(logo + 0x109, "\xa9\x22\xa9\xa2\x00\xf0\xa0\x60\x00", 9) ||
        memcmp(logo + 0x123, "\xa2\x00\xad\x12\x42\x29\x80\xf0\xf9\xad\x12\x42\x29\x80\xd0\xf9\xe8\xe0\xc0\xd0\xed\x5c\x00\xf0\xc1", 24)) return false;
    memcpy(ast_campaign.logo_tiles, rom + AstCampaignRomOffset(0xa89000), sizeof(ast_campaign.logo_tiles));
    memcpy(ast_campaign.logo_map, rom + AstCampaignRomOffset(0xa89800), sizeof(ast_campaign.logo_map));
    memcpy(ast_campaign.logo_palette, rom + AstCampaignRomOffset(0xa9f000), sizeof(ast_campaign.logo_palette));
    // The first two Mode 3 pages share graphics, reveal and input/fade
    // mechanics. Check each page's actual DMA and controller operands.
    for (unsigned page = 0; page < 2; ++page) {
      unsigned bank = 0xc1 + page * 2;
      const uint8 *title = rom + AstCampaignRomOffset(bank << 16 | 0xf000);
      unsigned overlay = page ? 0x193 : 0x1aa;
      unsigned poll = page ? 0x1d0 : 0x1e7;
      if (memcmp(title, "\x78\x18\xfb\xe2\x30\xa9\x00\xa9\x80", 9) ||
          memcmp(title + 0x128, "\xa2\x00\x80\x8e\x16\x21", 6) ||
          memcmp(title + 0x135, "\x00\xe1\x8e\x02\x43\xa9", 6) || title[0x13b] != bank ||
          memcmp(title + 0x13c, "\x8d\x04\x43\xa2\x00\x0c", 6) ||
          memcmp(title + 0x156, "\x00\xea\x8e\x02\x43\xa9", 6) || title[0x15c] != bank ||
          memcmp(title + 0x15d, "\x8d\x04\x43\xa2\x00\x02", 6) ||
          memcmp(title + 0x17a, "\xa2\x00\x80\x8e\x02\x43\xa9", 7) || title[0x181] != bank - 1 ||
          memcmp(title + 0x182, "\x8d\x04\x43\xa2\x00\x80", 6) ||
          memcmp(title + overlay, "\xa2\x00\x80\x8e\x02\x43\xa9", 7) || title[overlay + 7] != bank ||
          memcmp(title + overlay + 8, "\x8d\x04\x43\xa2\x00\x60", 6) ||
          memcmp(title + poll, "\xad\x18\x42\x29\xf0\xf0\xd0\x05\xca\xd0\xdd\x80\x07\xa9\x01\x00\x8f\xf0\xff\x7f", 20)) return false;
      memcpy(ast_campaign.title_map[page], rom + AstCampaignRomOffset(bank << 16 | 0xe100), 0xc00);
      memcpy(ast_campaign.title_palette[page], rom + AstCampaignRomOffset(bank << 16 | 0xea00), 0x200);
      memcpy(ast_campaign.title_tiles[page], rom + AstCampaignRomOffset((bank - 1) << 16 | 0x8000), 0x8000);
      memcpy(ast_campaign.title_overlay[page], rom + AstCampaignRomOffset(bank << 16 | 0x8000), 0x6000);
    }
    const uint8 *screen = rom + AstCampaignRomOffset(0xa48300);
    if (memcmp(screen, "\x30\xa9\x80\x8d\x21\x21", 6) ||
        memcmp(rom + AstCampaignRomOffset(0xa48314), "\xa9\x18\xa4\xa2\x00\x90\xa0\x00\x10", 9) ||
        memcmp(rom + AstCampaignRomOffset(0xa48328), "\xa9\x18\xa4\xa2\x00\xa0\xa0\x00\x08", 9) ||
        memcmp(rom + AstCampaignRomOffset(0xa48363), "\xa9\x22\xa4\xa2\x00\x8f\xa0\x60\x00", 9)) return false;
    if (memcmp(rom + AstCampaignRomOffset(0xa48371), "\xad\x12\x42\x29\x80\xf0\xf9\xa9\x0b\x8d\x40\x21\xa2\x00\x8e\x00\x21\xad\x12\x42\x29\x80\xf0\xf9\xe8\x8e\x00\x21\xad\x12\x42\x29\x80\xd0\xf9\xe0\x0f\xd0\xea", 0x27)) return false;
    memcpy(ast_campaign.save_screen_tiles, rom + AstCampaignRomOffset(0xa49000), 0x1000);
    memcpy(ast_campaign.save_screen_map, rom + AstCampaignRomOffset(0xa4a000), 0x800);
    memcpy(ast_campaign.save_screen_palette, rom + AstCampaignRomOffset(0xa48f00), 0x60);
  }
  ast_campaign.original = original;
  ast_campaign.week = week;
  ast_campaign.save_debug = AstCampaignRead16(rom + AstCampaignRomOffset(0x9f800e)) != 0;
  if (!ZeldaConfigureAstItemGraphics(rom, size) || !ZeldaConfigureAstInitialState(rom, size, week)) return false;
  if (original && (!ZeldaConfigureAstFollower(rom, size) || !ZeldaConfigureAstItemReceipt(rom, size) || !ZeldaConfigureAstPlayerMagic(rom, size, week) || !ZeldaConfigureAstDialogue(rom, size) || !ZeldaConfigureAstAvatarGraphics(rom, size) || !ZeldaConfigureAstTilesets(rom, size) || !ZeldaConfigureAstWorldLoad(rom, size) || !ZeldaConfigureAstHud(rom, size, week) || !ZeldaConfigureAstDungeonRooms(rom, size) || !ZeldaConfigureAstOverworldExits(rom, size))) return false;
  if (original && !ZeldaConfigureAstOverworldSpc(rom, size)) return false;
  ast_campaign.configured = true;
  return true;
}

// Original broadcast $12:5000 maps to restored $70:2000. Three
// 0x500-byte banks are the live save, backup, and carry-over copy.
static void AstSaveSet(unsigned off, uint16 v) {
  g_zenv.sram[off] = v; g_zenv.sram[off + 1] = v >> 8;
}
static unsigned AstSaveGet(unsigned off) { return AstCampaignRead16(g_zenv.sram + off); }
void ZeldaAstCommitWorkingSave(void) {
  // Original $80:8996: update the per-room byte, commit the 0x500-byte
  // working save, then calculate the wrapping byte sum over three 4 KiB banks.
  AstBroadcast_CommitWorkingSave(g_ram, g_zenv.sram);
}

bool ZeldaAstPrepareEpisodeExit(const AstBroadcastIo *io) {
  return ZeldaAstOriginalCampaign() && AstBroadcast_EndingCommit(g_ram, g_zenv.sram,
      g_zenv.sram_size, &ast_campaign.ending_exit, io);
}

static void AstSaveClearResult(void) {
  if (!g_zenv.sram[0x2421]) return;
  uint8 score = g_zenv.sram[0x2421];
  AstCampaignSet(0, score);
  AstSaveSet(0x2420, 0);
  AstCampaignSet(0xf420, 0);
  g_zenv.sram[0x236e] = score;
  if (score < g_zenv.sram[0x236f]) g_zenv.sram[0x236f] = score;
}
static void AstRestoreMinuteOverride(void) {
  // 65816 long word access to $7f:ffff crosses into mirrored $80:0000.
  uint16 minute = AstCampaignGet(0xf4ff);
  if (minute) { g_ram[0x1ffff] = minute; g_ram[0] = minute >> 8; }
}
void ZeldaAstInitializeSave(void) {
  if (!ast_campaign.configured || g_zenv.sram_size != 0x4000) abort();
  uint8 *s = g_zenv.sram;
  unsigned episode = (ast_campaign.week - 1) * 2;
  uint8 keep[10];
  memcpy(keep, s + 0x2416, 2);
  AstCampaignSet(0xbf, 1);
  AstCampaignSet(0, 0);
  if (AstSaveGet(0x23e3) != 0x55aa || (uint16)(g_ram[0x1fff1] - s[0x2411]) >= 2) {
    memset(s + 0x2000, 0, 0x500);
    memcpy(s + 0x2340, ast_campaign.save_debug && !(g_ram[0xf0] & 0x20) ?
        ast_campaign.save_defaults_debug : ast_campaign.save_defaults, 62);
    AstSaveSet(0x240e, 0xff);
  }
  // Preserve the four extra words after the potential reset, as on hardware.
  memcpy(keep + 2, s + 0x2418, 8);
  if (AstSaveGet(0x240e) != episode) {
    AstSaveClearResult();
    memcpy(s + 0x2500, s + 0x2000, 0x500);
    memset(s + 0x2000, 0, 0x500);
  }
  bool same_identity = AstSaveGet(0x2410) == AstCampaignGet(0x1fff0) &&
      AstSaveGet(0x2412) == AstCampaignGet(0x1fff2);
  // Restoration W1 hook publishes an override before testing the hour.
  if (!ast_campaign.original && ast_campaign.week == 1 && same_identity && g_ram[0xf4ff])
    g_ram[0x1ffff] = g_ram[0xf4ff];
  if (same_identity && s[0x2414] == g_ram[0x1fff9]) {
    memcpy(g_ram + 0xf000, s + 0x2000, 0x500);
    if (!ast_campaign.original) AstRestoreMinuteOverride();
    if (g_ram[0xf421]) {
      uint8 score = g_ram[0xf421];
      AstCampaignSet(0, score);
      if (g_ram[0x1ffff] >= 0x35) {
        AstCampaignSet(0xf420, 0);
        g_ram[0xf36e] = score;
        if (score < g_ram[0xf36f]) g_ram[0xf36f] = score;
      }
    }
  } else {
    AstSaveClearResult();
    memcpy(s + 0x2a00, s + 0x2000, 0x500);
    memcpy(g_ram + 0xf000, s + 0x2500, 0x500);
    if (!ast_campaign.original && ast_campaign.week > 1) AstRestoreMinuteOverride();
    for (unsigned i = 0; i < 6; i++) memset(g_ram + 0xf000 + i * 32, 0, 24);
    g_ram[0xf2d6] &= 15; g_ram[0xf2db] &= 15;
    g_ram[0xf2de] &= 15; g_ram[0xf2e5] &= 31;
    AstCampaignSet(0xf3c8, AstCampaignGet(0xf3c8) & ~1);
    if (!ast_campaign.original && ast_campaign.week > 1 && !AstCampaignGet(0xf3c8)) {
      g_ram[0x1ffff] = 6; g_ram[0] = 0;
      AstCampaignSet(0xf4ff, 6); AstSaveSet(0x24ff, 6);
    }
    AstCampaignSet(0xf404, 0); AstCampaignSet(0xf366, 0);
    unsigned v = (AstCampaignGet(0xf0d6) & 0xfff) | 0xf000;
    AstCampaignSet(0xf0d6, v); AstSaveSet(0x20d6, v);
    AstCampaignSet(0xf420, 0); g_ram[0xf3ce] = 0;
    g_ram[0xf36f] = g_ram[0xf36e];
  }
  memcpy(s + 0x2416, keep, sizeof(keep));
}

bool ZeldaAstOriginalCampaign(void) { return ast_campaign.configured && ast_campaign.original; }

bool ZeldaAstAddEpisodeScore(uint16 award) {
  return ZeldaAstOriginalCampaign() && AstBroadcast_AddEpisodeScore(g_ram, &ast_campaign.score_tables, award);
}

bool ZeldaAstAwardItemScore(unsigned item) {
  return ZeldaAstOriginalCampaign() && AstBroadcast_AwardItemScore(g_ram, &ast_campaign.score_tables, item);
}
unsigned ZeldaAstRestoredCampaignWeek(void) {
  return ast_campaign.configured && !ast_campaign.original ? ast_campaign.week : 0;
}

uint8 ZeldaDecodeMainModule(uint8 wire, bool original) {
  if (!original) return wire < 28 ? wire : 0xff;
  if (wire == 0) return 0;
  return wire <= 0x14 && wire != 0x10 ? wire + 4 : 0xff;
}

uint8 ZeldaEncodeMainModule(uint8 canonical, bool original) {
  if (!original) return canonical < 28 ? canonical : 0xff;
  if (canonical == 0) return 0;
  return canonical >= 5 && canonical <= 24 && canonical != 20 ? canonical - 4 : 0xff;
}

uint8 ZeldaGetMainModule(void) {
  return ZeldaDecodeMainModule(main_module_index, ZeldaAstOriginalCampaign());
}

void ZeldaSetMainModule(uint8 canonical) {
  uint8 wire = ZeldaEncodeMainModule(canonical, ZeldaAstOriginalCampaign());
  if (wire == 0xff) abort();
  main_module_index = wire;
}

void ZeldaSetSavedMainModule(uint8 canonical) {
  uint8 wire = ZeldaEncodeMainModule(canonical, ZeldaAstOriginalCampaign());
  if (wire == 0xff) abort();
  saved_module_for_menu = wire;
}


// Original broadcast continuation, including its three helper calls.
// No reference state copy.
// The restoration retains this code but jumps into its added menu instead.
bool ZeldaAstFinalizeInitialState(void) {
  if (!ast_campaign.start_ready || !g_zenv.ast_mode || ast_campaign.start_debug || g_zenv.sram_size != 0x4000) return false;
  unsigned identity = AstSaveGet(0x2416);
  unsigned avatar = g_zenv.sram[0x1c];
  if (identity < 1 || identity > 7 || avatar > 1) return false;
  unsigned episode = (ast_campaign.start_week - 1) * 2;
  unsigned index = ast_campaign.start_week - 1;
  AstSaveSet(0x240e, episode);
  AstCampaignSet(0xf40e, episode);
  for (unsigned off = 0x23db; off <= 0x23e1; off += 2) {
    AstSaveSet(off, 0x010a);
    AstCampaignSet(off + 0xd000, 0x010a);
  }
  g_zenv.sram[0x23c7] = g_ram[0xf3c7] = 2;
  AstSaveSet(0x23e3, ast_campaign.start_signature);
  AstCampaignSet(0xf3e3, ast_campaign.start_signature);
  for (unsigned i = 0; i < 3; i++) {
    static const unsigned src[] = {0x1fff0, 0x1fff2, 0x1fff9};
    uint16 v = AstCampaignGet(src[i]);
    AstSaveSet(0x2410 + i * 2, v);
    AstCampaignSet(0xf410 + i * 2, v);
  }
  // The original stores a single word at X=$000f, not a buffer clear loop.
  for (unsigned off = 0x1abf; off <= 0x1aff; off += 0x10) AstCampaignSet(off, 0);
  AstCampaignSet(0xc00d, 7); AstCampaignSet(0xc013, 7);
  AstCampaignSet(0xc00f, 0); AstCampaignSet(0xc015, 0);
  AstCampaignSet(0x219, 0x6040); AstCampaignSet(0x21d, 0x4841);
  AstCampaignSet(0x21f, 0x007f); AstCampaignSet(0x221, 0xffff);
  AstCampaignSet(0x2b2, episode);
  AstCampaignSet(0xf416, identity);
  unsigned off = 0x2418 + index * 2;
  uint16 bits = AstSaveGet(off) | ast_campaign.start_identity_masks[identity - 1];
  AstCampaignSet(off + 0xd000, bits);
  AstSaveSet(0x2e18 + index * 2, bits);
  AstCampaignSet(0xf404, AstCampaignGet(0xf404) & ~1);
  AstCampaignSet(0x4db, 0);
  g_ram[0x204] = 0x80;
  if (g_ram[0xf422]) g_ram[0xf359] = g_ram[0xf422];
  g_ram[0xf349] = g_ram[0xf422] = 0;
  // The original continuation emits an AST wire ID even when tested with
  // restored-ROM configuration data.
  g_ram[0x4aa] = 1; main_module_index = ZeldaEncodeMainModule(5, true); submodule_index = 0;
  static const unsigned clear[] = {0x10e, 0x710, 0xab2, 0x1e70, 0x2b9, 0x1e88, 0x1e8a};
  for (unsigned i = 0; i < sizeof(clear) / sizeof(clear[0]); i++) g_ram[clear[i]] = 0;
  // The original reads avatar selection from $10:501c; use the equivalent
  // persistent offset, not a read of the missing broadcast hardware.
  g_ram[0x1e7e] = ast_campaign.start_avatar[avatar];
  if (episode) {
    for (unsigned i = 0; i < 4; i++)
      if (g_ram[0xf35c + i] == 8) g_ram[0xf35c + i] = 2;
  }
  ZeldaAstCommitWorkingSave();
  // The first two episodes initialize a stage from minute thresholds.
  if (index < 2) {
    unsigned minute = g_ram[0x1ffff];
    if (minute >= ast_campaign.start_thresholds[0][index]) {
      if (minute < ast_campaign.start_thresholds[1][index]) g_ram[0x4db] = 1;
      else if (minute < ast_campaign.start_thresholds[2][index]) g_ram[0x4db] = 2;
      else if (minute < ast_campaign.start_thresholds[3][index]) g_ram[0x4db] = 1;
    }
  }
  return true;
}

// Restoration-only save presentation. Native PPU writes, not a reference copy.
static void AstSaveScreenUpload(unsigned word, const uint8 *data, unsigned size) {
  zelda_ppu_write_word(VMADDL, word);
  for (unsigned i = 0; i < size; i += 2) {
    zelda_ppu_write(VMDATAL, data[i]);
    zelda_ppu_write(VMDATAH, data[i + 1]);
  }
}
static void AstPrepareRestoredMode1Screen(void) {
  zelda_ppu_write(INIDISP, 0x80);
  zelda_ppu_write(BGMODE, 1);
  zelda_ppu_write(BG1SC, 0);
  zelda_ppu_write(BG2SC, 8);
  zelda_ppu_write(BG12NBA, 0x21);
  zelda_ppu_write(TM, 1);
  zelda_ppu_write(TS, 0);
  for (unsigned reg = BG1HOFS; reg < 0x2114; ++reg) {
    zelda_ppu_write(reg, 0); zelda_ppu_write(reg, 0);
  }
  zelda_ppu_write(VMAIN, 0x80);
  zelda_ppu_write(CGADD, 0x80);
  zelda_ppu_write(BG1VOFS, 0); zelda_ppu_write(BG1VOFS, 0);
}
// $A8:8000-$A8:8138: first restored logo, in logical poll steps.
// No native game frame/NMI or clock runs while the original is polling
// with NMI disabled. The following $C1:F000 presentation is not ported.
bool ZeldaAstStepRestoredLogo(void) {
  if (!ast_campaign.configured || ast_campaign.original || !g_zenv.ast_mode ||
      !g_zenv.ast_intro_presentation_pending || g_zenv.ast_intro_save_pending ||
      ast_campaign.logo_steps >= 194) return false;
  if (ast_campaign.logo_steps == 0) {
    AstPrepareRestoredMode1Screen();
    AstSaveScreenUpload(0x1000, ast_campaign.logo_tiles, sizeof(ast_campaign.logo_tiles));
    AstSaveScreenUpload(0, ast_campaign.logo_map, sizeof(ast_campaign.logo_map));
    zelda_ppu_write(CGADD, 0);
    for (unsigned i = 0; i < sizeof(ast_campaign.logo_palette); ++i)
      zelda_ppu_write(CGDATA, ast_campaign.logo_palette[i]);
  } else if (ast_campaign.logo_steps == 1) {
    zelda_ppu_write(INIDISP, 15);
  }
  // Each remaining call represents one completed beam-poll pair. No
  // claim of physical display timing; the host must schedule these ticks.
  ++ast_campaign.logo_steps;
  return true;
}
// The first two restoration Mode 3 pages share the same native renderer
// setup. The host must separately complete any required common SPC transfer.
static bool AstRestoredTitleActive(void) {
  return ZeldaAstRestoredCampaignWeek() && g_zenv.ast_mode &&
      g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending &&
      ast_campaign.logo_steps == 194;
}
bool ZeldaAstStepRestoredTitleGraphics(void) {
  if (!AstRestoredTitleActive()) return false;
  if (ast_campaign.title_state.phase == kAstTitle_NextPage) {
    if (ast_campaign.title_page != 0 || ast_campaign.title_steps != 3) return false;
    ast_campaign.title_page = 1;
    ast_campaign.title_steps = 0;
    ast_campaign.title_state = (AstRestoredTitlePage){0};
  }
  if (ast_campaign.title_state.phase != kAstTitle_Unstarted || ast_campaign.title_steps >= 3) return false;
  unsigned page = ast_campaign.title_page;
  switch (ast_campaign.title_steps++) {
  case 0:
    AstRestoredTitleSetup(g_zenv.ppu);
    break;
  case 1:
    AstRestoredTitleMapPalette(g_zenv.ppu, ast_campaign.title_map[page], ast_campaign.title_palette[page]);
    break;
  case 2:
    AstRestoredTitleUpload(g_zenv.ppu, 0x1000, ast_campaign.title_tiles[page], sizeof(ast_campaign.title_tiles[page]));
    break;
  }
  return true;
}
bool ZeldaAstBeginRestoredTitleRevealAfterAudio(void) {
  if (!AstRestoredTitleActive() || ast_campaign.title_steps != 3) return false;
  return AstRestoredTitleBeginReveal(&ast_campaign.title_state, g_zenv.ppu,
      ast_campaign.title_overlay[ast_campaign.title_page], sizeof(ast_campaign.title_overlay[0]));
}
bool ZeldaAstStepRestoredTitlePoll(uint16 inputs) {
  if (!AstRestoredTitleActive()) return false;
  return AstRestoredTitleStep(&ast_campaign.title_state, g_zenv.ppu, inputs, g_ram + 0x1fff0);
}
bool ZeldaAstFinishRestoredTitleReloadAfterAudio(void) {
  if (!AstRestoredTitleActive()) return false;
  return AstRestoredTitleFinishReload(&ast_campaign.title_state, g_ram + 0x1fff0);
}
AstRestoredTitlePage ZeldaAstGetRestoredTitleState(void) {
  return ast_campaign.title_state;
}
static unsigned AstSaveScreenDigit(unsigned value) {
  value &= 255;
  AstCampaignSet(0, value % 10); // assembly temporary, not gameplay state
  AstCampaignSet(0x4d1, (value % 10) * 2);
  AstCampaignSet(0x4cf, (value / 10) * 2);
  return (value / 10 * 16) | (value % 10);
}
static unsigned AstSaveScreenScore(unsigned off) {
  unsigned sum = 0, carry = 0;
  for (int i = 6; i >= 0; i -= 2) {
    unsigned next = sum + AstSaveGet(off + i) + carry;
    sum = next & 0xffff; carry = next >> 16;
  }
  return sum & 255;
}
void ZeldaAstPrepareSavePresentation(void) {
  if (!ast_campaign.configured || ast_campaign.original || !g_zenv.ast_intro_save_pending) abort();
  AstPrepareRestoredMode1Screen();
  AstSaveScreenUpload(0x1000, ast_campaign.save_screen_tiles, sizeof(ast_campaign.save_screen_tiles));
  AstSaveScreenUpload(0, ast_campaign.save_screen_map, sizeof(ast_campaign.save_screen_map));
  zelda_ppu_write_word(VMADDL, 0x3000);
  // This restored code has a disabled DMA and reads an unmapped $30:60xx
  // range instead. Current LoROM reference returns the address-bank open bus.
  // Scope this to the restoration profile; do not infer original AST graphics.
  AstCampaignSet(0xd2, 0x30);
  AstCampaignSet(0xd0, g_ram[0x1ffe0] == 0 ? 0x6000 : g_ram[0x1ffe0] == 1 ? 0x6500 : 0x6a00);
  for (unsigned i = 0; i < 128; i++) g_ram[0xe312 + i * 2] = 0x30;
  unsigned v = g_ram[0x1ffe1];
  g_ram[0xe328] = (v >> 4) + 4 + ((v >> 3) & 1);
  g_ram[0xe32a] = (v & 15) + 4;
  g_ram[0xe324] = 15;
  AstCampaignSet(0x1ffb8, AstSaveScreenDigit(g_ram[0x1ffff]));
  AstSaveSet(0x24f8, AstSaveScreenDigit(AstSaveScreenScore(0x23e5)));
  g_zenv.sram[0x24fe] = g_ram[0xf4fe] = ast_campaign.week;
  if (g_zenv.sram[0x29fa] == 1 && !g_zenv.sram[0x236e]) {
    g_zenv.sram[0x24fa] = 1;
    g_zenv.sram[0x201c] = g_zenv.sram[0x251c];
    if (g_zenv.sram[0x201c] == 1) g_ram[0x1ffc0] = 1;
    g_zenv.sram[0x236e] = g_zenv.sram[0x286e];
    // Week 4 restoration clears field $F349 and remaps $F35A value 3 to 2.
    if (ast_campaign.week == 4) {
      g_ram[0xf349] = g_zenv.sram[0x2849] = 0;
      if (g_zenv.sram[0x285a] == 3) g_ram[0xf35a] = g_zenv.sram[0x285a] = 2;
    }
    AstSaveSet(0x24f8, AstSaveScreenDigit(AstSaveScreenScore(0x28e5)));
  }
  zelda_ppu_write(CGADD, 0);
  for (unsigned i = 0; i < sizeof(ast_campaign.save_screen_palette); i++)
    zelda_ppu_write(CGDATA, ast_campaign.save_screen_palette[i]);
  ast_campaign.save_fade_steps = 0;
  // Stop at the first display/beam poll. No NMI, clock tick or state reseed.
}

// $A4:8371-$A4:8398: restoration save-screen fade, before menu polls.
bool ZeldaAstStepRestoredSaveFade(void) {
  if (!ast_campaign.configured || ast_campaign.original || !g_zenv.ast_mode ||
      !g_zenv.ast_intro_save_pending || g_zenv.ast_intro_presentation_pending ||
      ast_campaign.save_fade_steps >= 16) return false;
  unsigned brightness = ast_campaign.save_fade_steps++;
  if (brightness == 0) zelda_apu_write(APUI00, 0x0b);
  zelda_ppu_write(INIDISP, brightness);
  return true;
}

const uint8 *ZeldaAstGlyphRecord(unsigned glyph) {
  if (!ast_campaign.configured || glyph >= 512 ||
      WORD(g_ram[0x15b00 + glyph * 2]) != ast_campaign.glyph_index[glyph])
    Die("AST glyph index unavailable");
  return ast_campaign.packed_tiles[glyph];
}

void ZeldaAstBuildGlyphIndex(void) {
  if (!ast_campaign.configured) abort();
  for (unsigned i = 0; i < 513; i++)
    AstCampaignSet(0x15b00 + i * 2, ast_campaign.glyph_index[i]);
}

// AST's original sparse two-tile graphics decoder ($8E:A06A).
// It prepares WRAM tiles in the layout consumed by the existing NMI/graphics paths.
void ZeldaAstBuildIntroTiles(void) {
  if (!ast_campaign.configured) abort();
  AstCampaignSet(0x1cd9, 0);
  for (unsigned i = 0; i < 512; i++) {
    unsigned x = (i / 16) * 32 + i % 16;
    const uint8 *record = ast_campaign.packed_tiles[i];
    uint8 *scratch = g_ram + 0x10000;
    memset(scratch, 0, 64);
    for (unsigned half = 0; half < 2; half++) {
      const uint8 *src = record + half * 22;
      uint8 *dst = scratch + half * 32;
      memcpy(dst, src, 16);
      for (unsigned j = 0; j < 6; j++) {
        unsigned v = src[21 - j];
        for (int k = 14 + (1 - j % 2); k >= 0; k -= 2, v >>= 1)
          dst[16 + k] = (dst[16 + k] >> 1) | ((v & 1) << 7);
      }
      for (unsigned k = 0; k < 16; k++)
        dst[k] = (dst[k] << 1) | (dst[16 + k] >> 7);
    }
    if (i == 0xcc) memset(scratch, 0, 64);
    memcpy(g_ram + 0x2000 + x * 16, scratch, 16);
    memcpy(g_ram + 0x2100 + x * 16, scratch + 32, 16);
    AstCampaignSet(0x11200, (uint16)((i << 8) | (i >> 8)));
    memset(g_ram + 0xbfc0, 0, 50);
    memcpy(g_ram + 0xbfc0, record, 44);
  }
  if (ZeldaAstOriginalCampaign()) {
    // $8E:A1A2 leaves its final two source pointers, while the sparse
    // mask expansion and plane-unpacking loop consume the mask/count.
    WORD(g_ram[0]) = 0;
    WORD(g_ram[2]) = 0x7f;
    WORD(g_ram[3]) = 0x20;
    WORD(g_ram[5]) = 0x7f;
    memset(g_ram + 9, 0, 5);
    WORD(g_ram[0xe]) = 0xff;
  }
}

static void AstCampaignPreFrame(void) {
  unsigned h = g_ram[0x1fff9], m = g_ram[0x1ffff];
  unsigned bcd = (m / 10) * 16 + m % 10;
  if (!ast_campaign.configured) abort();
  AstBroadcastIo receiver = AstCampaignRadioIo();
  AstEventContext event = {&ast_campaign.event_tables, g_zenv.sram, g_zenv.sram_size,
                           ast_campaign.original ? &receiver : NULL};
  AstCampaignSet(0x4cb, h / 10 * 2);
  AstCampaignSet(0x4cd, h % 10 * 2);
  AstCampaignSet(0x4cf, m / 10 * 2);
  AstCampaignSet(0x4d1, m % 10 * 2);
  AstCampaignSet(0x4d3, bcd);
  if (AstCampaignGet(0x4d5) != bcd) {
    unsigned e = AstCampaignGet(0x2b2);
    if ((e & 1) || e > 6 || m >= 60) abort();
    unsigned mask = ast_campaign.masks[e / 2][m];
    AstCampaignSet(0x4d5, bcd);
    AstCampaignSet(0x19ea, 48);
    AstCampaignSet(0x4d9, ast_campaign.delays[e / 2][m]);
    if (ast_campaign.original) {
      if (!AstBroadcast_ActivateEvents(g_ram, mask, ast_campaign.delays[e / 2][m],
                                       AstBroadcast_NativeEvent, &event)) abort();
    } else {
      // Keep the previously bounded restoration path unchanged.
      for (int slot = 30; slot >= 0; slot -= 2, mask >>= 1) {
        if (mask & 1) {
          if (!AstCampaignGet(0x1e40 + slot)) abort();
        } else if (!AstCampaignGet(0x1e20 + slot)) {
          AstCampaignSet(0x1e00 + slot, 0);
          AstCampaignSet(0x1e20 + slot, 0);
          AstCampaignSet(0x1e40 + slot, 0);
        }
      }
      AstCampaignSet(0x4d7, 0);
    }
    sound_effect_1 = 6;
  }
  if (ast_campaign.original) {
    if (!AstBroadcast_UpdateEvents(g_ram, AstBroadcast_NativeEvent, &event)) abort();
  } else {
    for (unsigned slot = 0; slot < 32; slot += 2)
      if (AstCampaignGet(0x1e40 + slot)) abort();
  }
  unsigned t = AstCampaignGet(0x2b6);
  if (t) AstCampaignSet(0x2b6, t - 1);
  t = (uint16)(AstCampaignGet(0x19ea) + 1);
  if (t >= 48) {
    t = 0;
    AstCampaignSet(0x19ec, (AstCampaignGet(0x19ec) + 1) & 1);
  }
  AstCampaignSet(0x19ea, t);
  if (ast_campaign.original) {
    AstBroadcast_TickTemporaryPowers();
  } else {
    for (unsigned off = 0x1e72; off <= 0x1e74; off += 2) {
      t = AstCampaignGet(off);
      if (t) AstCampaignSet(off, t - 1);
      if (AstCampaignGet(off) == 1) abort(); // restoration expiry not verified
    }
  }
}

bool ZeldaAstAttachBroadcastReplay(AstBroadcastReplay *replay) {
  if (replay && (!ZeldaAstOriginalCampaign() || !replay->data ||
                 replay->episode != ast_campaign.week || replay->polls)) return false;
  if (!replay && ast_broadcast_replay) ast_offline_radio = ast_broadcast_replay->radio_control;
  if (replay) replay->radio_control = ast_offline_radio;
  ast_broadcast_replay = replay;
  return true;
}

void ZeldaAstClockTick(void) {
  if (ast_campaign.original) {
    if (ast_broadcast_replay) AstBroadcastReplay_Poll(ast_broadcast_replay, g_ram);
    else AstBroadcast_PollClock(g_ram, NULL);
    return;
  }
  // Restored standalone reference reports no broadcast packet. This is
  // the ordinary countdown tail of $80:F836 and $B8:8180, not BS-X I/O.
  uint16 ticks = AstCampaignGet(0x1fffa) - 1;
  if (!ticks) abort(); // rollover, autosave and end-of-week hooks not yet integrated
  AstCampaignSet(0x1fffa, ticks);
  if (!ast_campaign.original && ticks <= 3600 && ticks % 300 == 0 && g_ram[0xf4fa] == 1)
    abort(); // restoration timed overlay hook, not yet implemented
}

bool ZeldaAstEpisodeCompleted(void) {
  return ZeldaAstOriginalCampaign() && ast_campaign.episode_completed;
}

// The terminal program disables hardware before committing SRAM. Native
// NMI dispatch stops via the completion latch; there is no BS-X BIOS call.
static void AstEndingShutdownWrite(void *context, uint16_t address, uint8_t value) {
  (void)context;
  switch (address) {
  case NMITIMEN: assert(value == 0); break;
  case INIDISP: zelda_ppu_write(address, value); break;
  case HDMAEN: dma_startDma(g_zenv.dma, value, true); break;
  case MDMAEN: dma_startDma(g_zenv.dma, value, false); break;
  default: abort();
  }
}

static void ZeldaPrepareGameLoop() {
  if (g_zenv.ast_mode) AstCampaignPreFrame();
  frame_counter++;
  ClearOamBuffer();
}

static void ZeldaFinishGameLoop(void) {
  if (g_zenv.ast_intro_presentation_pending || g_zenv.ast_intro_save_pending) return;
  NMI_PrepareSprites();
  nmi_boolean = 0;
}

static void ZeldaRunGameLoop() {
  ZeldaPrepareGameLoop();
  if (ZeldaAstOriginalCampaign() && main_module_index == 0x17) {
    // This is the original wire module, not ALTTP's canonical ending.
    const AstBroadcastIo shutdown = {NULL, NULL, AstEndingShutdownWrite};
    AstBroadcastIo receiver = AstCampaignRadioIo();
    const AstBroadcastIo *io = submodule_index == 0x24 ? &shutdown : &receiver;
    AstEndingFrameResult result = ZeldaAstEndingAdvance(&ast_campaign.ending_tables,
        &ast_campaign.ending_messages, &ast_campaign.ending_poses, io);
    if (result == kAstEndingFrameUnsupported) abort();
    if (result == kAstEndingFrameComplete) {
      ast_campaign.episode_completed = true;
      return;
    }
  } else {
    Module_MainRouting();
  }
  ZeldaFinishGameLoop();
}

void ZeldaAstBootRunFirstMain(void) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index || submodule_index || subsubmodule_index) abort();
  ZeldaRunGameLoop();
}

void ZeldaAstBootRunSecondMain(void) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index || submodule_index != 1 || subsubmodule_index != 1) abort();
  ZeldaRunGameLoop();
}

void ZeldaAstBootRunThirdMain(void) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index || submodule_index != 1 || subsubmodule_index != 2) abort();
  ZeldaRunGameLoop();
}

void ZeldaAstBootRunGraphicsMain(unsigned step) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index || submodule_index != 1 || subsubmodule_index != step || step < 3 || step > 5) abort();
  ZeldaRunGameLoop();
}

void ZeldaAstBootRunSaveMain(void) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index || submodule_index != 2 || subsubmodule_index != 6) abort();
  ZeldaRunGameLoop();
}

void ZeldaAstBootRunWorldMainPrefix(uint8 *previous, bool *temporary) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index != 1 || submodule_index || subsubmodule_index != 6) abort();
  ZeldaPrepareGameLoop();
  AstWorldLoadRoute route = ZeldaAstWorldLoadBeforeAudio(previous);
  if (route == kAstWorldLoad_Overworld) abort();
  *temporary = route == kAstWorldLoad_DungeonTemporaryEntrance;
}

void ZeldaAstBootFinishWorldMain(uint8 previous, bool temporary) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || main_module_index != 3 || submodule_index != 15 || subsubmodule_index) abort();
  ZeldaAstLoadDungeonSpcIfNeeded();
  ZeldaAstWorldLoadAfterAudio(previous, temporary);
  ZeldaFinishGameLoop();
}

void ZeldaAstBootRunOpeningMain(void) {
  if (!ZeldaAstOriginalCampaign() || !nmi_boolean || g_zenv.ast_reference_seeded) abort();
  ZeldaRunGameLoop();
}

static void ZeldaInitializeForGame(bool ast) {
  size_t sram_size = ast ? 0x4000 : 0x2000;
  ast_campaign.configured = false;
  ast_campaign.episode_completed = false;
  g_zenv.ast_mode = ast;
  g_zenv.ast_reference_seeded = false;
  g_zenv.ast_intro_presentation_pending = false;
  g_zenv.ast_intro_save_pending = false;
  g_zenv.dma = dma_init(NULL);
  g_zenv.ppu = ppu_init();
  g_zenv.ppu->renderBuffer = NULL;
  g_zenv.ppu->renderPitch = 0;
  g_zenv.ppu->renderFlags = 0;
  g_zenv.ram = g_ram;
  g_zenv.sram = (uint8*)calloc(sram_size, 1);
  if (!g_zenv.sram) abort();
  g_zenv.sram_size = sram_size;
  g_zenv.vram = g_zenv.ppu->vram;
  g_zenv.player = SpcPlayer_Create();
  SpcPlayer_Initialize(g_zenv.player);
  dma_reset(g_zenv.dma);
  ppu_reset(g_zenv.ppu);
}

void ZeldaInitialize() { ZeldaInitializeForGame(false); }
void ZeldaInitializeAst() { ZeldaInitializeForGame(true); }

static void ZeldaRunPolyLoop() {
  if (intro_did_run_step && !nmi_flag_update_polyhedral) {
    Poly_RunFrame();
    intro_did_run_step = 0;
    nmi_flag_update_polyhedral = 0xff;
  }
}

void ZeldaRunFrameInternal(uint16 input, int run_what) {
  if (ZeldaAstEpisodeCompleted()) return;
  if (g_zenv.ast_mode) {
    // Native AST reset has not been ported yet. Never run ALTTP reset over
    // a reference-seeded AST state (animated_tile_data_src can be zero).
    if (!g_zenv.ast_reference_seeded || g_zenv.ast_intro_presentation_pending || g_zenv.ast_intro_save_pending) abort();
  } else if (animated_tile_data_src == 0) {
    ZeldaInitializationCode();
  }

  if (run_what & 2)
    ZeldaRunPolyLoop();
  if (run_what & 1)
    ZeldaRunGameLoop();
  if (!ZeldaAstEpisodeCompleted() && !g_zenv.ast_intro_presentation_pending && !g_zenv.ast_intro_save_pending) Interrupt_NMI(input);
}


static int IncrementCrystalCountdown(uint8 *a, int v) {
  int t = *a + v;
  *a = t;
  return t >> 8;
}

int frame_ctr_dbg;
static uint8 *g_emu_memory_ptr;
static ZeldaRunFrameFunc *g_emu_runframe;
static ZeldaSyncAllFunc *g_emu_syncall;

void ZeldaSetupEmuCallbacks(uint8 *emu_ram, ZeldaRunFrameFunc *func, ZeldaSyncAllFunc *sync_all) {
  g_emu_memory_ptr = emu_ram;
  g_emu_runframe = func;
  g_emu_syncall = sync_all;
}

static void EmuSynchronizeWholeState() {
  if (g_emu_syncall)
    g_emu_syncall();
}

// |ptr| must be a pointer into g_ram, will synchronize the RAM memory with the
// emulator.
static void EmuSyncMemoryRegion(void *ptr, size_t n) {
  uint8 *data = (uint8 *)ptr;
  assert(data >= g_ram && data < g_ram + 0x20000);
  if (g_emu_memory_ptr)
    memcpy(g_emu_memory_ptr + (data - g_ram), data, n);
}

static void Startup_InitializeMemory() {  // 8087c0
  memset(g_ram + 0x0, 0, 0x2000);
  main_palette_buffer[0] = 0;
  srm_var1 = 0;
  uint8 *sram = g_zenv.sram;
  if (WORD(sram[0x3e5]) != 0x55aa)
    WORD(sram[0x3e5]) = 0;
  if (WORD(sram[0x8e5]) != 0x55aa)
    WORD(sram[0x8e5]) = 0;
  if (WORD(sram[0xde5]) != 0x55aa)
    WORD(sram[0xde5]) = 0;
  INIDISP_copy = 0x80;
  flag_update_cgram_in_nmi++;
}

void ByteArray_AppendVl(ByteArray *arr, uint32 v) {
  for (; v >= 255; v -= 255)
    ByteArray_AppendByte(arr, 255);
  ByteArray_AppendByte(arr, v);
}

void saveFunc(void *ctx_in, void *data, size_t data_size) {
  ByteArray_AppendData((ByteArray *)ctx_in, data, data_size);
}

typedef struct LoadFuncState {
  uint8 *p, *pend;
} LoadFuncState;

void loadFunc(void *ctx, void *data, size_t data_size) {
  LoadFuncState *st = (LoadFuncState *)ctx;
  assert(st->pend - st->p >= data_size);
  memcpy(data, st->p, data_size);
  st->p += data_size;
}

static void InternalSaveLoad(SaveLoadFunc *func, void *ctx) {
  // Do not emit an ALTTP snapshot with a truncated AST campaign save.
  if (g_zenv.sram_size != 0x2000) abort();
  uint8 junk[58] = { 0 };
  func(ctx, junk, 27);
  func(ctx, g_zenv.player->ram, 0x10000);  // apu ram
  func(ctx, junk, 40); // junk
  dsp_saveload(g_zenv.player->dsp, func, ctx); // 3024 bytes of dsp
  func(ctx, junk, 15); // spc junk
  dma_saveload(g_zenv.dma, func, ctx); // 192 bytes of dma state
  ppu_saveload(g_zenv.ppu, func, ctx); // 66619 + 512 + 174
  func(ctx, g_zenv.sram, 0x2000);  // 8192 bytes of sram
  func(ctx, junk, 58); // snes junk
  func(ctx, g_zenv.ram, 0x20000);  // 0x20000 bytes of ram
  func(ctx, junk, 4); // snes junk
}

void ZeldaReset(bool preserve_sram) {
  ast_broadcast_replay = NULL;
  ast_offline_radio = 0;
  frame_ctr_dbg = 0;
  ast_campaign.episode_completed = false;
  g_zenv.ast_reference_seeded = false;
  dma_reset(g_zenv.dma);
  ppu_reset(g_zenv.ppu);
  memset(g_zenv.ram, 0, 0x20000);
  if (!preserve_sram)
    memset(g_zenv.sram, 0, g_zenv.sram_size);
  ZeldaApuLock();
  ZeldaRestoreMusicAfterLoad_Locked(true);
  ZeldaApuUnlock();
  EmuSynchronizeWholeState();

}

static void LoadSnesState(SaveLoadFunc *func, void *ctx) {
  // Do the actual loading
  ZeldaApuLock();
  InternalSaveLoad(func, ctx);
  memcpy(g_zenv.ram + 0x1DBA0, g_zenv.ram + 0x1b00, 224 * 2); // hdma table was moved

  ZeldaRestoreMusicAfterLoad_Locked(false);
  ZeldaApuUnlock();
  EmuSynchronizeWholeState();
}

static void SaveSnesState(SaveLoadFunc *func, void *ctx) {
  memcpy(g_zenv.ram + 0x1b00, g_zenv.ram + 0x1DBA0, 224 * 2); // hdma table was moved
  ZeldaApuLock();
  ZeldaSaveMusicStateToRam_Locked();
  InternalSaveLoad(func, ctx);
  ZeldaApuUnlock();
}

typedef struct StateRecorder {
  uint16 last_inputs;
  uint32 frames_since_last;
  uint32 total_frames;

  // For replay
  uint32 replay_pos, replay_pos_last_complete;
  uint32 replay_frame_counter;
  uint32 replay_next_cmd_at;
  uint8 replay_cmd;
  bool replay_mode;

  ByteArray log;
  ByteArray base_snapshot;
} StateRecorder;

static StateRecorder state_recorder;

void StateRecorder_Init(StateRecorder *sr) {
  memset(sr, 0, sizeof(*sr));
}

void StateRecorder_RecordCmd(StateRecorder *sr, uint8 cmd) {
  int frames = sr->frames_since_last;
  sr->frames_since_last = 0;
  int x = (cmd < 0xc0) ? 0xf : 0x1;
  ByteArray_AppendByte(&sr->log, cmd | (frames < x ? frames : x));
  if (frames >= x)
    ByteArray_AppendVl(&sr->log, frames - x);
}

void StateRecorder_Record(StateRecorder *sr, uint16 inputs) {
  uint16 diff = inputs ^ sr->last_inputs;
  if (diff != 0) {
    sr->last_inputs = inputs;
    //    printf("0x%.4x %d: ", diff, sr->frames_since_last);
    //    size_t lb = sr->log.size;
    for (int i = 0; i < 12; i++) {
      if ((diff >> i) & 1)
        StateRecorder_RecordCmd(sr, i << 4);
    }
    //    while (lb < sr->log.size)
    //      printf("%.2x ", sr->log.data[lb++]);
    //    printf("\n");
  }
  sr->frames_since_last++;
  sr->total_frames++;
}

void StateRecorder_RecordPatchByte(StateRecorder *sr, uint32 addr, const uint8 *value, int num) {
  assert(addr < 0x20000);

  //  printf("%d: PatchByte(0x%x, 0x%x. %d): ", sr->frames_since_last, addr, *value, num);
  //  size_t lb = sr->log.size;
  int lq = (num - 1) <= 3 ? (num - 1) : 3;
  StateRecorder_RecordCmd(sr, 0xc0 | (addr & 0x10000 ? 2 : 0) | lq << 2);
  if (lq == 3)
    ByteArray_AppendVl(&sr->log, num - 1 - 3);
  ByteArray_AppendByte(&sr->log, addr >> 8);
  ByteArray_AppendByte(&sr->log, addr);
  for (int i = 0; i < num; i++)
    ByteArray_AppendByte(&sr->log, value[i]);
  //  while (lb < sr->log.size)
  //    printf("%.2x ", sr->log.data[lb++]);
  //  printf("\n");
}

void ReadFromFile(FILE *f, void *data, size_t n) {
  if (fread(data, 1, n, f) != n)
    Die("fread failed\n");
}

void StateRecorder_Load(StateRecorder *sr, FILE *f, bool replay_mode) {
  // todo: fix robustness on invalid data.
  uint32 hdr[8] = { 0 };
  ReadFromFile(f, hdr, sizeof(hdr));

  assert(hdr[0] == 1);

  sr->total_frames = hdr[1];
  ByteArray_Resize(&sr->log, hdr[2]);
  ReadFromFile(f, sr->log.data, sr->log.size);
  sr->last_inputs = hdr[3];
  sr->frames_since_last = hdr[4];

  ByteArray_Resize(&sr->base_snapshot, (hdr[5] & 1) ? hdr[6] : 0);
  ReadFromFile(f, sr->base_snapshot.data, sr->base_snapshot.size);

  sr->replay_next_cmd_at = 0;

  sr->replay_mode = replay_mode;
  if (replay_mode) {
    sr->frames_since_last = 0;
    sr->last_inputs = 0;
    sr->replay_pos = sr->replay_pos_last_complete = 0;
    sr->replay_frame_counter = 0;
    // Load snapshot from |base_snapshot_|, or reset if empty.

    if (sr->base_snapshot.size) {
      LoadFuncState state = { sr->base_snapshot.data, sr->base_snapshot.data + sr->base_snapshot.size };
      LoadSnesState(&loadFunc, &state);
      assert(state.p == state.pend);
    } else {
      ZeldaReset(false);
    }
  } else {
    // Resume replay from the saved position?
    sr->replay_pos = sr->replay_pos_last_complete = hdr[5] >> 1;
    sr->replay_frame_counter = hdr[7];
    sr->replay_mode = (sr->replay_frame_counter != 0);

    ByteArray arr = { 0 };
    ByteArray_Resize(&arr, hdr[6]);
    ReadFromFile(f, arr.data, arr.size);
    LoadFuncState state = { arr.data, arr.data + arr.size };
    LoadSnesState(&loadFunc, &state);
    ByteArray_Destroy(&arr);
    assert(state.p == state.pend);
  }
}

void StateRecorder_Save(StateRecorder *sr, FILE *f) {
  uint32 hdr[8] = { 0 };
  ByteArray arr = { 0 };
  SaveSnesState(&saveFunc, &arr);
  assert(sr->base_snapshot.size == 0 || sr->base_snapshot.size == arr.size);

  hdr[0] = 1;
  hdr[1] = sr->total_frames;
  hdr[2] = (uint32)sr->log.size;
  hdr[3] = sr->last_inputs;
  hdr[4] = sr->frames_since_last;
  hdr[5] = sr->base_snapshot.size ? 1 : 0;
  hdr[6] = (uint32)arr.size;
  // If saving while in replay mode, also need to persist
  // sr->replay_pos_last_complete and sr->replay_frame_counter
  // so the replaying can be resumed.
  if (sr->replay_mode) {
    hdr[5] |= sr->replay_pos_last_complete << 1;
    hdr[7] = sr->replay_frame_counter;
  }
  fwrite(hdr, 1, sizeof(hdr), f);
  fwrite(sr->log.data, 1, hdr[2], f);
  fwrite(sr->base_snapshot.data, 1, sr->base_snapshot.size, f);
  fwrite(arr.data, 1, arr.size, f);

  ByteArray_Destroy(&arr);
}

void StateRecorder_ClearKeyLog(StateRecorder *sr) {
  printf("Clearing key log!\n");
  sr->base_snapshot.size = 0;
  SaveSnesState(&saveFunc, &sr->base_snapshot);
  ByteArray old_log = sr->log;
  int old_frames_since_last = sr->frames_since_last;
  memset(&sr->log, 0, sizeof(sr->log));
  // If there are currently any active inputs, record them initially at timestamp 0.
  sr->frames_since_last = 0;
  if (sr->last_inputs) {
    for (int i = 0; i < 12; i++) {
      if ((sr->last_inputs >> i) & 1)
        StateRecorder_RecordCmd(sr, i << 4);
    }
  }
  if (sr->replay_mode) {
    // When clearing the key log while in replay mode, we want to keep
    // replaying but discarding all key history up until this point.
    if (sr->replay_next_cmd_at != 0xffffffff) {
      sr->replay_next_cmd_at -= old_frames_since_last;
      sr->frames_since_last = sr->replay_next_cmd_at;
      sr->replay_pos_last_complete = (uint32)sr->log.size;
      StateRecorder_RecordCmd(sr, sr->replay_cmd);
      int old_replay_pos = sr->replay_pos;
      sr->replay_pos = (uint32)sr->log.size;
      ByteArray_AppendData(&sr->log, old_log.data + old_replay_pos, old_log.size - old_replay_pos);
    }
    sr->total_frames -= sr->replay_frame_counter;
    sr->replay_frame_counter = 0;
  } else {
    sr->total_frames = 0;
  }
  ByteArray_Destroy(&old_log);
  sr->frames_since_last = 0;
}

uint16 StateRecorder_ReadNextReplayState(StateRecorder *sr) {
  assert(sr->replay_mode);
  while (sr->frames_since_last >= sr->replay_next_cmd_at) {
    int replay_pos = sr->replay_pos;
    if (replay_pos != sr->replay_pos_last_complete) {
      // Apply next command
      sr->frames_since_last = 0;
      if (sr->replay_cmd < 0xc0) {
        sr->last_inputs ^= 1 << (sr->replay_cmd >> 4);
      } else if (sr->replay_cmd < 0xd0) {
        if (g_zenv.ast_mode) abort(); // AST input-only matching, no RAM patches
        int nb = 1 + ((sr->replay_cmd >> 2) & 3);
        uint8 t;
        if (nb == 4) do {
          nb += t = sr->log.data[replay_pos++];
        } while (t == 255);
        uint32 addr = ((sr->replay_cmd >> 1) & 1) << 16;
        addr |= sr->log.data[replay_pos++] << 8;
        addr |= sr->log.data[replay_pos++];
        do {
          g_ram[addr & 0x1ffff] = sr->log.data[replay_pos++];
          EmuSyncMemoryRegion(&g_ram[addr & 0x1ffff], 1);
        } while (addr++, --nb);
      } else {
        assert(0);
      }
    }
    sr->replay_pos_last_complete = replay_pos;
    if (replay_pos >= sr->log.size) {
      sr->replay_pos = replay_pos;
      sr->replay_next_cmd_at = 0xffffffff;
      break;
    }
    // Read the next one
    uint8 cmd = sr->log.data[replay_pos++], t;
    int mask = (cmd < 0xc0) ? 0xf : 0x1;
    int frames = cmd & mask;
    if (frames == mask) do {
      frames += t = sr->log.data[replay_pos++];
    } while (t == 255);
    sr->replay_next_cmd_at = frames;
    sr->replay_cmd = cmd;
    sr->replay_pos = replay_pos;
  }
  sr->frames_since_last++;
  // Turn off replay mode after we reached the final frame position
  if (++sr->replay_frame_counter >= sr->total_frames) {
    sr->replay_mode = false;
  }
  return sr->last_inputs;
}

// AST reuses the upstream input-command stream, but its save-state format
// is not yet supported. These APIs never save/load/copy game memory.
void ZeldaAstResetInputRecording(void) {
  ByteArray_Destroy(&state_recorder.log);
  ByteArray_Destroy(&state_recorder.base_snapshot);
  StateRecorder_Init(&state_recorder);
}

bool ZeldaAstGetInputRecording(MemBlk *log, uint32 *frames) {
  if (!g_zenv.ast_mode || !g_emu_runframe || !log || !frames ||
      state_recorder.replay_mode || !state_recorder.total_frames) return false;
  *log = (MemBlk){state_recorder.log.data, state_recorder.log.size};
  *frames = state_recorder.total_frames;
  return true;
}

bool ZeldaAstStartInputReplay(MemBlk log, uint32 frames) {
  // Start only at a freshly attached fixture. The caller is responsible
  // for recreating that fixture, not restoring it from a recording.
  if (!g_zenv.ast_mode || !g_emu_runframe || state_recorder.total_frames ||
      state_recorder.replay_mode || state_recorder.base_snapshot.size ||
      !frames || frames > 0x7fffffff || log.size > 0x7fffffff ||
      (log.size && !log.ptr)) return false;
  // Preflight the existing StateRecorder input-command encoding. Exclude
  // host RAM patch commands, incomplete VL delays and out-of-range events.
  uint64_t frame = 0;
  for (size_t i = 0; i < log.size;) {
    uint8 cmd = log.ptr[i++];
    if (cmd >= 0xc0) return false;
    uint64_t delay = cmd & 15;
    if (delay == 15) {
      uint8 t;
      do {
        if (i == log.size) return false;
        t = log.ptr[i++];
        delay += t;
        if (delay >= frames) return false;
      } while (t == 255);
    }
    frame += delay;
    if (frame >= frames) return false;
  }
  if (log.size) ByteArray_AppendData(&state_recorder.log, log.ptr, log.size);
  state_recorder.total_frames = frames;
  state_recorder.replay_mode = true;
  return true;
}

void StateRecorder_StopReplay(StateRecorder *sr) {
  if (!sr->replay_mode)
    return;
  sr->replay_mode = false;
  sr->total_frames = sr->replay_frame_counter;
  sr->log.size = sr->replay_pos_last_complete;
}

#ifdef _DEBUG
// This can be used to read inputs from a text file for easier debugging
int InputStateReadFromFile() {
  static FILE *f;
  static uint32 next_ts, next_keys, cur_keys;
  char buf[64];
  char keys[64];

  while (state_recorder.total_frames == next_ts) {
    cur_keys = next_keys;
    if (!f)
      f = fopen("boss_bug.txt", "r");
    if (fgets(buf, sizeof(buf), f)) {
      if (sscanf(buf, "%d: %s", &next_ts, keys) == 1) keys[0] = 0;
      int i = 0;
      for (const char *s = keys; *s; s++) {
        static const char kKeys[] = "AXsSUDLRBY";
        const char *t = strchr(kKeys, *s);
        assert(t);
        i |= 1 << (t - kKeys);
      }
      next_keys = i;
    } else {
      next_ts = 0xffffffff;
    }
  }

  return cur_keys;
}
#endif

bool ZeldaRunFrame(int inputs) {
  // Terminal SRAM belongs to the host; do not record or execute another frame.
  if (ZeldaAstEpisodeCompleted()) return false;

  // Avoid up/down and left/right from being pressed at the same time
  if ((inputs & 0x30) == 0x30) inputs ^= 0x30;
  if ((inputs & 0xc0) == 0xc0) inputs ^= 0xc0;

  frame_ctr_dbg++;

  if (g_zenv.ast_mode) {
    // AST logical frames have no ALTTP polyhedral task or host feature/bug
    // fix WRAM patches. Never skip an explicitly registered AST matcher.
    // Only the input-only StateRecorder path is supported for AST.
    if (inputs & ~0xfff) abort();
    bool replay = state_recorder.replay_mode;
    if (replay) inputs = StateRecorder_ReadNextReplayState(&state_recorder);
    else StateRecorder_Record(&state_recorder, inputs);
    if (g_emu_runframe)
      g_emu_runframe(inputs, 1);
    else
      ZeldaRunFrameInternal(inputs, 1);
    if (!ZeldaAstEpisodeCompleted()) ZeldaPushApuState();
    return replay;
  }

  bool is_replay = state_recorder.replay_mode;

  // Either copy state or apply state
  if (is_replay) {
    inputs = StateRecorder_ReadNextReplayState(&state_recorder);
  } else {
    //    input_state = InputStateReadFromFile();
    StateRecorder_Record(&state_recorder, inputs);

    // This is whether APUI00 is true or false, this is used by the ancilla code.
    uint8 apui00 = ZeldaIsMusicPlaying();
    if (apui00 != g_ram[kRam_APUI00]) {
      g_ram[kRam_APUI00] = apui00;
      EmuSyncMemoryRegion(&g_ram[kRam_APUI00], 1);
      StateRecorder_RecordPatchByte(&state_recorder, 0x648, &apui00, 1);
    }

    if (animated_tile_data_src != 0) {
      // Whenever we're no longer replaying, we'll remember what bugs were fixed,
      // but only if game is initialized.
      if (g_ram[kRam_BugsFixed] < kBugFix_Latest) {
        g_ram[kRam_BugsFixed] = kBugFix_Latest;
        EmuSyncMemoryRegion(&g_ram[kRam_BugsFixed], 1);
        StateRecorder_RecordPatchByte(&state_recorder, kRam_BugsFixed, &g_ram[kRam_BugsFixed], 1);
      }

      if (enhanced_features0 != g_wanted_zelda_features) {
        enhanced_features0 = g_wanted_zelda_features;
        EmuSyncMemoryRegion(&enhanced_features0, sizeof(enhanced_features0));
        StateRecorder_RecordPatchByte(&state_recorder, kRam_Features0, (uint8 *)&enhanced_features0, 4);
      }
    }
  }

  int run_what;
  if (g_ram[kRam_BugsFixed] < kBugFix_PolyRenderer) {
    // A previous version of this code alternated the game loop with
    // the poly renderer.
    run_what = (is_nmi_thread_active && thread_other_stack != 0x1f31) ? 2 : 1;
  } else {
    // The snes seems to let poly rendering run for a little
    // while each fram until it eventually completes a frame.
    // Simulate this by rendering the poly every n:th frame.
    run_what = (is_nmi_thread_active && IncrementCrystalCountdown(&g_ram[kRam_CrystalRotateCounter], virq_trigger)) ? 3 : 1;
    EmuSyncMemoryRegion(&g_ram[kRam_CrystalRotateCounter], 1);
  }

  if (g_emu_runframe == NULL || enhanced_features0 != 0 || g_zenv.dialogue_flags) {
    // can't compare against real impl when running with extra features.
    ZeldaRunFrameInternal(inputs, run_what);
  } else {
    g_emu_runframe(inputs, run_what);
  }

  ZeldaPushApuState();

  return is_replay;
}

void ZeldaSetLanguage(const char *language) {
  static const uint8 kDefaultConf[3] = { 0, 0, 0 };
  MemBlk found = { kDefaultConf, 3 };
  if (language) {
    size_t n = strlen(language);
    for (int i = 0; ; i++) {
      MemBlk mb = kDialogueMap(i);
      if (mb.ptr == 0) {
        fprintf(stderr, "Unable to find language '%s'\n", language);
        break;
      }
      MemBlk name = FindIndexInMemblk(mb, 0);
      if (name.size == n && !memcmp(name.ptr, language, n)) {
        found = FindIndexInMemblk(mb, 1);
        break;
      }
    }
  }
  g_zenv.dialogue_blk = kDialogue(found.ptr[0]);
  g_zenv.dialogue_font_blk = kDialogueFont(found.ptr[1]);
  g_zenv.dialogue_flags = found.ptr[2];
}


static const char *const kReferenceSaves[] = {
  "Chapter 1 - Zelda's Rescue.sav",
  "Chapter 2 - After Eastern Palace.sav",
  "Chapter 3 - After Desert Palace.sav",
  "Chapter 4 - After Tower of Hera.sav",
  "Chapter 5 - After Hyrule Castle Tower.sav",
  "Chapter 6 - After Dark Palace.sav",
  "Chapter 7 - After Swamp Palace.sav",
  "Chapter 8 - After Skull Woods.sav",
  "Chapter 9 - After Gargoyle's Domain.sav",
  "Chapter 10 - After Ice Palace.sav",
  "Chapter 11 - After Misery Mire.sav",
  "Chapter 12 - After Turtle Rock.sav",
  "Chapter 13 - After Ganon's Tower.sav",
};

void SaveLoadSlot(int cmd, int which) {
  if (g_zenv.ast_mode) {
    fprintf(stderr, "AST save-state slots are not supported yet\n");
    return;
  }
  char name[128];
  if (which & 256) {
    if (cmd == kSaveLoad_Save)
      return;
    sprintf(name, "saves/ref/%s", kReferenceSaves[which - 256]);
  } else {
    sprintf(name, "saves/save%d.sav", which);
  }
  FILE *f = fopen(name, cmd != kSaveLoad_Save ? "rb" : "wb");
  if (f) {
    printf("*** %s slot %d\n",
      cmd == kSaveLoad_Save ? "Saving" : cmd == kSaveLoad_Load ? "Loading" : "Replaying", which);

    if (cmd != kSaveLoad_Save)
      StateRecorder_Load(&state_recorder, f, cmd == kSaveLoad_Replay);
    else
      StateRecorder_Save(&state_recorder, f);

    fclose(f);
  }
}

typedef struct StateRecoderMultiPatch {
  uint32 count;
  uint32 addr;
  uint8 vals[256];
} StateRecoderMultiPatch;


void StateRecoderMultiPatch_Init(StateRecoderMultiPatch *mp) {
  mp->count = mp->addr = 0;
}

void StateRecoderMultiPatch_Commit(StateRecoderMultiPatch *mp) {
  if (mp->count)
    StateRecorder_RecordPatchByte(&state_recorder, mp->addr, mp->vals, mp->count);
}

void StateRecoderMultiPatch_Patch(StateRecoderMultiPatch *mp, uint32 addr, uint8 value) {
  if (mp->count >= 256 || addr != mp->addr + mp->count) {
    StateRecoderMultiPatch_Commit(mp);
    mp->addr = addr;
    mp->count = 0;
  }
  mp->vals[mp->count++] = value;
  g_ram[addr] = value;
  EmuSyncMemoryRegion(&g_ram[addr], 1);
}

void PatchCommand(char c) {
  StateRecoderMultiPatch mp;

  StateRecoderMultiPatch_Init(&mp);
  if (c == 'w') {
    StateRecoderMultiPatch_Patch(&mp, 0xf372, 80);  // health filler
    StateRecoderMultiPatch_Patch(&mp, 0xf373, 80);  // magic filler
    //    b.Patch(0x1FE01, 25);
  } else if (c == 'W') {
    StateRecoderMultiPatch_Patch(&mp, 0xf375, 10);  // link_bomb_filler
    StateRecoderMultiPatch_Patch(&mp, 0xf376, 10);  // link_arrow_filler
    uint16 rupees = link_rupees_goal + 100;
    StateRecoderMultiPatch_Patch(&mp, 0xf360, rupees);  // link_rupees_goal
    StateRecoderMultiPatch_Patch(&mp, 0xf361, rupees >> 8);  // link_rupees_goal
  } else if (c == 'k') {
    StateRecorder_ClearKeyLog(&state_recorder);
  } else if (c == 'o') {
    StateRecoderMultiPatch_Patch(&mp, 0xf36f, 1);
  } else if (c == 'l') {
    StateRecorder_StopReplay(&state_recorder);
  } else if (c == 'E') {
    StateRecoderMultiPatch_Patch(&mp, 0x37f, g_ram[0x37f] ^ 1);
  }
  StateRecoderMultiPatch_Commit(&mp);
}


void ZeldaReadSram() {
  if (g_zenv.sram_size != 0x2000) abort(); // AST save format not yet implemented
  FILE *f = fopen("saves/sram.dat", "rb");
  if (f) {
    if (fread(g_zenv.sram, 1, 8192, f) != 8192)
      fprintf(stderr, "Error reading saves/sram.dat\n");
    fclose(f);
    EmuSynchronizeWholeState();
  }
}

void ZeldaWriteSram() {
  if (g_zenv.sram_size != 0x2000) abort(); // never overwrite an ALTTP save with AST
  rename("saves/sram.dat", "saves/sram.bak");
  FILE *f = fopen("saves/sram.dat", "wb");
  if (f) {
    fwrite(g_zenv.sram, 1, 8192, f);
    fclose(f);
  } else {
    fprintf(stderr, "Unable to write saves/sram.dat\n");
  }
}